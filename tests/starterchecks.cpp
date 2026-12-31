#include "starterchecks.h"
#include "model/gallerylibrary.h"
#include "view/mainwindow.h"

#include <QDialog>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest/QTest>
#include <algorithm>

/*!
    \class StarterChecks
    \brief The StarterChecks class verifies gallery behavior and PDF support.

    The PDF check creates its own document without opening a research library.
*/

void StarterChecks::browseSample()
{
    QTemporaryDir settings;
    QVERIFY(settings.isValid());
    {
        MainWindow window(settings.path());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *cards = window.findChild<QListWidget *>("cards");
        auto *pages = window.findChild<QStackedWidget *>();
        auto *query = window.findChild<QLineEdit *>("search");
        QCOMPARE(cards->count(), 1);
        query->setText("unknown paper");
        QCOMPARE(cards->count(), 0);
        query->setText("NETWORK");
        QCOMPARE(cards->count(), 1);
        QTest::mouseClick(cards->viewport(), Qt::LeftButton, {},
                          cards->visualItemRect(cards->item(0)).center());
        QCOMPARE(pages->currentIndex(), 1);
        const auto thumbnails = window.findChildren<QPushButton *>("thumb");
        QCOMPARE(thumbnails.size(), 2);
        QVERIFY(thumbnails.first()->isChecked());
        const auto summaries = window.findChildren<QLabel *>("summary");
        QVERIFY(summaries.size() >= 3);
        QVERIFY(summaries.at(0)->text().contains("Packages"));
        QVERIFY(summaries.at(1)->text().contains("Identify"));
        QVERIFY(summaries.at(2)->text().contains("Rows and columns"));
        thumbnails.last()->click();
        auto *cover = window.findChild<QPushButton *>("cover");
        QVERIFY(cover->isEnabled());
        cover->click();
        QVERIFY(!cover->isEnabled());

        bool saved = false;
        QTimer::singleShot(0, &window, [&saved] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            QTimer::singleShot(4000, dialog, &QDialog::reject);
            auto *categories = dialog->findChild<QListWidget *>("categories");
            auto *terms = dialog->findChild<QListWidget *>("terms");
            QCOMPARE(categories->count(), 11);
            categories->setCurrentRow(Vocabulary::keys().indexOf("manipulate"));
            auto *none = terms->findItems("None", Qt::MatchExactly).value(0);
            auto *select = terms->findItems("Select", Qt::MatchExactly).value(0);
            QVERIFY(none && select);
            QCOMPARE(select->checkState(), Qt::Checked);
            none->setCheckState(Qt::Checked);
            QCOMPARE(select->checkState(), Qt::Unchecked);
            select->setCheckState(Qt::Checked);
            QCOMPARE(none->checkState(), Qt::Unchecked);
            auto *pan = terms->findItems("Pan", Qt::MatchExactly).value(0);
            QVERIFY(pan);
            pan->setCheckState(Qt::Checked);
            dialog->findChild<QPlainTextEdit *>("notes")->setPlainText("Investigate coupling");
            dialog->findChild<QPushButton *>("primary")->click();
            saved = dialog->result() == QDialog::Accepted;
        });
        for (auto *button : window.findChildren<QPushButton *>("quiet")) {
            if (button->text() == "Edit tags") {
                button->click();
                break;
            }
        }
        QVERIFY(saved);
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_COMPARE(pages->currentIndex(), 0);
        QCOMPARE(query->text(), QString("NETWORK"));
        QCOMPARE(cards->currentRow(), 0);
        window.resize(820, 560);
        window.findChild<QSlider *>("cardSize")->setValue(1);
        QVERIFY(cards->gridSize().width() < 400);
    }
    {
        MainWindow restarted(settings.path());
        restarted.show();
        QVERIFY(QTest::qWaitForWindowExposed(&restarted));
        auto *cards = restarted.findChild<QListWidget *>("cards");
        QCOMPARE(cards->count(), 1);
        QTest::mouseClick(cards->viewport(), Qt::LeftButton, {},
                          cards->visualItemRect(cards->item(0)).center());
        const auto thumbnails = restarted.findChildren<QPushButton *>("thumb");
        QCOMPARE(thumbnails.size(), 2);
        QVERIFY(thumbnails.last()->isChecked());
        QVERIFY(!restarted.findChild<QPushButton *>("cover")->isEnabled());
        const auto details = restarted.findChildren<QLabel *>("muted");
        QVERIFY(std::any_of(details.begin(), details.end(), [](const QLabel *label) {
            return label->text().contains(">Pan</a>");
        }));
    }
    GalleryLibrary reopened(settings.path());
    QVERIFY2(reopened.restore(), qPrintable(reopened.error()));
    QCOMPARE(reopened.count(), 1);
    QCOMPARE(reopened.coverIndex(0), 1);
    QCOMPARE(reopened.figures(0).at(1).value("page").toInt(), 4);
    const auto tags = reopened.technique(0).value("tags").toObject();
    QVERIFY(tags.value("manipulate").toArray().contains("pan"));
    QVERIFY(reopened.matches(0, "investigate coupling"));
    QVERIFY(reopened.matches(0, "Example Author"));
    QVERIFY(reopened.matches(0, "Adjacency matrix"));
}

