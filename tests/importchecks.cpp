#include "importchecks.h"
#include "libraryfixture.h"
#include "model/imports/codexrequest.h"
#include "model/imports/codexsettings.h"
#include "model/imports/importqueue.h"
#include "model/library/gallerylibrary.h"
#include "model/library/paperstore.h"
#include "model/schema/extractioncontract.h"
#include "model/schema/vocabulary.h"
#include "model/schema/vocabularygrowth.h"
#include "view/mainwindow.h"
#include "view/papers/codexdialog.h"
#include "view/papers/papersdialog.h"
#include "view/papers/pdfviewer.h"

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPdfWriter>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QtTest/QTest>

/*!
    \class ImportChecks
    \brief Checks paper extraction, scheduling and recovery.

    Temporary CLI programs simulate Codex responses and control when each reviewer finishes.
*/

void ImportChecks::checkContract()
{
    const auto definitions = PaperStore::read(":/gallery/vocabulary.json");
    Vocabulary terms;
    QVERIFY(terms.load(definitions));
    auto example = PaperStore::read(":/fixtures/extraction.json");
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

void ImportChecks::extractPaper()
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
    auto example = PaperStore::read(":/fixtures/extraction.json");
    example.insert("pagesExamined", QJsonArray{1, 2, 3, 4});
    auto figures = example.value("figures").toArray();
    for (int i = 0; i < 2; ++i) {
        auto figure = figures.at(i).toObject();
        figure.insert("region", QJsonArray{0.1 + i * 0.5, 0.3, 0.3, 0.4});
        figures.replace(i, figure);
    }
    example.insert("figures", figures);
    auto metadata = example.value("paper").toObject();
    metadata.insert("title", "Two panels over time");
    example.insert("paper", metadata);
    example.insert("proposals", QJsonArray{QJsonObject{{"techniqueId", "t1"}, {"category", "actionTarget"},
                    {"label", "compare durations"}, {"page", 3}, {"reason", "Compare the two intervals."}}});
    example.insert("reviewIssues", QJsonArray{QJsonObject{{"page", 3}, {"reason", "Small legend."}}});
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto simulate = [&cli, &example](const QByteArray &end) {
        return simulateCli(cli.path, example, end);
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
        QVERIFY(LibraryFixture::addPaper(gallery));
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
        queue.startImport(library, cli, {}, {id}, {id});
        QTRY_VERIFY(!progress.isEmpty() && progress.last().first().toString().contains("examining"));
        queue.stop(true);
        QVERIFY(run(3000));
        QCOMPARE(store.records().first().value("status").toString(), QString("Cancelled"));
        QVERIFY(published.isEmpty());
        QVERIFY(simulate(complete));
        const auto blocked = library + "/papers-disabled";
        QVERIFY(QDir().rename(library + "/papers", blocked));
        queue.startImport(library, cli, {}, {id}, {id});
        QVERIFY(run());
        QVERIFY(QFileInfo::exists(store.job(id) + "/reply.json"));
        QVERIFY(published.isEmpty());
        QVERIFY(QDir().rename(blocked, library + "/papers"));
        const auto extra = temp.filePath("Next.pdf");
        QVERIFY(QFile::copy(source, extra));
        QFile next(extra);
        QVERIFY(next.open(QIODevice::Append));
        QVERIFY(next.write("\n% Next paper\n") > 0);
        next.close();
        QString nextId;
        bool duplicate = false;
        QVERIFY(store.enqueue(extra, nextId, duplicate).isEmpty());
        QVERIFY(!duplicate);
        const auto vocabPath = library + "/vocabulary.json";
        auto expanded = PaperStore::read(vocabPath);
        auto earlier = example;
        earlier.insert("proposals", QJsonArray{QJsonObject{{"techniqueId", "t1"}, {"category", "marks"},
                      {"label", "Arrows"}, {"page", 3}, {"reason", "Show direction."}}});
        VocabularyGrowth::apply(expanded, earlier);
        QCOMPARE(expanded.value("revision").toInt(), 2);
        QVERIFY(PaperStore::write(vocabPath, expanded));
        cli.path = temp.filePath("missing-cli");
        queue.startImport(library, cli, {}, {id});
        QVERIFY(run());
        QCOMPARE(published.size(), 1);
        QVERIFY(gallery.appendPublished(id));
        QCOMPARE(gallery.count(), 2);
        const auto saved = gallery.publishedPaper(id);
        QCOMPARE(saved.value("vocabularyRevision").toInt(), 1);
        QCOMPARE(saved.value("resolvedVocabularyRevision").toInt(), 3);
        QCOMPARE(saved.value("promptRevision").toInt(), 2);
        QCOMPARE(saved.value("status").toString(), "Complete");
        QCOMPARE(saved.value("reviewIssues").toArray().size(), 1);
        QVERIFY(saved.value("proposals").toArray().isEmpty());
        QCOMPARE(gallery.vocabulary().terms("actionTarget").value("compare-durations").toString(), "Compare Durations");
        QVERIFY(gallery.matches(1, "Compare Durations"));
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
        cli.path = temp.filePath("test cli");
        example.insert("vocabularyRevision", 3);
        QVERIFY(simulate(complete));
        queue.startImport(library, cli, {}, {nextId}, {nextId});
        QVERIFY(run());
        QCOMPARE(published.size(), 2);
        QVERIFY(read(cli.path + ".input").contains("compare-durations"));
        QVERIFY(gallery.appendPublished(nextId));
        QCOMPARE(gallery.publishedPaper(nextId).value("vocabularyRevision").toInt(), 3);
        QCOMPARE(PaperStore::read(vocabPath).value("revision").toInt(), 3);
        example.insert("vocabularyRevision", 1);
        QVERIFY(simulate(complete));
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
    QCOMPARE(reopened.count(), 3);
    int row = 0;
    while (row < reopened.count() && reopened.paperId(row) != published.first().at(1).toString())
        ++row;
    QVERIFY(row < reopened.count());
    QVERIFY(reopened.matches(row, "Corrected after extraction"));
    QWidget parent;
    PdfViewer::showPage(&parent, reopened.sourcePdf(row), reopened.figures(row).last().value("page").toInt());
    auto *view = parent.findChild<QPdfView *>();
    QVERIFY(view);
    QCOMPARE(view->pageNavigator()->currentPage(), 3);
}

void ImportChecks::reviewerSettings()
{
    QTemporaryDir prefs;
    QVERIFY(prefs.isValid());
    const auto folder = prefs.path();
    QCOMPARE(CodexSettings::load(folder).reviewers, 3);
    QSettings legacy(prefs.filePath("codex.ini"), QSettings::IniFormat);
    const auto stub = QStandardPaths::findExecutable("true");
    QVERIFY(!stub.isEmpty());
    legacy.setValue("executable", stub);
    legacy.setValue("timeout", 123);
    legacy.sync();
    CodexDialog dialog(folder, false, nullptr);
    auto *box = dialog.findChild<QSpinBox *>("parallelReviewers");
    QVERIFY(box);
    QCOMPARE(box->minimum(), 1);
    QCOMPARE(box->maximum(), 5);
    QCOMPARE(box->value(), 3);
    box->setValue(5);
    dialog.findChild<QPushButton *>("primary")->click();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    auto settings = CodexSettings::load(folder);
    QCOMPARE(settings.reviewers, 5);
    QCOMPARE(settings.timeout, 123);
    CodexDialog reopened(folder, false, nullptr);
    auto *saved = reopened.findChild<QSpinBox *>("parallelReviewers");
    QCOMPARE(saved->value(), 5);
    saved->setValue(1);
    reopened.reject();
    QCOMPARE(CodexSettings::load(folder).reviewers, 5);
    for (int invalid : {0, 6}) {
        settings.reviewers = invalid;
        QVERIFY(!settings.save(folder));
        legacy.setValue("reviewers", invalid);
        legacy.sync();
        QCOMPARE(CodexSettings::load(folder).reviewers, 3);
    }
}

void ImportChecks::parallelReviewers()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    GalleryLibrary gallery(temp.path());
    QVERIFY(gallery.restore());
    const auto root = gallery.folder();
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto ids = reviewerBatch(root, cli.path);
    QCOMPARE(ids.size(), 4);
    ImportQueue queue;
    PapersDialog dialog(root, queue, {}, nullptr);
    QString progress;
    connect(&queue, &ImportQueue::progress, &dialog, [&](const QString &text) { progress = text; });
    QSignalSpy published(&queue, &ImportQueue::published);
    queue.startImport(root, cli, {}, ids + QStringList{ids.first()}, queue.requestsForRetry(root, ids));
    QTRY_COMPARE_WITH_TIMEOUT(progress.count("examining"), 3, 10000);
    for (int i = 0; i < 3; ++i) {
        QVERIFY(progress.contains(QString("Reviewer %1").arg(i + 1)));
        QVERIFY(progress.contains(QString("test cli-%1.pdf").arg(i)));
    }
    QVERIFY(!QFileInfo::exists(cli.path + ".3.input"));
    QVERIFY(dialog.findChild<QLabel *>("muted")->text().contains(progress));
    QVERIFY(releaseReviewer(cli.path, 1, 1, "Compare Durations"));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(cli.path + ".3.calls"), 10000);
    QCOMPARE(published.size(), 1);
    QCOMPARE(published.first().at(1).toString(), ids.at(1));
    QFile prompt(cli.path + ".3.input");
    QVERIFY(prompt.open(QIODevice::ReadOnly));
    QVERIFY(prompt.readAll().contains("compare-durations"));
    QVERIFY(releaseReviewer(cli.path, 0, 1, "compare durations"));
    QVERIFY(releaseReviewer(cli.path, 2, 1, "Compare Frequencies"));
    QVERIFY(releaseReviewer(cli.path, 3, 2, "Compare Durations"));
    QTRY_VERIFY_WITH_TIMEOUT(!queue.isRunning(), 15000);
    QCOMPARE(published.size(), 4);
    for (const auto &id : ids)
        QVERIFY2(gallery.appendPublished(id), qPrintable(gallery.error()));
    QCOMPARE(PaperStore::read(root + "/vocabulary.json").value("revision").toInt(), 3);
    const auto terms = gallery.vocabulary().terms("actionTarget");
    QVERIFY(terms.contains("compare-durations"));
    QVERIFY(terms.contains("compare-frequencies"));
    for (int i = 0; i < ids.size(); ++i) {
        const auto record = gallery.publishedPaper(ids.at(i));
        QCOMPARE(record.value("vocabularyRevision").toInt(), i == 3 ? 2 : 1);
        const auto decision = record.value("vocabularyDecisions").toArray().first().toObject();
        QCOMPARE(decision.value("outcome").toString(), i == 1 || i == 2 ? "added" : "reused");
        QFile calls(cli.path + QString(".%1.calls").arg(i));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        QCOMPARE(calls.readAll(), "call\n");
    }
}

