#include "reviewserver.h"
#include "model/library/gallerylibrary.h"
#include "model/library/paperstore.h"
#include "model/library/tagexplorer.h"
#include "paperreview.h"
#include "reviewtools.h"

#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QPointer>
#include <QRandomGenerator>
#include <QUuid>
#include <QtConcurrentRun>

/*!
    \class ReviewServer
    \brief Authorizes one client to review a paper or explore library tags.

    Approval follows one MCP socket or a series of commands from one chat.
    The window can revoke either while a worker is rendering a page.
*/

ReviewServer::ReviewServer(const GalleryLibrary &library, std::function<QJsonObject()> selection)
    : m_library(library), m_selection(std::move(selection))
{
    connect(&m_server, &QLocalServer::newConnection, this, &ReviewServer::acceptClients);
    m_challenge.setSingleShot(true);
    m_challenge.setTimerType(Qt::PreciseTimer);
    connect(&m_challenge, &QTimer::timeout, this, &ReviewServer::stop);
}

ReviewServer::~ReviewServer()
{
    stop();
}

QString ReviewServer::start(const QString &paperId)
{
    const auto record = m_library.publishedPaper(paperId);
    if (paperId.isEmpty() || record.isEmpty())
        return tr("Choose a published paper in the current library.");
    return offer(paperId, record);
}

QString ReviewServer::startTags()
{
    if (m_library.folder().isEmpty())
        return tr("Open a library before sharing its tags.");
    return offer({}, {});
}

bool ReviewServer::libraryTags() const
{
    return !m_scope.isEmpty() && m_paperId.isEmpty();
}

QString ReviewServer::offer(const QString &id, const QJsonObject &paper)
{
    if (!m_scope.isEmpty())
        return tr("Stop sharing before starting a new session.");
    const auto error = m_endpoint.publish(m_server);
    if (!error.isEmpty())
        return error;
    m_root = m_library.folder();
    m_paperId = id;
    m_scope = QUuid::createUuid().toString(QUuid::Id128);
    m_record = paper;
    m_revision = QUuid::createUuid().toString(QUuid::Id128);
    emit changed();
    return {};
}

void ReviewServer::stop()
{
    if (m_scope.isEmpty())
        return;
    m_challenge.stop();
    m_server.close();
    m_endpoint.withdraw();
    m_peer = nullptr;
    m_commandClient.clear();
    m_navigationAllowed = false;
    m_code.clear();
    m_root.clear();
    m_paperId.clear();
    m_scope.clear();
    m_revision.clear();
    m_context = {};
    m_record = {};
    m_selectionRevision = 0;
    const auto clients = std::exchange(m_clients, {});
    for (auto *socket : clients) {
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
    emit changed();
}

void ReviewServer::approve()
{
    if (m_code.isEmpty() || m_challenge.remainingTime() <= 0)
        return;
    m_challenge.stop();
    m_code.clear();
    if (commandSession())
        m_challenge.start(30 * 60 * 1000);
    emit changed();
}

QString ReviewServer::paperId() const
{
    return m_paperId;
}

QString ReviewServer::code() const
{
    return m_code;
}

bool ReviewServer::connected() const
{
    return (m_peer || commandSession()) && m_code.isEmpty();
}

bool ReviewServer::commandSession() const
{
    return !m_commandClient.isEmpty();
}

bool ReviewServer::navigationAllowed() const
{
    return m_navigationAllowed;
}

void ReviewServer::setNavigationAllowed(bool enabled)
{
    if ((!connected() && m_code.isEmpty()) || m_navigationAllowed == enabled)
        return;
    m_navigationAllowed = enabled;
    emit changed();
}

void ReviewServer::acceptClients()
{
    while (auto *socket = m_server.nextPendingConnection()) {
        if (m_clients.size() >= 12) {
            socket->abort();
            socket->deleteLater();
            continue;
        }
        m_clients.insert(socket);
        socket->setReadBufferSize(ReviewEndpoint::requestLimit + 1);
        connect(socket, &QLocalSocket::disconnected, this, [this, socket] {
            m_clients.remove(socket);
            socket->deleteLater();
            if (m_peer == socket)
                stop();
        });
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] { receive(socket); });
        receive(socket);
    }
}

