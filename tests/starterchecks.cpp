#include "starterchecks.h"
#include "model/codexrequest.h"
#include "model/gallerylibrary.h"
#include "model/extractioncontract.h"
#include "model/importqueue.h"
#include "model/paperstore.h"
#include "model/paperreview.h"
#include "model/reviewendpoint.h"
#include "model/reviewserver.h"
#include "model/reviewtools.h"
#include "model/tagexplorer.h"
#include "model/vocabularygrowth.h"
#include "view/codexdialog.h"
#include "view/gallerystyle.h"
#include "view/galleryview.h"
#include "view/papersdialog.h"
#include "view/techniquedetail.h"
#include "view/pdfviewer.h"
#include "view/mainwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocalSocket>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QThreadPool>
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

void StarterChecks::automaticVocabulary()
{
    QTemporaryDir prefs;
    QVERIFY(prefs.isValid());
    QString root;
    {
        GalleryLibrary library(prefs.path());
        QVERIFY(library.restore());
        root = library.folder();
    }
    const auto path = root + "/papers/sample-matrix/paper.json";
    const auto vocabularyPath = root + "/vocabulary.json";
    const auto seed = PaperStore::read(vocabularyPath);
    auto old = PaperStore::read(path);
    const auto suggestion = [](const QString &key, const QString &label, int page = 3) {
        return QJsonObject{{"category", key}, {"label", label}, {"techniqueId", "t1"},
                           {"page", page}, {"reason", "The caption describes this task."}};
    };
    old.insert("pagesExamined", QJsonArray{1, 2, 3, 4});
    old.insert("status", "Needs review");
    old.insert("proposals", QJsonArray{suggestion("actionTarget", " identify   conflicts "),
                                      suggestion("actionTarget", "Identify Conflict"),
                                      suggestion("actionTarget", "Identify dependency"),
                                      suggestion("generalization", "Node link diagrams"),
                                      suggestion("generalization", "Voronoi treemap"),
                                      suggestion("generalization", "Kiviat diagram (radar chart)"),
                                      suggestion("generalization", "Spider chart"),
                                      suggestion("marks", "Text glyphs"),
                                      suggestion("generalization", "uml state chart"),
                                      suggestion("facet", "Related diagrams"),
                                      suggestion("domain", "Layout algorithm"),
                                      suggestion("reduce", "Unknown"),
                                      suggestion("domain", "Missing evidence", 9),
                                      suggestion("marks", "<invalid>")});
    QVERIFY(PaperStore::write(path, old));
    auto edited = old;
    auto definitions = seed;
    edited.insert("editHistory", QJsonArray{QJsonObject{{"techniqueId", "t1"},
                  {"changes", QJsonObject{{"tags", QJsonObject{}}}}}});
    VocabularyGrowth::apply(definitions, edited);
    QCOMPARE(definitions, seed);
    QCOMPARE(edited.value("techniques"), old.value("techniques"));
    QCOMPARE(edited.value("vocabularyDecisions").toArray().first().toObject().value("outcome").toString(), "kept-edit");
    QVERIFY(!PaperStore::saveAutomatic(path, edited, old));
    QCOMPARE(PaperStore::read(path), old);
    QVERIFY(!QFileInfo::exists(path + ".before-automatic"));
    QJsonObject saved;
    {
        GalleryLibrary library(prefs.path());
        QVERIFY2(library.restore(), qPrintable(library.error()));
        definitions = PaperStore::read(vocabularyPath);
        QVERIFY(VocabularyGrowth::compatible(seed, definitions));
        QVERIFY(!VocabularyGrowth::compatible(definitions, seed));
        auto changed = definitions;
        auto categories = changed.value("categories").toObject();
        auto marks = categories.value("marks").toObject();
        auto labels = marks.value("terms").toObject();
        labels.insert("areas", "Other");
        marks.insert("terms", labels);
        categories.insert("marks", marks);
        changed.insert("categories", categories);
        QVERIFY(!VocabularyGrowth::compatible(seed, changed));
        QCOMPARE(definitions.value("revision").toInt(), 2);
        QCOMPARE(PaperStore::read(vocabularyPath + ".before-automatic"), seed);
        QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
        saved = library.publishedPaper("sample-matrix");
        QCOMPARE(saved.value("vocabularyRevision").toInt(), 1);
        QCOMPARE(saved.value("resolvedVocabularyRevision").toInt(), 2);
        QCOMPARE(saved.value("status").toString(), "Complete");
        QVERIFY(saved.value("proposals").toArray().isEmpty());
        const auto decisions = PaperReview(root, saved).summary("v2").value("vocabularyDecisions").toArray();
        QCOMPARE(decisions.size(), old.value("proposals").toArray().size());
        QCOMPARE(decisions.first().toObject().value("page").toInt(), 3);
        QCOMPARE(decisions.at(1).toObject().value("outcome").toString(), "reused");
        QCOMPARE(decisions.at(1).toObject().value("termId").toString(), "identify-conflicts");
        const auto tags = library.technique(0).value("tags").toObject();
        QCOMPARE(tags.value("actionTarget").toArray(), (QJsonArray{"identify-dependencies", "identify-conflicts"}));
        QCOMPARE(tags.value("facet").toArray(), QJsonArray{"none"});
        QCOMPARE(tags.value("domain").toArray(), QJsonArray{"source-code-comprehension-and-analysis"});
        QCOMPARE(tags.value("marks").toArray(), (QJsonArray{"areas", "text"}));
        QCOMPARE(tags.value("reduce").toArray(), QJsonArray{});
        QCOMPARE(tags.value("generalization").toArray(),
                 (QJsonArray{"adjacency-matrix", "node-link-diagram", "treemap", "radar-chart", "uml-state-chart"}));
        const TagExplorer index(library);
        QCOMPARE(index.term("generalization", "radar-chart"), "Radar chart");
        QCOMPARE(index.term("generalization", "uml-state-chart"), "UML state chart");
        QCOMPARE(index.term("actionTarget", "identify-conflicts"), "Identify Conflicts");
    }
    {
        GalleryLibrary reopened(prefs.path());
        QVERIFY(reopened.restore());
        QCOMPARE(PaperStore::read(vocabularyPath), definitions);
        QCOMPARE(PaperStore::read(path), saved);
        QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
    }
    // Simulate a stop between saving definitions and publishing the paper.
    QVERIFY(PaperStore::write(path, old));
    GalleryLibrary recovered(prefs.path());
    QVERIFY(recovered.restore());
    QCOMPARE(PaperStore::read(vocabularyPath), definitions);
    QCOMPARE(recovered.publishedPaper("sample-matrix").value("techniques"), saved.value("techniques"));
    QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
    auto tags = recovered.technique(0).value("tags").toObject();
    tags.insert("actionTarget", QJsonArray{"identify-dependencies"});
    QVERIFY(recovered.update(0, {{"tags", tags}}));
    QVERIFY(recovered.restore());
    QCOMPARE(recovered.technique(0).value("tags").toObject(), tags);
}