void ImportChecks::reviewerControls()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    GalleryLibrary gallery(temp.path());
    QVERIFY(gallery.restore());
    const auto root = gallery.folder();
    const PaperStore store(root);
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto ids = reviewerBatch(root, cli.path);
    QCOMPARE(ids.size(), 4);
    QString progress;
    ImportQueue queue;
    connect(&queue, &ImportQueue::progress, &queue, [&](const QString &text) { progress = text; });
    const auto start = [&](int reviewers) {
        progress.clear();
        cli.reviewers = reviewers;
        queue.startImport(root, cli, {}, ids, queue.requestsForRetry(root, ids));
    };
    start(1);
    QTRY_COMPARE_WITH_TIMEOUT(progress.count("examining"), 1, 10000);
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Running"}), QStringList{ids.first()});
    queue.stop(false);
    QVERIFY(queue.wait(3000));
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Paused"}).size(), 4);
    start(5);
    QTRY_COMPARE_WITH_TIMEOUT(progress.count("examining"), 4, 10000);
    queue.stop(true);
    QVERIFY(queue.wait(3000));
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Cancelled"}).size(), 4);
    start(3);
    QTRY_COMPARE_WITH_TIMEOUT(progress.count("examining"), 3, 10000);
    QVERIFY(PaperStore::write(cli.path + ".1.limit", {}));
    QTRY_VERIFY(progress.contains("reduced") && progress.count("examining") == 2);
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Failed"}), QStringList{ids.at(1)});
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Running"}).size(), 2);
    QVERIFY(releaseReviewer(cli.path, 0, 1, "Compare Durations"));
    QTRY_VERIFY_WITH_TIMEOUT(progress.contains("test cli-3.pdf") && progress.count("examining") == 2, 10000);
    queue.stop(false);
    QVERIFY(queue.wait(3000));
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Paused"}).size(), 2);
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Failed"}), QStringList{ids.at(1)});
    QVERIFY(QFileInfo::exists(root + "/papers/" + ids.first() + "/paper.json"));
}