void ReviewServer::receive(QLocalSocket *socket)
{
    if (socket->bytesAvailable() > ReviewEndpoint::requestLimit) {
        socket->abort();
        return;
    }
    if (!socket->canReadLine())
        return;
    const auto request = QJsonDocument::fromJson(socket->readLine()).object();
    const auto name = request.value("tool").toString();
    const auto args = request.value("args").toObject();
    const auto client = request.value("commandClient").toString();
    if (socket->bytesAvailable() || socket->bytesToWrite() || request.value("version") != ReviewEndpoint::version
            || (request.contains("commandClient") && client.size() != 64)
            || request.value("secret") != m_endpoint.secret() || !request.value("args").isObject()
            || !ReviewTools::accepts(name, args)) {
        socket->abort();
        return;
    }
    dispatch(socket, client, name, args);
}

bool ReviewServer::current() const
{
    if (m_root != m_library.folder() || m_record.isEmpty() || m_record != m_library.publishedPaper(m_paperId))
        return false;
    const auto path = m_root + "/papers/" + m_paperId + "/paper.json";
    return QFileInfo(path).canonicalFilePath() == path && PaperStore::read(path) == m_record;
}

void ReviewServer::dispatch(QLocalSocket *socket, const QString &client, const QString &name, const QJsonObject &args)
{
    const bool connection = name == "gallery_status" || name == "gallery_connect";
    if ((m_peer && socket != m_peer) || (commandSession() && client != m_commandClient))
        return send(socket, ReviewTools::error("busy", "Another helper owns the review. Stop sharing before switching."));
    if (name == "gallery_connect" && !m_peer && !commandSession()) {
        if (client.isEmpty())
            m_peer = socket;
        else
            m_commandClient = client;
        m_code = QString::number(QRandomGenerator::system()->bounded(100000, 1000000));
        m_challenge.start(120000);
        emit changed();
    }
    if (!connected()) {
        if (!connection)
            return send(socket, ReviewTools::error("not_connected", "Call gallery_connect and wait for approval."));
        auto response = m_code.isEmpty() ? ReviewTools::status("ready", "Call gallery_connect to request approval.")
                                         : ReviewTools::status("pending", "Show this code and wait for approval in the gallery.");
        if (!m_code.isEmpty()) {
            response.insert("code", m_code);
            response.insert("expiresInSeconds", (m_challenge.remainingTime() + 999) / 1000);
        }
        return send(socket, response);
    }
    if (commandSession())
        m_challenge.start();
    if (m_library.folder() != m_root) {
        stop();
        return;
    }
    if (!connection && name != "get_context" && args.value("scopeId") != m_scope)
        return send(socket, ReviewTools::error("outside_scope", "Use the current scope from gallery_status."));
    if (libraryTags()) {
        QJsonObject response;
        if (connection) {
            response = ReviewTools::status("connected", "Use get_tag_overview to discover category and term IDs.");
            QJsonArray capabilities{"context", "get_tag_overview", "find_techniques", "get_tag_matrix"};
            if (navigationAllowed())
                capabilities.append("show_in_gallery");
            response.insert("capabilities", capabilities);
            response.insert("navigationAllowed", navigationAllowed());
        } else if (name == "show_in_gallery") {
            response = showInGallery(args);
        } else if (name == "get_context") {
            response = context();
        } else {
            response = explore(name, args);
        }
        response.insert("scope", "library_tags");
        response.insert("scopeId", m_scope);
        return send(socket, response);
    }
    if (!connection && name != "get_context" && args.value("paperId") != m_paperId)
        return send(socket, ReviewTools::error("outside_scope", "Only the selected paper is shared. "
                                              "For library tags choose Codex > Explore library tags."));

    const auto record = m_library.publishedPaper(m_paperId);
    if (record != m_record) {
        m_record = record;
        m_revision = QUuid::createUuid().toString(QUuid::Id128);
    }
    if (!current() || (args.contains("recordRevision") && args.value("recordRevision") != m_revision))
        return send(socket, ReviewTools::error("stale_record", "Refresh gallery_status or reopen the changed library."));
    if (connection) {
        auto status = ReviewTools::status("connected", "Use get_context or get_paper to begin.");
        QJsonArray capabilities{"context", "paper", "technique", "evidence"};
        if (navigationAllowed())
            capabilities.append("show_in_gallery");
        status.insert("capabilities", capabilities);
        status.insert("navigationAllowed", navigationAllowed());
        return send(socket, identify(status));
    }
    if (name == "get_context")
        return send(socket, identify(context()));
    if (name == "show_in_gallery")
        return send(socket, identify(showInGallery(args)));
    const PaperReview review(m_root, m_record);
    if (name == "get_paper")
        return send(socket, identify(review.summary(m_revision)));
    if (name == "get_technique")
        return send(socket, identify(review.technique(args.value("techniqueId").toString(), m_library.vocabulary())));
    if (name == "get_evidence")
        return render(socket, args);
    send(socket, ReviewTools::error("outside_scope", "Only paper review is approved."));
}