void StarterChecks::validateTags()
{
    QTemporaryDir settings;
    QVERIFY(settings.isValid());
    GalleryLibrary library(settings.path());
    QVERIFY2(library.restore(), qPrintable(library.error()));
    const auto original = library.technique(0);
    const auto tags = original.value("tags").toObject();
    for (const auto &key : Vocabulary::keys()) {
        auto changed = tags;
        changed.remove(key);
        QVERIFY(!library.update(0, {{"tags", changed}}));
        changed.insert(key, QJsonArray{"not-in-the-vocabulary"});
        QVERIFY(!library.update(0, {{"tags", changed}}));
    }
    auto draft = tags;
    draft.insert("manipulate", QJsonArray{"none", "select"});
    QVERIFY(!library.update(0, {{"tags", draft}}));
    draft = tags;
    draft.insert("domain", QJsonArray{"layout-algorithm"});
    QVERIFY(!library.update(0, {{"tags", draft}}));
    QVERIFY(!library.update(0, {{"coverId", "missing"}}));
    QCOMPARE(library.technique(0), original);
}

void StarterChecks::portableLibrary()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto settings = temp.filePath("preferences");
    const auto first = temp.filePath("First library");
    const auto moved = temp.filePath("Moved library");
    QVERIFY(QDir().mkdir(first));
    {
        GalleryLibrary library(settings);
        QVERIFY(library.open(first, true));
        QCOMPARE(library.count(), 0);
        QVERIFY(library.addSample());
        QVERIFY(library.update(0, {{"why", "A corrected summary"}}));
        QVERIFY(!library.open(temp.path()));
        QCOMPARE(library.folder(), QFileInfo(first).canonicalFilePath());
        GalleryLibrary second(settings);
        QVERIFY(!second.restore());
        QVERIFY(second.folder().isEmpty());
    }
    QVERIFY(QDir().rename(first, moved));
    GalleryLibrary restored(settings);
    QVERIFY(!restored.restore());
    QVERIFY(!QFileInfo::exists(first));
    QVERIFY(restored.open(moved));
    QCOMPARE(restored.technique(0).value("why").toString(), QString("A corrected summary"));
    QVERIFY(QFileInfo::exists(restored.figures(0).first().value("imagePath").toString()));
    QVERIFY(QFileInfo::exists(moved + "/papers/sample-matrix/paper.json.previous"));
    QFile paper(moved + "/papers/sample-matrix/paper.json");
    QVERIFY(paper.open(QIODevice::ReadOnly));
    auto record = QJsonDocument::fromJson(paper.readAll()).object();
    paper.close();
    auto figures = record.value("figures").toArray();
    auto firstImage = figures.at(0).toObject();
    firstImage.insert("imagePath", "../outside.png");
    figures.replace(0, firstImage);
    record.insert("figures", figures);
    QVERIFY(paper.open(QIODevice::WriteOnly));
    QVERIFY(paper.write(QJsonDocument(record).toJson()) > 0);
    paper.close();
    QVERIFY(!restored.open(moved));
    QVERIFY(!restored.update(0, {{"coverId", "f2"}}));
}

void StarterChecks::pdfProcessingAndNavigation()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath("paper.pdf");
    {
        QPdfWriter writer(path);
        writer.setResolution(72);
        writer.setTitle("Test paper");
        QPainter painter(&writer);
        QVERIFY(painter.isActive());
        const QRect page = painter.viewport();
        const QRect figure(page.width() / 4, page.height() / 4,
                           page.width() / 2, page.height() / 2);
        painter.drawText(page, Qt::AlignTop | Qt::AlignHCenter, "Overview");
        painter.fillRect(figure, Qt::red);
        QVERIFY(writer.newPage());
        painter.drawText(page, Qt::AlignTop | Qt::AlignHCenter, "Dependencies");
        painter.fillRect(figure, Qt::blue);
    }

    QPdfDocument document;
    QCOMPARE(document.load(path), QPdfDocument::Error::None);
    QCOMPARE(document.pageCount(), 2);
    QCOMPARE(document.metaData(QPdfDocument::MetaDataField::Title).toString(), "Test paper");
    QVERIFY(document.getAllText(0).text().contains("Overview"));
    QVERIFY(document.getAllText(1).text().contains("Dependencies"));

    // The gallery stores one-based PDF page numbers. Qt indexes pages from zero.
    constexpr int figurePage = 2;
    const int index = figurePage - 1;
    const QSize size = (document.pagePointSize(index) * 2).toSize();
    const QImage image = document.render(index, size);
    QCOMPARE(image.size(), size);
    QCOMPARE(image.pixelColor(image.rect().center()), QColor(Qt::blue));

    QPdfView view;
    view.resize(480, 640);
    view.setPageMode(QPdfView::PageMode::SinglePage);
    view.setZoomMode(QPdfView::ZoomMode::FitInView);
    view.setDocument(&document);
    view.show();
    const auto visibleColor = [&view] {
        const QImage frame = view.viewport()->grab().toImage();
        return frame.pixelColor(frame.rect().center());
    };
    QTRY_COMPARE(visibleColor(), QColor(Qt::red));
    view.pageNavigator()->jump(index, QPointF());
    QCOMPARE(view.pageNavigator()->currentPage(), index);
    QTRY_COMPARE(visibleColor(), QColor(Qt::blue));
}

QTEST_MAIN(StarterChecks)