void ImportChecks::removeFromQueue()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    GalleryLibrary gallery(temp.path());
    QVERIFY(gallery.restore());
    const auto root = gallery.folder();
    const PaperStore store(root);
    CodexSettings cli;
    cli.reviewers = 2;
    cli.path = temp.filePath("test cli");
    const auto ids = reviewerBatch(root, cli.path);
    QCOMPARE(ids.size(), 4);
    ImportQueue queue;
    QSignalSpy result(&queue, &ImportQueue::result);
    queue.startImport(root, cli, {}, ids, queue.requestsForRetry(root, ids));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(cli.path + ".0.calls")
                             && QFileInfo::exists(cli.path + ".1.calls"), 10000);
    PapersDialog dialog(root, queue, {}, nullptr);
    auto *list = dialog.findChild<QListWidget *>();
    auto *remove = dialog.findChild<QPushButton *>("removeFromQueue");
    auto *removed = dialog.findChild<QPushButton *>("showRemoved");
    QVERIFY(list && remove && removed);
    for (int i : {3, 0}) {
        const auto found = list->findItems(QString("test cli-%1.pdf").arg(i), Qt::MatchStartsWith);
        QCOMPARE(found.size(), 1);
        list->setCurrentItem(found.first());
        QCOMPARE(dialog.selectedPaperId(), ids.at(i));
        QVERIFY(!remove->isHidden());
        remove->click();
        QCOMPARE(store.pendingJob(ids.at(i)).value("status").toString(), "Skipped");
        QVERIFY(store.intact(ids.at(i)));
    }
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(cli.path + ".2.calls"), 10000);
    removed->click();
    QCOMPARE(list->count(), 2);
    QVERIFY(!remove->isEnabled());
    QVERIFY(!queue.setSkipped(root, ids.first(), false));
    QVERIFY(releaseReviewer(cli.path, 1, 1, "Compare Durations"));
    QVERIFY(releaseReviewer(cli.path, 2, 1, "Compare Durations"));
    QTRY_VERIFY_WITH_TIMEOUT(!queue.isRunning(), 10000);
    QCOMPARE(result.size(), 1);
    QVERIFY(result.first().first().toBool());
    QVERIFY(result.first().at(1).toString().contains("2 removed from queue"));
    QVERIFY(!QFileInfo::exists(cli.path + ".3.calls"));
    for (int i : {1, 2}) {
        QVERIFY(QFileInfo::exists(root + "/papers/" + ids.at(i) + "/paper.json"));
        QVERIFY(!queue.setSkipped(root, ids.at(i), true));
    }
    QCOMPARE(store.records().size(), 2);
    QVERIFY(PaperStore::pendingIds(store.records(true), {"Queued", "Running", "Paused", "Failed"}).isEmpty());
    QVERIFY(queue.requestsForRetry(root, ids).isEmpty());
    QTRY_VERIFY(remove->isEnabled());
    for (int i = 0; i < 2; ++i) {
        QVERIFY(!removed->isHidden());
        QCOMPARE(remove->text(), "Restore to queue");
        remove->click();
    }
    QVERIFY(removed->isHidden());
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Paused"}), QStringList{ids.first()});
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Queued"}), QStringList{ids.last()});
    QVERIFY(!queue.isRunning());
}