void StarterChecks::lightDropdowns()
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

bool StarterChecks::simulateCli(const QString &path, const QJsonObject &reply, const QByteArray &end)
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

void StarterChecks::reviewerSettings()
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

QStringList StarterChecks::reviewerBatch(const QString &root, const QString &program)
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

bool StarterChecks::releaseReviewer(const QString &program, int index, int revision, const QString &label)
{
    auto reply = PaperStore::read(":/gallery/sample.json");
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

void StarterChecks::parallelReviewers()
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

void StarterChecks::reviewerControls()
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

void StarterChecks::reviewerLimits()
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

void StarterChecks::retryFailedImports()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QString root;
    {
        GalleryLibrary library(temp.path());
        QVERIFY(library.restore());
        root = library.folder();
    }
    const PaperStore store(root);
    auto reply = PaperStore::read(":/gallery/sample.json");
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
            QCOMPARE(dialog->selectedPaperId(), "sample-matrix");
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

void StarterChecks::exploreTags()
{
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QCOMPARE(TagExplorer(library).rows().size(), 1);
    const auto root = library.folder();
    const QString id = "saved-paper";
    const auto folder = root + "/papers/" + id;
    QVERIFY(QDir().mkpath(folder + "/images"));
    auto doc = library.publishedPaper("sample-matrix");
    doc.remove("sample");
    doc.insert("paperId", id);
    doc.insert("paper", QJsonObject{{"title", "A published paper"}, {"venue", "Test venue"}, {"year", 2003}});
    QJsonArray figures;
    for (const auto &value : doc.value("figures").toArray()) {
        auto image = value.toObject();
        const auto path = image.value("imagePath").toString();
        const auto copy = QString(path).replace("sample-matrix", id);
        QVERIFY(QFile::copy(root + "/" + path, root + "/" + copy));
        image.insert("imagePath", copy);
        figures.append(image);
    }
    doc.insert("figures", figures);
    auto first = library.technique(0);
    first.insert("notes", "LOCAL-NOTE");
    auto second = first;
    second.insert("id", "t2");
    auto tags = second.value("tags").toObject();
    tags.insert("datasetType", QJsonArray{"tree", "table"});
    tags.insert("generalization", QJsonArray{"node-link-diagram"});
    tags.insert("reduce", QJsonArray{"none"});
    second.insert("tags", tags);
    auto removed = first;
    removed.insert("removed", true);
    removed.insert("id", "deleted");
    doc.insert("techniques", QJsonArray{first, second, removed});
    const auto path = folder + "/paper.json";
    QVERIFY(PaperStore::write(path, doc));
    QVERIFY(library.appendPublished(id));
    const TagExplorer all(library);
    QVERIFY(all.mixed());
    QCOMPARE(all.rows().size(), 2);
    QCOMPARE(all.totals().value("papers").toInt(), 1);
    QCOMPARE(TagExplorer(library, {{"includeSample", true}}).rows().size(), 3);
    const auto page = all.find(0, 1);
    QCOMPARE(page.value("nextOffset").toInt(), 1);
    QCOMPARE(all.find(1, 1).value("results").toArray().first().toObject().value("techniqueId").toString(), "t2");
    QVERIFY(!ReviewEndpoint::encode(page).contains("LOCAL-NOTE"));
    const auto cells = all.matrix("actionTarget", "source").value("cells").toArray();
    QCOMPARE(cells.size(), 1);
    QCOMPARE(cells.first().toObject().value("techniques").toInt(), 2);
    QCOMPARE(cells.first().toObject().value("papers").toInt(), 1);
    QJsonObject filters;
    TagExplorer::toggle(filters, "datasetType", "network", false);
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", false);
    QVERIFY(TagExplorer(library, filters).rows().isEmpty());
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", true);
    TagExplorer::toggle(filters, "actionTarget", "identify-dependencies", false);
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{1});
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", true);
    TagExplorer::toggle(filters, "datasetType", "tree", false);
    QCOMPARE(TagExplorer(library, filters).rows().size(), 2);
    TagExplorer::narrow(filters, "reduce", "@unknown");
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{1});
    TagExplorer::narrow(filters, "reduce", "none");
    TagExplorer::narrow(filters, "year", "2003");
    TagExplorer::narrow(filters, "venue", "Test venue");
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{2});
    TagExplorer::narrow(filters, "datasetType", "missing");
    QVERIFY(!TagExplorer(library, filters).error().isEmpty());
    QCOMPARE(PaperStore::read(path), doc);
    QVERIFY(!QFileInfo::exists(path + ".previous"));
    QVERIFY(!QFileInfo::exists(folder + "/paper.pdf"));
    tags.insert("reduce", QJsonArray{"filter"});
    QVERIFY(library.update(2, {{"tags", tags}}));
    const auto updated = TagExplorer(library).overview("reduce").value("categories").toArray().first().toObject();
    for (const auto &item : updated.value("terms").toArray()) {
        if (item.toObject().value("id") == "filter")
            QCOMPARE(item.toObject().value("techniques").toInt(), 1);
    }
}

