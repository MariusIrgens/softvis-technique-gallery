#include "gallerychecks.h"
#include "model/library/gallerylibrary.h"
#include "model/schema/vocabulary.h"
#include "view/gallery/galleryview.h"
#include "view/gallerystyle.h"
#include "view/mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QImage>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QSlider>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest/QTest>
#include <algorithm>

/*!
    \class GalleryChecks
    \brief Exercises gallery browsing, editing and source navigation.

    The widget checks use sample cards and a generated PDF.
*/

void GalleryChecks::browseSample()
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

void GalleryChecks::browseTags()
{
    QTemporaryDir temp;
    MainWindow window(temp.path());
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *view = window.findChild<GalleryView *>();
    auto *query = view->findChild<QLineEdit *>("search");
    auto *cards = view->findChild<QListWidget *>("cards");
    auto *grid = view->findChild<QTableWidget *>("tagMatrix");
    const auto click = [view](const QString &name) {
        for (auto *button : view->findChildren<QPushButton *>()) {
            if (button->text() == name && button->isVisible()) {
                button->click();
                return true;
            }
        }
        return false;
    };
    QVERIFY(click("Tags"));
    query->setText("network");
    auto *network = view->findChild<QPushButton *>("term-datasetType-network");
    QVERIFY(network);
    network->click();
    QCOMPARE(cards->count(), 1);
    QVERIFY(click("Matrix"));
    view->findChild<QComboBox *>("countBy")->setCurrentIndex(1);
    QCOMPARE(grid->rowCount(), 1);
    QCOMPARE(grid->columnCount(), 1);
    QVERIFY(grid->item(0, 0));
    QCOMPARE(grid->item(0, 0)->text(), "1");
    QVERIFY(click("⇄"));
    QCOMPARE(view->filterState().value("rowCategory").toString(), "generalization");
    QTest::mouseClick(grid->viewport(), Qt::LeftButton, {}, grid->visualItemRect(grid->item(0, 0)).center());
    QVERIFY(cards->isVisible());
    const auto state = view->filterState();
    QCOMPARE(state.value("include").toObject().size(), 3);
    QCOMPARE(query->text(), "network");
    QTest::mouseClick(cards->viewport(), Qt::LeftButton, {}, cards->visualItemRect(cards->item(0)).center());
    QTest::keyClick(&window, Qt::Key_Escape);
    QTRY_VERIFY(cards->isVisible());
    QCOMPARE(view->filterState(), state);
    QVERIFY(click("Clear filters"));
    QVERIFY(!view->filterState().contains("include"));
    QCOMPARE(query->text(), "network");
}

void GalleryChecks::lightDropdowns()
{
    const auto original = QApplication::palette();
    const auto cleanup = qScopeGuard([original] { QApplication::setPalette(original); });
    auto dark = original;
    for (auto role : {QPalette::Base, QPalette::Window, QPalette::Button})
        dark.setColor(role, Qt::black);
    dark.setColor(QPalette::Text, Qt::white);
    QApplication::setPalette(dark);
    QWidget parent;
    parent.setStyleSheet(GalleryStyle::sheet());
    parent.resize(320, 160);
    parent.show();
    QVERIFY(QTest::qWaitForWindowExposed(&parent));
    for (const bool editable : {false, true}) {
        QComboBox box(&parent);
        box.setEditable(editable);
        if (!editable)
            box.setObjectName("rowCategory");
        box.addItems({"Action-Target Pair", "Domain", "Source"});
        box.setGeometry(10, 8, 280, 36);
        box.show();
        box.showPopup();
        auto *view = box.view();
        QTRY_VERIFY(view->isVisible());
        const auto palette = view->palette();
        QCOMPARE(palette.color(QPalette::Base), QColor(Qt::white));
        QVERIFY(palette.color(QPalette::Text).lightness() < 100);
        QVERIFY(palette.color(QPalette::Highlight).lightness() > 190);
        QVERIFY(palette.color(QPalette::HighlightedText).lightness() < 100);
        const auto picture = view->viewport()->grab().toImage();
        const auto rect = view->visualRect(box.model()->index(2, 0));
        const auto pixel = QPoint(rect.right() - 12, rect.center().y()) * picture.devicePixelRatio();
        QCOMPARE(picture.pixelColor(pixel), QColor(Qt::white));
        box.hidePopup();
    }
    QMenu menu(&parent);
    menu.addAction("Import PDFs");
    menu.addAction("Import Folder");
    menu.popup(parent.mapToGlobal(QPoint(12, 12)));
    QTRY_VERIFY(menu.isVisible());
    QCOMPARE(menu.palette().color(QPalette::Window), QColor(Qt::white));
    QVERIFY(menu.palette().color(QPalette::WindowText).lightness() < 100);
}

void GalleryChecks::pdfProcessingAndNavigation()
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