void ImportChecks::restoreRemovedPaper()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    GalleryLibrary gallery(temp.path());
    QVERIFY(gallery.restore());
    const auto root = gallery.folder();
    const PaperStore store(root);
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto ids = reviewerBatch(root, cli.path);
    QCOMPARE(ids.size(), 4);
    const auto id = ids.first();
    const auto dir = store.job(id);
    auto job = store.pendingJob(id);
    job.insert("status", "Failed");
    job.insert("message", "Check the figures.");
    QVERIFY(PaperStore::write(dir + "/job.json", job));
    auto reply = PaperStore::read(":/fixtures/extraction.json");
    reply.insert("pagesExamined", QJsonArray{1});
    reply.insert("figures", QJsonArray{});
    reply.insert("techniques", QJsonArray{});
    reply.insert("noTechniqueReason", "No illustrations.");
    QVERIFY(PaperStore::write(dir + "/reply.json", reply));
    {
        ImportQueue queue;
        QVERIFY(queue.setSkipped(root, id, true));
        QVERIFY(queue.setSkipped(root, ids.last(), true));
        QVERIFY(!queue.setSkipped(root, "../papers", true));
        QVERIFY(!queue.setSkipped(root, "fixture-matrix", true));
    }
    ImportQueue reopened;
    const QStringList skipped{id, ids.last()};
    PapersDialog dialog(root, reopened, {}, nullptr);
    QVERIFY(dialog.findChild<QPushButton *>("retryAllFailed")->isHidden());
    QVERIFY(reopened.requestsForRetry(root, skipped).isEmpty());
    // Even a stale batch selection and a fresh folder import must respect removal.
    reopened.startImport(root, cli, {cli.path + "-0.pdf", cli.path + "-3.pdf"}, skipped, {id, ids.last()});
    QVERIFY(reopened.wait(3000));
    QVERIFY(!QFileInfo::exists(cli.path + ".3.calls"));
    QVERIFY(!QFileInfo::exists(root + "/papers/" + id));
    QCOMPARE(PaperStore::read(dir + "/reply.json"), reply);
    QVERIFY(reopened.setSkipped(root, id, false));
    QCOMPARE(store.pendingJob(id), job);
    QCOMPARE(PaperStore::pendingIds(store.records(), {"Failed"}), QStringList{id});
    QVERIFY(reopened.requestsForRetry(root, {id}).isEmpty());
    reopened.startImport(root, cli, {}, {id});
    QVERIFY(reopened.wait(5000));
    QCOMPARE(PaperStore::read(root + "/papers/" + id + "/paper.json").value("status").toString(), "Complete");
    QVERIFY(QFileInfo::exists(cli.path + "-0.pdf"));
    QVERIFY(!QFileInfo::exists(cli.path + ".0.calls"));
}

