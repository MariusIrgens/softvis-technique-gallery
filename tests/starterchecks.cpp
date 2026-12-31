#include "starterchecks.h"
#include "model/gallerylibrary.h"
#include "model/extractioncontract.h"
#include "model/importqueue.h"
#include "model/paperstore.h"
#include "view/pdfviewer.h"
#include "view/mainwindow.h"

#include <QDialog>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSignalSpy>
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

void StarterChecks::checkContract()
{
    const auto definitions = PaperStore::read(":/gallery/vocabulary.json");
    Vocabulary terms;
    QVERIFY(terms.load(definitions));
    auto example = PaperStore::read(":/gallery/sample.json");
    example.insert("pagesExamined", QJsonArray{1, 2, 3, 4});
    const auto valid = [&terms](const QJsonObject &reply) {
        return ExtractionContract::validate(reply, 4, 1, terms).isEmpty();
    };
    QVERIFY(valid(example));
    for (const auto &field : example.keys()) {
        auto broken = example;
        broken.remove(field);
        QVERIFY(!valid(broken));
    }
    const auto change = [&example](const QString &field, const QString &key, const QJsonValue &value) {
        auto reply = example;
        auto array = reply.value(field).toArray();
        auto item = array.at(0).toObject();
        item.insert(key, value);
        array.replace(0, item);
        reply.insert(field, array);
        return reply;
    };
    QVERIFY(!valid(change("figures", "id", "f2")));
    QVERIFY(!valid(change("figures", "page", 5)));
    QVERIFY(!valid(change("figures", "region", QJsonArray{0, 0.8, 1, 0.3})));
    QVERIFY(!valid(change("techniques", "figureIds", QJsonArray{"f1", "missing"})));
    QVERIFY(!valid(change("techniques", "coverId", "missing")));
    QVERIFY(!valid(change("techniques", "componentIds", QJsonArray{"t1"})));
    QVERIFY(!valid(change("techniques", "evidence", QJsonArray{})));
    auto zero = example;
    zero.insert("figures", QJsonArray{});
    zero.insert("techniques", QJsonArray{});
    QVERIFY(!valid(zero));
    zero.insert("noTechniqueReason", "The paper has only evaluation charts.");
    QVERIFY(valid(zero));
    zero.insert("pagesExamined", QJsonArray{1, 2, 4});
    QVERIFY(!valid(zero));
}