QJsonObject ReviewServer::showInGallery(const QJsonObject &args)
{
    if (!navigationAllowed())
        return ReviewTools::error("navigation_disabled", "Enable Allow navigation in the sharing bar to preview a technique.");
    if (libraryTags() && (args.contains("figureId") || args.contains("recordRevision")))
        return ReviewTools::error("outside_scope", "Specific figures require one-paper sharing.");
    const auto paper = args.value("paperId").toString();
    const auto technique = args.value("techniqueId").toString();
    for (int row = 0; row < m_library.count(); ++row) {
        if (m_library.paperId(row) != paper || m_library.technique(row).value("id") != technique)
            continue;
        int index = m_library.coverIndex(row);
        if (args.contains("figureId")) {
            const auto ids = m_library.technique(row).value("figureIds").toArray();
            index = ids.toVariantList().indexOf(args.value("figureId").toString());
            if (index < 0)
                return ReviewTools::error("unknown_figure", "Choose a figure on this technique.");
        }
        bool displayed = false;
        emit previewRequested(row, index, args.value("reason").toString().simplified(), displayed);
        if (!displayed)
            return ReviewTools::error("busy", "Finish the open dialog before showing a recommendation.");
        QJsonObject result{{"displayed", true}, {"paperId", paper}, {"techniqueId", technique}};
        if (!libraryTags())
            result.insert("figureId", m_library.figures(row).at(index).value("id"));
        return result;
    }
    return ReviewTools::error("unknown_technique", "Choose a published technique from this paper.");
}

QJsonObject ReviewServer::context()
{
    auto selection = m_selection();
    if (!libraryTags()) {
        const auto selected = selection.take("paperId").toString();
        if (selection.take("outsideScope").toBool() || (!selected.isEmpty() && selected != m_paperId))
            selection = ReviewTools::error("outside_scope", "The current selection is outside the approved paper.");
    }
    if (selection != m_context || !m_selectionRevision) {
        m_context = selection;
        ++m_selectionRevision;
    }
    selection.insert("selectionRevision", m_selectionRevision);
    return selection;
}

QJsonObject ReviewServer::explore(const QString &name, const QJsonObject &args) const
{
    if (name != "get_tag_overview" && name != "find_techniques" && name != "get_tag_matrix")
        return ReviewTools::error("outside_scope", "Only library tags are shared. Offer a single paper to read evidence.");
    const TagExplorer explorer(m_library, args);
    if (!explorer.error().isEmpty())
        return ReviewTools::error("invalid_filter", explorer.error());
    if (name == "get_tag_overview")
        return explorer.overview(args.value("category").toString());
    if (name == "get_tag_matrix")
        return explorer.matrix(args.value("rowCategory").toString(), args.value("columnCategory").toString());
    return explorer.find(args.value("offset").toInt(), args.value("limit").toInt(20));
}

void ReviewServer::render(QLocalSocket *socket, const QJsonObject &args)
{
    if (m_rendering)
        return send(socket, ReviewTools::error("busy", "Wait for the current evidence request to finish."));
    m_rendering = true;
    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    const auto scope = m_scope;
    const auto revision = m_revision;
    const QPointer<QLocalSocket> requester(socket);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, scope, revision, requester] {
        m_rendering = false;
        watcher->deleteLater();
        if (!connected() || m_scope != scope || !requester || !m_clients.contains(requester))
            return;
        if (m_revision != revision || !current())
            return send(requester, ReviewTools::error("stale_record", "The paper changed. Refresh gallery_status."));
        send(requester, identify(watcher->result()));
    });
    QTimer::singleShot(ReviewEndpoint::timeoutMs - 1000, watcher, [this, scope] {
        if (scope == m_scope && m_rendering)
            stop();
    });
    watcher->setFuture(QtConcurrent::run([review = PaperReview(m_root, m_record), args] {
        return review.evidence(args);
    }));
}

QJsonObject ReviewServer::identify(QJsonObject result) const
{
    result.insert("scope", "paper");
    result.insert("scopeId", m_scope);
    result.insert("paperId", m_paperId);
    result.insert("recordRevision", m_revision);
    return result;
}

void ReviewServer::send(QLocalSocket *socket, const QJsonObject &result)
{
    const auto bytes = ReviewEndpoint::encode(result);
    if (bytes.size() > ReviewEndpoint::responseLimit)
        socket->write(ReviewEndpoint::encode(ReviewTools::error("too_large", "Request a smaller result.")));
    else
        socket->write(bytes);
}