void ImportChecks::reviewerLimits()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    const auto rejected = [&](const QByteArray &reason) {
        const auto event = "echo '{\"type\":\"turn.failed\",\"error\":{\"message\":\"" + reason + "\"}}'\n";
        QVERIFY(simulateCli(cli.path, {}, event));
    };
    QJsonObject reply;
    rejected("rate_limit_exceeded");
    CodexRequest limited(cli);
    QVERIFY(!limited.analyze("test", 0, reply).isEmpty());
    QVERIFY(limited.limited());
    rejected("Input exceeds context limit at character 14293");
    CodexRequest oversize(cli);
    QVERIFY(!oversize.analyze("test", 0, reply).isEmpty());
    QVERIFY(!oversize.limited());
}

void ImportChecks::retryFailedImports()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QString root;
    {
        GalleryLibrary library(temp.path());
        QVERIFY(library.restore());
        QVERIFY(LibraryFixture::addPaper(library));
        root = library.folder();
    }
    const PaperStore store(root);
    auto reply = PaperStore::read(":/fixtures/extraction.json");
    reply.insert("pagesExamined", QJsonArray{1});
    reply.insert("figures", QJsonArray{});
    reply.insert("techniques", QJsonArray{});
    reply.insert("noTechniqueReason", "No eligible illustrations.");
    CodexSettings cli;
    cli.path = temp.filePath("test cli");
    QVERIFY(simulateCli(cli.path, reply, "echo '{\"type\":\"turn.completed\"}'\n"));
    QVERIFY(cli.save(temp.path()));

    QStringList failed, resumable;
    QHash<QString, QJsonObject> untouched;
    const QStringList states{"Failed", "Needs review", "Failed", "Queued", "Paused", "Running", "Cancelled"};
    for (int i = 0; i < states.size(); ++i) {
        const auto file = temp.filePath(QString("Paper-%1.pdf").arg(i));
        {
            QPdfWriter pdf(file);
            QPainter painter(&pdf);
            painter.drawText(100, 100, QString("Test paper %1").arg(i));
        }
        QString id;
        bool duplicate = false;
        QVERIFY(store.enqueue(file, id, duplicate).isEmpty());
        QVERIFY(!duplicate);
        const auto path = store.job(id) + "/job.json";
        auto job = PaperStore::read(path);
        job.insert("status", states.at(i));
        QVERIFY(PaperStore::write(path, job));
        if (i < 3) {
            failed << id;
        } else {
            untouched.insert(path, job);
            if (states.at(i) != "Cancelled")
                resumable << id;
        }
    }
    QVERIFY(PaperStore::write(store.job(failed.at(1)) + "/reply.json", reply));
    const auto original = store.records();
    ImportQueue idle;
    QVERIFY(idle.requestsForRetry(root, {failed.at(1)}).isEmpty());
    QCOMPARE(idle.requestsForRetry(root, failed), (QSet<QString>{failed.first(), failed.last()}));
    MainWindow window(temp.path());
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QPushButton *papers = nullptr;
    for (auto *button : window.findChildren<QPushButton *>()) {
        if (button->text() == "Papers")
            papers = button;
    }
    QVERIFY(papers);
    for (const auto choice : {QMessageBox::Cancel, QMessageBox::Ok}) {
        int confirmations = 0;
        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<PapersDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            QTimer::singleShot(2000, dialog, &QDialog::reject);
            auto *list = dialog->findChild<QListWidget *>();
            list->setCurrentRow(list->count() - 1);
            QCOMPARE(dialog->selectedPaperId(), "fixture-matrix");
            auto *retry = dialog->findChild<QPushButton *>("retryAllFailed");
            QVERIFY(retry && retry->isVisible());
            QCOMPARE(retry->text(), "Retry all failed (3)");
            QTimer::singleShot(0, &window, [&] {
                auto *prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                QVERIFY(prompt);
                QTimer::singleShot(2000, prompt, &QDialog::reject);
                ++confirmations;
                QVERIFY(prompt->text().contains("2 papers"));
                QVERIFY(prompt->informativeText().contains("1 saved analysis locally"));
                prompt->button(choice)->click();
            });
            retry->click();
        });
        papers->click();
        QCOMPARE(confirmations, 1);
        if (choice == QMessageBox::Cancel) {
            QCOMPARE(store.records(), original);
            QVERIFY(!QFileInfo::exists(cli.path + ".calls"));
        }
    }
    QTRY_COMPARE_WITH_TIMEOUT(papers->text(), QString("Papers"), 10000);
    for (const auto &id : failed) {
        QVERIFY(!QFileInfo::exists(store.job(id)));
        QCOMPARE(PaperStore::read(root + "/papers/" + id + "/paper.json").value("status").toString(), "Complete");
    }
    QFile calls(cli.path + ".calls");
    QVERIFY(calls.open(QIODevice::ReadOnly));
    QCOMPARE(calls.readAll().count("call\n"), 2);
    for (auto it = untouched.begin(); it != untouched.end(); ++it)
        QCOMPARE(PaperStore::read(it.key()), it.value());
    PapersDialog after(root, idle, {}, &window);
    QVERIFY(after.findChild<QPushButton *>("retryAllFailed")->isHidden());
    for (auto *button : after.findChildren<QPushButton *>()) {
        if (button->text() == "Resume batch")
            button->click();
    }
    resumable.sort();
    QCOMPARE(after.retryIds(), resumable);
}