void StarterChecks::extractPaper()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString settings = temp.filePath("preferences");
    const QString library = temp.filePath("library");
    const QString input = temp.filePath("input");
    QVERIFY(QDir().mkdir(library));
    QVERIFY(QDir().mkpath(input + "/more"));
    const QString source = input + "/more/Panels.pdf";
    {
        QPdfWriter writer(source);
        writer.setResolution(72);
        QPainter painter(&writer);
        QVERIFY(painter.isActive());
        for (int page = 1; page <= 4; ++page) {
            if (page > 1)
                QVERIFY(writer.newPage());
            const auto area = painter.viewport();
            painter.drawText(area, Qt::AlignTop, QString("EvidencePage%1").arg(page));
            painter.fillRect(0, area.height()/4, area.width()/2, area.height()/2, Qt::red);
            painter.fillRect(area.width()/2, area.height()/4, area.width()/2, area.height()/2, Qt::blue);
        }
    }
    QVERIFY(QFile::copy(source, input + "/duplicate.PDF"));
    auto example = PaperStore::read(":/gallery/sample.json");
    example.insert("pagesExamined", QJsonArray{1, 2, 3, 4});
    auto figures = example.value("figures").toArray();
    for (int i = 0; i < 2; ++i) {
        auto figure = figures.at(i).toObject();
        figure.insert("region", QJsonArray{0.1 + i * 0.5, 0.3, 0.3, 0.4});
        figures.replace(i, figure);
    }
    example.insert("figures", figures);
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto simulate = [&cli, &example](QByteArray end) {
        QFile script(cli.path);
        if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        const auto json = QJsonDocument(example).toJson(QJsonDocument::Compact);
        const QJsonObject event{{"type", "item.completed"},
                                {"item", QJsonObject{{"type", "agent_message"}, {"text", QString::fromUtf8(json)}}}};
        script.write("#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$0.args\"\ncat > \"$0.input\"\n"
                     "echo '{\"type\":\"turn.started\"}'\ncat <<'DATA'\n");
        script.write(QJsonDocument(event).toJson(QJsonDocument::Compact));
        script.write("\nDATA\n");
        script.write(end);
        script.close();
        return script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    };
    const QByteArray complete("echo '{\"type\":\"turn.completed\"}'\n");
    ImportQueue queue;
    QSignalSpy published(&queue, &ImportQueue::published);
    QSignalSpy progress(&queue, &ImportQueue::progress);
    const auto run = [&queue](int timeout = 10000) {
        QElapsedTimer time;
        time.start();
        while (queue.isRunning() && time.elapsed() < timeout)
            QTest::qWait(15);
        QCoreApplication::processEvents();
        return !queue.isRunning();
    };
    {
        GalleryLibrary gallery(settings);
        QVERIFY(gallery.open(library, true));
        QVERIFY(gallery.addSample());
        QVERIFY(gallery.update(0, {{"notes", "NEVER-SEND-THIS"}}));
        PaperStore store(library);
        QVERIFY(simulate(""));
        queue.startImport(library, cli, {input});
        QVERIFY(run());
        QCOMPARE(published.size(), 0);
        QCOMPARE(store.records().size(), 2);
        const auto failed = store.records().first();
        QCOMPARE(failed.value("status").toString(), QString("Failed"));
        const auto id = failed.value("paperId").toString();
        QVERIFY(store.intact(id));
        const auto read = [](const QString &file) {
            QFile data(file);
            return data.open(QIODevice::ReadOnly) ? data.readAll() : QByteArray();
        };
        const auto args = read(cli.path + ".args");
        const auto prompt = read(cli.path + ".input");
        QVERIFY(!prompt.contains("NEVER-SEND-THIS"));
        QVERIFY(!prompt.contains("layout-algorithm"));
        QVERIFY(!prompt.contains(library.toUtf8()));
        QVERIFY(args.contains("--ephemeral") && args.contains("read-only") && args.contains("--output-schema"));
        QCOMPARE(args.count("--image\n"), 4);
        for (int i = 1; i <= 4; ++i) {
            QVERIFY(args.contains(QString("page-%1.png").arg(i).toUtf8()));
            QVERIFY(prompt.contains(QString("EvidencePage%1").arg(i).toUtf8()));
        }
        QVERIFY(prompt.indexOf("EvidencePage1") < prompt.indexOf("EvidencePage4"));
        QVERIFY(simulate("exec sleep 20\n"));
        progress.clear();
        queue.startImport(library, cli, {}, {id});
        QTRY_VERIFY(!progress.isEmpty() && progress.last().first().toString().contains("examining"));
        queue.stop(true);
        QVERIFY(run(3000));
        QCOMPARE(store.records().first().value("status").toString(), QString("Cancelled"));
        QVERIFY(published.isEmpty());
        QVERIFY(simulate(complete));
        const auto blocked = library + "/papers-disabled";
        QVERIFY(QDir().rename(library + "/papers", blocked));
        queue.startImport(library, cli, {}, {id});
        QVERIFY(run());
        QVERIFY(QFileInfo::exists(store.job(id) + "/reply.json"));
        QVERIFY(published.isEmpty());
        QVERIFY(QDir().rename(blocked, library + "/papers"));
        cli.path = temp.filePath("missing-cli");
        queue.startImport(library, cli, {}, {id}, false);
        QVERIFY(run());
        QCOMPARE(published.size(), 1);
        QVERIFY(gallery.appendPublished(id));
        QCOMPARE(gallery.count(), 2);
        QVERIFY(gallery.update(1, {{"why", "Corrected after extraction"}}));
        const auto images = gallery.figures(1);
        for (int i = 0; i < 2; ++i) {
            const QImage image(images.at(i).value("imagePath").toString());
            QVERIFY(!image.isNull());
            QCOMPARE(image.pixelColor(image.rect().center()), i ? QColor(Qt::blue) : QColor(Qt::red));
        }
        QCOMPARE(read(source), read(gallery.sourcePdf(1)));
        queue.startImport(library, cli, {source});
        QVERIFY(run());
        QCOMPARE(published.size(), 1);
    }
    {
        const auto dropped = temp.filePath("drop-library");
        QVERIFY(QDir().mkdir(dropped));
        const auto prefs = temp.filePath("drop-preferences");
        {
            GalleryLibrary target(prefs);
            QVERIFY(target.open(dropped, true));
            cli.path = temp.filePath("test cli");
            QVERIFY(cli.save(prefs));
        }
        MainWindow window(prefs);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(source)});
        const auto drop = [&](bool approve) {
            QDragEnterEvent enter(QPointF(30, 30), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(&window, &enter);
            QVERIFY(enter.isAccepted());
            QTimer::singleShot(0, &window, [approve] {
                auto *prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                QVERIFY(prompt);
                prompt->button(approve ? QMessageBox::Ok : QMessageBox::Cancel)->click();
            });
            QDropEvent event(QPointF(30, 30), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(&window, &event);
            QVERIFY(event.isAccepted());
        };
        drop(false);
        QVERIFY(PaperStore(dropped).records().isEmpty());
        drop(true);
        auto *cards = window.findChild<QListWidget *>("cards");
        QTRY_COMPARE_WITH_TIMEOUT(cards->count(), 1, 10000);
        QTest::mouseClick(cards->viewport(), Qt::LeftButton, {}, cards->visualItemRect(cards->item(0)).center());
        const auto thumbs = window.findChildren<QPushButton *>("thumb");
        QCOMPARE(thumbs.size(), 2);
        thumbs.last()->click();
        for (auto *button : window.findChildren<QPushButton *>()) {
            if (button->text() == "Go to paper") {
                button->click();
                break;
            }
        }
        auto *pdf = window.findChild<QPdfView *>();
        QVERIFY(pdf);
        QCOMPARE(pdf->pageNavigator()->currentPage(), 3);
    }
    GalleryLibrary reopened(settings);
    QVERIFY2(reopened.restore(), qPrintable(reopened.error()));
    QCOMPARE(reopened.count(), 2);
    const int row = reopened.sourcePdf(0).isEmpty() ? 1 : 0;
    QVERIFY(reopened.matches(row, "Corrected after extraction"));
    QWidget parent;
    PdfViewer::showPage(&parent, reopened.sourcePdf(row), reopened.figures(row).last().value("page").toInt());
    auto *view = parent.findChild<QPdfView *>();
    QVERIFY(view);
    QCOMPARE(view->pageNavigator()->currentPage(), 3);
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
