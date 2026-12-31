#include "sharingchecks.h"
#include "libraryfixture.h"
#include "model/library/gallerylibrary.h"
#include "model/library/paperstore.h"
#include "model/sharing/paperreview.h"
#include "model/sharing/reviewendpoint.h"
#include "model/sharing/reviewserver.h"
#include "model/sharing/reviewtools.h"
#include "view/gallery/galleryview.h"
#include "view/mainwindow.h"
#include "view/technique/techniquedetail.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFutureWatcher>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocalSocket>
#include <QMessageBox>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScopeGuard>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>
#include <QtTest/QTest>

/*!
    \class SharingChecks
    \brief Checks the approved paper and tag sharing interfaces.

    The integration checks exercise the local socket, CLI and MCP clients with disposable records.
*/

void SharingChecks::reviewPaper()
{
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(LibraryFixture::addPaper(library));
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

void SharingChecks::reviewConnection()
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
        QVERIFY(LibraryFixture::addPaper(library));
        QVERIFY(library.update(0, {{"notes", "PRIVATE-NOTE"}}));
        root = library.folder();
    }
    const auto dir = root + "/papers/fixture-matrix";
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
    window.findChild<GalleryView *>()->showAuthor("example author");
    const auto current = call("get_context");
    QVERIFY(!current.value("filter").toObject().value("include").toObject().contains("author"));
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
    const auto included = call("get_context").value("filter").toObject().value("include").toObject();
    QCOMPARE(included.value("author").toArray(), QJsonArray{"example author"});
    QCOMPARE(call("get_paper", {{"scopeId", sid}, {"paperId", "fixture-matrix"}}).value("error").toString(), "outside_scope");
    QCOMPARE(call("get_evidence", {{"scopeId", sid}, {"paperId", "fixture-matrix"}, {"page", 1}})
                 .value("error").toString(), "outside_scope");
    QJsonObject filter{{"scopeId", sid}, {"include", QJsonObject{{"datasetType", QJsonArray{"network"}}}}};
    const auto results = call("find_techniques", filter);
    QCOMPARE(results.value("techniques").toInt(), 1);
    QCOMPARE(results.value("papers").toInt(), 1);
    QVERIFY(!ReviewEndpoint::encode(results).contains("PRIVATE-NOTE"));
    QVERIFY(!ReviewEndpoint::encode(results).contains(root.toUtf8()));
    const auto overview = call("get_tag_overview", {{"scopeId", sid}, {"category", "datasetType"}});
    QCOMPARE(overview.value("categories").toArray().size(), 1);
    const auto authors = call("get_tag_overview", {{"scopeId", sid}, {"category", "author"}});
    const auto category = authors.value("categories").toArray().first().toObject();
    const auto author = category.value("terms").toArray().first().toObject();
    QCOMPARE(author.value("label").toString(), "Example Author");
    filter.insert("include", QJsonObject{{"author", QJsonArray{author.value("id")}}});
    const auto byAuthor = call("find_techniques", filter).value("results").toArray();
    QCOMPARE(byAuthor.size(), 1);
    QCOMPARE(byAuthor.first().toObject().value("authors").toArray(), QJsonArray{"Example Author"});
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
    QJsonObject suggestion{{"scopeId", sid}, {"paperId", "fixture-matrix"}, {"techniqueId", "t1"}};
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

void SharingChecks::galleryCommands()
{
    const auto helper = qEnvironmentVariable("GALLERY_TEST_HELPER");
    if (helper.isEmpty() || !ReviewEndpoint::discover().isEmpty())
        QSKIP("Run with the application executable and no other active gallery offer.");
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(LibraryFixture::addPaper(library));
    QVERIFY(library.update(0, {{"notes", "PRIVATE-NOTE"}}));
    QJsonObject filter{{"include", QJsonObject{{"datasetType", QJsonArray{"network"}}}},
                       {"rowCategory", "datasetType"}, {"columnCategory", "marks"}, {"hasSearch", true}};
    int displayed = -1;
    ReviewServer server(library, [&filter] {
        return QJsonObject{{"paperId", "fixture-matrix"}, {"techniqueId", "t1"}, {"filter", filter}};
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
    QCOMPARE(match.value("authors").toArray(), QJsonArray{"Example Author"});
    const auto byAuthor = run({"find", "--args", R"({"include":{"author":["example author"]}})"});
    QCOMPARE(byAuthor.value("papers").toInt(), 1);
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

void SharingChecks::reviewRevocation()
{
    if (qEnvironmentVariableIsEmpty("GALLERY_TEST_HELPER") || !ReviewEndpoint::discover().isEmpty())
        QSKIP("Run with the local socket integration tests and no active review.");
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(LibraryFixture::addPaper(library));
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