void StarterChecks::browseTags()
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

void StarterChecks::reviewPaper()
{
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(library.update(0, {{"notes", "PRIVATE-NOTE"}}));
    const auto id = library.paperId(0);
    auto doc = library.publishedPaper(id);
    doc.insert("reviewIssues", QJsonArray{QJsonObject{{"page", 3}, {"reason", "Check"}, {"notes", "PRIVATE-NOTE"}}});
    doc.insert("proposals", QJsonArray{QJsonObject{{"category", "marks"}, {"label", "New term"}, {"page", 4}}});
    const PaperReview review(library.folder(), doc);
    const auto paper = review.summary("one");
    const QJsonObject expected{{"techniques", 1}, {"reviewIssues", 1}, {"proposals", 1}};
    QCOMPARE(paper.value("counts").toObject(), expected);
    QVERIFY(paper.value("reviewIssues") != review.summary("two").value("reviewIssues"));
    const auto card = review.technique("t1", library.vocabulary());
    QCOMPARE(card.value("figures").toArray().size(), 2);
    QCOMPARE(card.value("tags").toObject().size(), 11);
    const auto data = ReviewEndpoint::encode(paper) + ReviewEndpoint::encode(card);
    for (const auto *key : {"imagePath", "PRIVATE-NOTE", "editHistory", "notes"})
        QVERIFY(!data.contains(key));
    QCOMPARE(review.technique("other", library.vocabulary()).value("error").toString(), "unknown_technique");
    QJsonObject args{{"scopeId", "a"}, {"paperId", id}, {"figureId", "f2"}};
    QVERIFY(ReviewTools::accepts("get_evidence", args));
    QCOMPARE(review.evidence(args).value("page").toInt(), 4);
    args.insert("page", 1);
    QVERIFY(!ReviewTools::accepts("get_evidence", args));
    args.remove("figureId");
    args.insert("region", QJsonArray{0, 0.5, 0.5, 0.51});
    QVERIFY(!ReviewTools::accepts("get_evidence", args));
    args.insert("region", QJsonArray{0, 0.5, 0.5, 0.5});
    QVERIFY(ReviewTools::accepts("get_evidence", args));
    args.insert("path", "paper.pdf");
    QVERIFY(!ReviewTools::accepts("get_evidence", args));
    QVERIFY(!ReviewTools::accepts("show_in_gallery", {}));
    QCOMPARE(ReviewTools::definitions().size(), 10);
    QJsonObject matrix{{"scopeId", "a"}, {"rowCategory", "actionTarget"}, {"columnCategory", "generalization"}};
    QVERIFY(ReviewTools::accepts("get_tag_matrix", matrix));
    matrix.insert("columnCategory", "actionTarget");
    QVERIFY(!ReviewTools::accepts("get_tag_matrix", matrix));
    QVERIFY(!ReviewTools::accepts("find_techniques", {{"scopeId", "a"}, {"limit", 51}}));
    QVERIFY(!ReviewTools::accepts("find_techniques", {{"scopeId", "a"}, {"query", "PRIVATE-NOTE"}}));
    QVERIFY(!ReviewTools::accepts("find_techniques", {{"scopeId", "a"}, {"include", QJsonObject{{"notes", QJsonArray{"x"}}}}}));
}