bool ImportChecks::simulateCli(const QString &path, const QJsonObject &reply, const QByteArray &end)
{
    QFile script(path);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const auto json = QJsonDocument(reply).toJson(QJsonDocument::Compact);
    const QJsonObject event{{"type", "item.completed"},
                            {"item", QJsonObject{{"type", "agent_message"}, {"text", QString::fromUtf8(json)}}}};
    script.write("#!/bin/sh\necho call >> \"$0.calls\"\nprintf '%s\\n' \"$@\" > \"$0.args\"\ncat > \"$0.input\"\n"
                 "echo '{\"type\":\"turn.started\"}'\ncat <<'DATA'\n");
    script.write(QJsonDocument(event).toJson(QJsonDocument::Compact));
    script.write("\nDATA\n");
    script.write(end);
    script.close();
    return script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

QStringList ImportChecks::reviewerBatch(const QString &root, const QString &program)
{
    QFile script(program);
    if (!script.open(QIODevice::WriteOnly))
        return {};
    script.write(R"(#!/bin/sh
set -e
cat > prompt
for i in 0 1 2 3; do
    if grep -q "Marker$i" prompt; then
        cp prompt "$0.$i.input"
        echo call >> "$0.$i.calls"
        echo '{"type":"turn.started"}'
        while [ ! -f "$0.$i.reply" ]; do
            if [ -f "$0.$i.limit" ]; then
                echo '{"type":"turn.failed","error":{"message":"HTTP 429"}}'
                exit 1
            fi
            sleep 0.05
        done
        tr -d '\n' < "$0.$i.reply"
        echo
        echo '{"type":"turn.completed"}'
        exit 0
    fi
done
exit 1
)");
    script.close();
    if (!script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return {};
    QStringList ids;
    for (int i = 0; i < 4; ++i) {
        const auto file = program + QString("-%1.pdf").arg(i);
        {
            QPdfWriter pdf(file);
            pdf.setResolution(72);
            QPainter painter(&pdf);
            painter.drawText(50, 50, QString("Marker%1").arg(i));
        }
        QString id;
        bool duplicate = false;
        if (!PaperStore(root).enqueue(file, id, duplicate).isEmpty() || duplicate)
            return {};
        ids << id;
    }
    return ids;
}

bool ImportChecks::releaseReviewer(const QString &program, int index, int revision, const QString &label)
{
    auto reply = PaperStore::read(":/fixtures/extraction.json");
    reply.insert("vocabularyRevision", revision);
    reply.insert("pagesExamined", QJsonArray{1});
    auto figure = reply.value("figures").toArray().first().toObject();
    figure.insert("page", 1);
    reply.insert("figures", QJsonArray{figure});
    auto card = reply.value("techniques").toArray().first().toObject();
    card.insert("figureIds", QJsonArray{"f1"});
    card.insert("evidence", QJsonArray{QJsonObject{{"page", 1}, {"section", "Test"}}});
    reply.insert("techniques", QJsonArray{card});
    reply.insert("proposals", QJsonArray{QJsonObject{{"techniqueId", "t1"}, {"category", "actionTarget"},
                 {"label", label}, {"page", 1}, {"reason", "Compare the selected intervals."}}});
    const auto json = QJsonDocument(reply).toJson(QJsonDocument::Compact);
    const QJsonObject item{{"type", "agent_message"}, {"text", QString::fromUtf8(json)}};
    return PaperStore::write(program + QString(".%1.reply").arg(index), {{"type", "item.completed"}, {"item", item}});
}