void StarterChecks::reviewConnection()
{
    const auto helper = qEnvironmentVariable("GALLERY_TEST_HELPER");
    if (helper.isEmpty())
        QSKIP("Set GALLERY_TEST_HELPER to the absolute path of the built gallery executable.");
    if (!ReviewEndpoint::discover().isEmpty())
        QSKIP("Another gallery is already offering a review.");
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto prefs = temp.filePath("prefs");
    QString root;
    {
        GalleryLibrary library(prefs);
        QVERIFY(library.restore());
        QVERIFY(library.update(0, {{"notes", "PRIVATE-NOTE"}}));
        root = library.folder();
    }
    const auto dir = root + "/papers/sample-matrix";
    const auto before = PaperStore::read(dir + "/paper.json");
    {
        QPdfWriter pdf(dir + "/paper.pdf");
        pdf.setResolution(72);
        QPainter painter(&pdf);
        painter.drawText(40, 60, "TestPage");
        painter.fillRect(50, 500, 120, 90, Qt::blue);
    }
    QProcess first, second;
    int serial = 0;
    const auto request = [&serial](QProcess &process, QString method, QJsonObject params) {
        const QJsonObject rpc{{"jsonrpc", "2.0"}, {"id", ++serial}, {"method", method}, {"params", params}};
        process.write(ReviewEndpoint::encode(rpc));
        if (!QTest::qWaitFor([&process] { return process.canReadLine(); }, 20000))
            return QJsonObject{};
        const auto response = QJsonDocument::fromJson(process.readLine()).object();
        return response.value("id") == serial ? response.value("result").toObject() : QJsonObject{};
    };
    for (auto *client : {&first, &second}) {
        client->start(helper, {"--mcp"});
        QVERIFY(client->waitForStarted());
        const auto start = request(*client, "initialize", {{"protocolVersion", "2025-11-25"}});
        QCOMPARE(start.value("protocolVersion").toString(), "2025-11-25");
        client->write("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n");
        QCOMPARE(request(*client, "tools/list", {}).value("tools").toArray().size(), 10);
    }
    const auto call = [&request, &first](QString name, QJsonObject args = {}) {
        return request(first, "tools/call", {{"name", name}, {"arguments", args}}).value("structuredContent").toObject();
    };
    QCOMPARE(call("gallery_status").value("state").toString(), "no_shared_window");
    MainWindow window(prefs);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const auto button = [&window](QString name) -> QPushButton * {
        for (auto *candidate : window.findChildren<QPushButton *>()) {
            if (candidate->text() == name && candidate->isVisible())
                return candidate;
        }
        return nullptr;
    };
    const auto offer = [&window, &button] {
        QTimer::singleShot(0, &window, [&button] {
            if (auto *share = button("Review with Codex"))
                share->click();
            else if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->reject();
        });
        QTimer::singleShot(3000, &window, [] {
            if (auto *warning = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                warning->reject();
        });
        button("Papers")->click();
    };
    QVERIFY(button("Papers"));
    offer();
    const auto ready = call("gallery_status");
    QCOMPARE(ready.value("state").toString(), "ready");
    QVERIFY(!ready.contains("paperId"));
    QCOMPARE(call("gallery_connect").value("state").toString(), "pending");
    QCOMPARE(call("get_context").value("error").toString(), "not_connected");
    QVERIFY(button("Decline"));
    button("Decline")->click();
    QCOMPARE(call("gallery_status").value("state").toString(), "no_shared_window");
    offer();
    const auto pending = call("gallery_connect");
    const auto code = pending.value("code").toString();
    QCOMPARE(code.size(), 6);
    bool matches = false;
    for (auto *label : window.findChildren<QLabel *>("title"))
        matches |= label->isVisible() && label->text().contains(code);
    QVERIFY(matches);
    QVERIFY(button("Allow"));
    button("Allow")->click();
    const auto status = call("gallery_status");
    QCOMPARE(status.value("state").toString(), "connected");
    QCOMPARE(status.value("scope").toString(), "paper");
    QCOMPARE(call("get_tag_overview", {{"scopeId", status.value("scopeId")}}).value("error").toString(), "outside_scope");
    const auto other = request(second, "tools/call", {{"name", "gallery_connect"}}).value("structuredContent").toObject();
    QCOMPARE(other.value("error").toString(), "busy");
    QVERIFY(!other.contains("code") && !other.contains("paperId"));
    QJsonObject scope{{"scopeId", status.value("scopeId")}, {"paperId", status.value("paperId")},
                      {"recordRevision", status.value("recordRevision")}};
    auto wrong = scope;
    wrong.insert("paperId", "another-paper");
    QCOMPARE(call("get_paper", wrong).value("error").toString(), "outside_scope");
    wrong = scope;
    wrong.insert("recordRevision", "older");
    QCOMPARE(call("get_paper", wrong).value("error").toString(), "stale_record");
    const auto summary = call("get_paper", scope);
    QCOMPARE(summary.value("techniques").toArray().size(), 1);
    auto *cards = window.findChild<QListWidget *>("cards");
    QTest::mouseClick(cards->viewport(), Qt::LeftButton, {}, cards->visualItemRect(cards->item(0)).center());
    const auto current = call("get_context");
    QCOMPARE(current.value("techniqueId").toString(), "t1");
    QCOMPARE(current.value("figureId").toString(), "f1");
    window.findChildren<QPushButton *>("thumb").last()->click();
    const auto next = call("get_context");
    QCOMPARE(next.value("figureId").toString(), "f2");
    QVERIFY(next.value("selectionRevision").toInt() > current.value("selectionRevision").toInt());
    auto args = scope;
    args.insert("techniqueId", "t1");
    const auto detail = call("get_technique", args);
    QCOMPARE(detail.value("coverId").toString(), "f1");
    const auto bytes = ReviewEndpoint::encode(detail) + ReviewEndpoint::encode(summary);
    QVERIFY(!bytes.contains("PRIVATE-NOTE") && !bytes.contains(root.toUtf8()));
    const auto evidence = [&request, &first](QJsonObject args) {
        const auto output = request(first, "tools/call", {{"name", "get_evidence"}, {"arguments", args}});
        const auto part = output.value("content").toArray().at(1).toObject();
        const auto image = QImage::fromData(QByteArray::fromBase64(part.value("data").toString().toLatin1()));
        return qMakePair(output.value("structuredContent").toObject(), image);
    };
    args = scope;
    args.insert("figureId", "f2");
    const auto crop = evidence(args);
    QVERIFY(!crop.second.isNull());
    QCOMPARE(crop.first.value("page").toInt(), 4);
    args = scope;
    args.insert("page", 1);
    const auto page = evidence(args);
    QVERIFY(!page.second.isNull());
    QVERIFY(page.first.value("text").toString().contains("TestPage"));
    args.insert("region", QJsonArray{0, 0.5, 0.5, 0.5});
    args.insert("format", "image");
    const auto region = evidence(args);
    QVERIFY(!region.second.isNull() && !region.first.contains("text"));
    auto *navigation = window.findChild<QCheckBox *>("allowNavigation");
    QVERIFY(navigation && navigation->isVisible() && !navigation->isChecked());
    auto target = scope;
    target.insert("techniqueId", "t1");
    target.insert("figureId", "f1");
    target.insert("reason", "Use this matrix to compare dependencies.");
    QCOMPARE(call("show_in_gallery", target).value("error").toString(), "navigation_disabled");
    navigation->click();
    QVERIFY(call("gallery_status").value("navigationAllowed").toBool());
    auto invalid = target;
    invalid.insert("paperId", "other");
    QCOMPARE(call("show_in_gallery", invalid).value("error").toString(), "outside_scope");
    invalid = target;
    invalid.insert("figureId", "absent");
    QCOMPARE(call("show_in_gallery", invalid).value("error").toString(), "unknown_figure");
    QDialog editor(&window);
    editor.setModal(true);
    editor.show();
    QCOMPARE(call("show_in_gallery", target).value("error").toString(), "busy");
    editor.close();
    QVERIFY(call("show_in_gallery", target).value("displayed").toBool());
    auto *preview = window.findChild<TechniqueDetail *>("codexSuggestion");
    QVERIFY(preview && preview->isVisible());
    QCOMPARE(call("get_context").value("figureId").toString(), "f1");
    QVERIFY(!button("Edit technique") && !button("Edit tags"));
    bool explanation = false;
    for (auto *label : preview->findChildren<QLabel *>())
        explanation |= label->text() == target.value("reason").toString();
    QVERIFY(explanation);
    QVERIFY(button("←  Back"));
    button("←  Back")->click();
    QCOMPARE(call("get_context").value("figureId").toString(), "f2");
    QCOMPARE(PaperStore::read(dir + "/paper.json"), before);
    auto *cover = window.findChild<QPushButton *>("cover");
    QVERIFY(cover && cover->isEnabled());
    cover->click();
    QCOMPARE(call("get_paper", scope).value("error").toString(), "stale_record");
    const auto updated = call("gallery_status");
    QVERIFY(updated.value("recordRevision") != status.value("recordRevision"));
    QCOMPARE(updated.value("scopeId"), status.value("scopeId"));
    QVERIFY(button("Stop sharing"));
    button("Stop sharing")->click();
    QCOMPARE(call("get_paper", scope).value("error").toString(), "no_shared_window");
    QAction *review = nullptr;
    for (auto *action : window.findChildren<QAction *>()) {
        if (action->text() == "Review with Codex…")
            review = action;
    }
    QVERIFY(review);
    review->trigger();
    QCOMPARE(call("gallery_connect").value("state").toString(), "pending");
    QVERIFY(button("Allow"));
    button("Allow")->click();
    QCOMPARE(call("get_paper", scope).value("error").toString(), "outside_scope");
    button("Stop sharing")->click();
    QAction *explore = nullptr;
    for (auto *action : window.findChildren<QAction *>()) {
        if (action->text() == "Explore library tags…")
            explore = action;
    }
    QVERIFY(explore);
    explore->trigger();
    QCOMPARE(call("gallery_connect").value("state").toString(), "pending");
    QCOMPARE(call("find_techniques", {{"scopeId", "a"}}).value("error").toString(), "not_connected");
    QVERIFY(button("Allow"));
    button("Allow")->click();
    const auto tags = call("gallery_status");
    QCOMPARE(tags.value("scope").toString(), "library_tags");
    QVERIFY(!tags.value("navigationAllowed").toBool());
    QVERIFY(!tags.contains("paperId"));
    const auto sid = tags.value("scopeId");
    QCOMPARE(call("get_paper", {{"scopeId", sid}, {"paperId", "sample-matrix"}}).value("error").toString(), "outside_scope");
    QCOMPARE(call("get_evidence", {{"scopeId", sid}, {"paperId", "sample-matrix"}, {"page", 1}})
                 .value("error").toString(), "outside_scope");
    QJsonObject filter{{"scopeId", sid}, {"include", QJsonObject{{"datasetType", QJsonArray{"network"}}}}};
    const auto results = call("find_techniques", filter);
    QCOMPARE(results.value("techniques").toInt(), 1);
    QCOMPARE(results.value("papers").toInt(), 1);
    QVERIFY(!ReviewEndpoint::encode(results).contains("PRIVATE-NOTE"));
    QVERIFY(!ReviewEndpoint::encode(results).contains(root.toUtf8()));
    const auto overview = call("get_tag_overview", {{"scopeId", sid}, {"category", "datasetType"}});
    QCOMPARE(overview.value("categories").toArray().size(), 1);
    filter.insert("rowCategory", "actionTarget");
    filter.insert("columnCategory", "generalization");
    const auto matrix = call("get_tag_matrix", filter);
    QCOMPARE(matrix.value("cells").toArray().size(), 1);
    filter.insert("exclude", QJsonObject{{"datasetType", QJsonArray{"not-a-term"}}});
    QCOMPARE(call("get_tag_matrix", filter).value("error").toString(), "invalid_filter");
    window.findChild<QLineEdit *>("search")->setText("PRIVATE-NOTE");
    const auto visible = call("get_context");
    QVERIFY(visible.value("filter").toObject().value("hasSearch").toBool());
    QVERIFY(!ReviewEndpoint::encode(visible).contains("PRIVATE-NOTE"));
    navigation->click();
    QJsonObject suggestion{{"scopeId", sid}, {"paperId", "sample-matrix"}, {"techniqueId", "t1"}};
    const auto shown = call("show_in_gallery", suggestion);
    QVERIFY(shown.value("displayed").toBool());
    QVERIFY(!shown.contains("figureId") && !shown.contains("notes"));
    QVERIFY(button("←  Back"));
    button("←  Back")->click();
    QCOMPARE(window.findChild<QLineEdit *>("search")->text(), "PRIVATE-NOTE");
    navigation->click();
    QCOMPARE(call("show_in_gallery", suggestion).value("error").toString(), "navigation_disabled");
    for (auto *client : {&first, &second}) {
        client->closeWriteChannel();
        QVERIFY(client->waitForFinished());
        QCOMPARE(client->exitCode(), 0);
    }
    QTRY_VERIFY(ReviewEndpoint::discover().isEmpty());
    QVERIFY(!button("Stop sharing"));
}

void StarterChecks::galleryCommands()
{
    const auto helper = qEnvironmentVariable("GALLERY_TEST_HELPER");
    if (helper.isEmpty() || !ReviewEndpoint::discover().isEmpty())
        QSKIP("Run with the application executable and no other active gallery offer.");
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(library.update(0, {{"notes", "PRIVATE-NOTE"}}));
    QJsonObject filter{{"include", QJsonObject{{"datasetType", QJsonArray{"network"}}}},
                       {"rowCategory", "datasetType"}, {"columnCategory", "marks"}, {"hasSearch", true}};
    int displayed = -1;
    ReviewServer server(library, [&filter] {
        return QJsonObject{{"paperId", "sample-matrix"}, {"techniqueId", "t1"}, {"filter", filter}};
    });
    connect(&server, &ReviewServer::previewRequested, this, [&displayed](int row, int, const QString &, bool &ok) {
        displayed = row;
        ok = true;
    }, Qt::DirectConnection);
    const auto run = [&helper](QStringList args, const QString &thread = "test-chat-one") {
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment();
        if (thread.isEmpty())
            env.remove("CODEX_THREAD_ID");
        else
            env.insert("CODEX_THREAD_ID", thread);
        process.setProcessEnvironment(env);
        process.start(helper, QStringList{"gallery", "--json"} + args);
        if (!process.waitForStarted() || !QTest::qWaitFor([&process] {
                return process.state() == QProcess::NotRunning;
            }, 10000))
            return QJsonObject{};
        return QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    };
    QCOMPARE(run({"--help"}).value("tools").toArray().size(), 10);
    QCOMPARE(run({"status"}).value("state").toString(), "no_shared_window");
    QVERIFY(server.startTags().isEmpty());
    QCOMPARE(run({"status"}).value("state").toString(), "ready");
    QVERIFY(server.code().isEmpty());
    const auto pending = run({"connect"});
    QCOMPARE(pending.value("state").toString(), "pending");
    QCOMPARE(pending.value("code").toString().size(), 6);
    QCOMPARE(pending.value("code").toString(), server.code());
    QVERIFY(!pending.contains("session") && !pending.contains("scopeId"));
    QCOMPARE(run({"context"}).value("error").toString(), "not_connected");
    const auto other = run({"connect"}, "test-chat-two");
    QCOMPARE(other.value("error").toString(), "busy");
    QVERIFY(!other.contains("code"));
    server.approve();
    QVERIFY(server.connected());
    QCOMPARE(run({"status"}).value("scope").toString(), "library_tags");
    QCOMPARE(run({"context"}).value("filter").toObject(), filter);
    QCOMPARE(run({"tags"}, "test-chat-two").value("error").toString(), "busy");
    QCOMPARE(run({"paper"}).value("error").toString(), "outside_scope");
    const auto tags = run({"tags", "--args", "{\"category\":\"marks\"}"});
    QCOMPARE(tags.value("categories").toArray().size(), 1);
    QCOMPARE(tags.value("techniques").toInt(), 1);
    QCOMPARE(tags.value("papers").toInt(), 1);
    QVERIFY(tags.contains("notice"));
    const auto matrix = run({"matrix"});
    QCOMPARE(matrix.value("rowCategory").toString(), "datasetType");
    QCOMPARE(matrix.value("columnCategory").toString(), "marks");
    QCOMPARE(matrix.value("cells").toArray().size(), 1);
    const auto matches = run({"find"});
    QCOMPARE(matches.value("techniques").toInt(), 1);
    const auto match = matches.value("results").toArray().first().toObject();
    const QJsonObject target{{"paperId", match.value("paperId")}, {"techniqueId", match.value("techniqueId")}};
    const QStringList show{"show", "--args", QString::fromUtf8(ReviewEndpoint::encode(target))};
    QCOMPARE(run(show).value("error").toString(), "navigation_disabled");
    server.setNavigationAllowed(true);
    QCOMPARE(run(show, "test-chat-two").value("error").toString(), "busy");
    QCOMPARE(displayed, -1);
    QVERIFY(run(show).value("displayed").toBool());
    QCOMPARE(displayed, 0);
    const auto data = ReviewEndpoint::encode(matches);
    QVERIFY(!data.contains("PRIVATE-NOTE") && !data.contains(library.folder().toUtf8()));
    QVERIFY(!data.contains("test-chat-one"));
    filter.insert("exclude", filter.value("include"));
    QCOMPARE(run({"find"}).value("techniques").toInt(-1), 0);
    QCOMPARE(run({"find", "--all"}).value("techniques").toInt(), 1);
    QCOMPARE(run({"tags", "--args", "[]"}).value("error").toString(), "invalid_arguments");
    QCOMPARE(run({"find", "--args", "{\"limit\":51}"}).value("error").toString(), "invalid_arguments");
    server.stop();
    QCOMPARE(run({"status"}).value("state").toString(), "no_shared_window");
    QVERIFY(server.start(library.paperId(0)).isEmpty());
    QCOMPARE(run({"context"}).value("error").toString(), "not_connected");
    const auto terminal = run({"connect"}, {});
    const auto key = terminal.value("session").toString();
    QVERIFY(!key.isEmpty());
    server.approve();
    QCOMPARE(run({"status"}).value("error").toString(), "busy");
    const auto outside = [&run, &key](QStringList args) {
        return run(args + QStringList{"--session", key}, {});
    };
    QCOMPARE(outside({"tags"}).value("error").toString(), "outside_scope");
    QCOMPARE(outside({"paper"}).value("techniques").toArray().size(), 1);
    const auto card = outside({"technique", "--args", "{\"techniqueId\":\"t1\"}"});
    QCOMPARE(card.value("coverId").toString(), "f1");
    const auto image = outside({"evidence", "--args", "{\"figureId\":\"f1\",\"format\":\"image\"}"});
    QCOMPARE(image.value("_image").toObject().value("mimeType").toString(), "image/png");
    server.stop();
    QCOMPARE(outside({"paper"}).value("error").toString(), "not_connected");
}

void StarterChecks::reviewRevocation()
{
    if (qEnvironmentVariableIsEmpty("GALLERY_TEST_HELPER") || !ReviewEndpoint::discover().isEmpty())
        QSKIP("Run with the local socket integration tests and no active review.");
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    const auto id = library.paperId(0);
    {
        QPdfWriter pdf(library.folder() + "/papers/" + id + "/paper.pdf");
        QPainter painter(&pdf);
        painter.drawText(60, 100, "Private page");
    }
    ReviewServer server(library, [] {
        return QJsonObject{{"paperId", "different-paper"}, {"techniqueId", "private-card"}};
    });
    ReviewServer other(library, [] { return QJsonObject{}; });
    QLocalSocket client;
    const auto send = [&client](QString tool, QJsonObject args = {}) {
        client.write(ReviewEndpoint::encode({{"version", ReviewEndpoint::version}, {"tool", tool}, {"args", args},
                                            {"secret", ReviewEndpoint::discover().value("secret")}}));
    };
    const auto receive = [&client] {
        if (!QTest::qWaitFor([&client] { return client.canReadLine(); }))
            return QJsonObject{};
        return QJsonDocument::fromJson(client.readLine()).object();
    };
    const auto pair = [&] {
        QVERIFY(server.start(id).isEmpty());
        QVERIFY(!other.start(id).isEmpty());
        client.connectToServer(ReviewEndpoint::discover().value("address").toString());
        QVERIFY(client.waitForConnected());
        send("gallery_connect");
        QCOMPARE(receive().value("state").toString(), "pending");
        server.approve();
        QVERIFY(server.connected());
    };
    pair();
    send("get_context");
    const auto context = receive();
    QCOMPARE(context.value("error").toString(), "outside_scope");
    QVERIFY(!ReviewEndpoint::encode(context).contains("private-card"));
    send("gallery_status");
    const auto status = receive();
    QCOMPARE(status.value("state").toString(), "connected");

    // Queue the render behind a gate so even a tiny page stays pending until the next review.
    auto *pool = QThreadPool::globalInstance();
    const int previous = pool->maxThreadCount();
    pool->setMaxThreadCount(1);
    QSemaphore entered, release;
    const auto restore = qScopeGuard([&] {
        release.release();
        pool->waitForDone();
        pool->setMaxThreadCount(previous);
    });
    pool->start([&] {
        entered.release();
        release.tryAcquire(1, 15000);
    });
    QVERIFY(entered.tryAcquire(1, 3000));
    send("get_evidence", {{"scopeId", status.value("scopeId")}, {"paperId", id}, {"page", 1}});
    QTRY_VERIFY(server.findChild<QFutureWatcherBase *>());
    server.stop();
    QTRY_COMPARE(client.state(), QLocalSocket::UnconnectedState);
    QCOMPARE(client.bytesAvailable(), 0);
    pair();
    release.release();
    QTRY_VERIFY(!server.findChild<QFutureWatcherBase *>());
    send("gallery_status");
    const auto fresh = receive();
    QCOMPARE(fresh.value("state").toString(), "connected");
    QVERIFY(fresh.value("scopeId") != status.value("scopeId"));
    QCOMPARE(client.bytesAvailable(), 0);
}

QTEST_MAIN(StarterChecks)
