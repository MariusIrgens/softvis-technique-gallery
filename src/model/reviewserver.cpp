#include "reviewserver.h"
#include "gallerylibrary.h"
#include "paperreview.h"
#include "paperstore.h"
#include "reviewtools.h"

#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QRandomGenerator>
#include <QUuid>
#include <QtConcurrentRun>

/*!
    \class ReviewServer
    \brief Authorizes one local client to read one published paper.

    A challenge is bound to its requesting socket. The window owns the
    scope and can revoke it even while a worker is rendering a page.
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
    if (!m_paperId.isEmpty())
        return tr("Stop sharing the current paper first.");
    const auto record = m_library.publishedPaper(paperId);
    if (paperId.isEmpty() || record.isEmpty())
        return tr("Choose a published paper in the current library.");
    const auto error = m_endpoint.publish(m_server);
    if (!error.isEmpty())
        return error;
    m_root = m_library.folder();
    m_paperId = paperId;
    m_scope = QUuid::createUuid().toString(QUuid::Id128);
    m_record = record;
    m_revision = QUuid::createUuid().toString(QUuid::Id128);
    emit changed();
    return {};
}

void ReviewServer::stop()
{
    if (m_paperId.isEmpty())
        return;
    m_challenge.stop();
    m_server.close();
    m_endpoint.withdraw();
    m_peer = nullptr;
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
    if (!m_peer || m_code.isEmpty() || m_challenge.remainingTime() <= 0)
        return;
    m_challenge.stop();
    m_code.clear();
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
    return m_peer && m_code.isEmpty();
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
    if (socket->bytesAvailable() || socket->bytesToWrite() || request.value("version") != ReviewEndpoint::version
            || request.value("secret") != m_endpoint.secret() || !request.value("args").isObject()
            || !ReviewTools::accepts(name, args)) {
        socket->abort();
        return;
    }
    dispatch(socket, name, args);
}

bool ReviewServer::current() const
{
    if (m_root != m_library.folder() || m_record.isEmpty() || m_record != m_library.publishedPaper(m_paperId))
        return false;
    const auto path = m_root + "/papers/" + m_paperId + "/paper.json";
    return QFileInfo(path).canonicalFilePath() == path && PaperStore::read(path) == m_record;
}

void ReviewServer::dispatch(QLocalSocket *socket, const QString &name, const QJsonObject &args)
{
    const bool connection = name == "gallery_status" || name == "gallery_connect";
    if (m_peer && socket != m_peer)
        return send(socket, ReviewTools::error("busy", "Another helper owns the review. Stop sharing before switching."));
    if (name == "gallery_connect" && !m_peer) {
        m_peer = socket;
        m_code = QString::number(QRandomGenerator::system()->bounded(100000, 1000000));
        m_challenge.start(120000);
        emit changed();
    }
    if (!connected()) {
        if (!connection)
            return send(socket, ReviewTools::error("not_connected", "Call gallery_connect and wait for approval."));
        auto response = m_peer ? ReviewTools::status("pending", "Show this code and wait for approval in the gallery.")
                               : ReviewTools::status("ready", "Call gallery_connect to request approval.");
        if (m_peer) {
            response.insert("code", m_code);
            response.insert("expiresInSeconds", (m_challenge.remainingTime() + 999) / 1000);
        }
        return send(socket, response);
    }
    if (!connection && name != "get_context" && (args.value("scopeId") != m_scope || args.value("paperId") != m_paperId))
        return send(socket, ReviewTools::error("outside_scope", "Use only the paper and scope from gallery_status."));

    const auto record = m_library.publishedPaper(m_paperId);
    if (record != m_record) {
        m_record = record;
        m_revision = QUuid::createUuid().toString(QUuid::Id128);
    }
    if (!current() || (args.contains("recordRevision") && args.value("recordRevision") != m_revision))
        return send(socket, ReviewTools::error("stale_record", "Refresh gallery_status or reopen the changed library."));
    if (connection)
        return send(socket, identify(ReviewTools::status("connected", "Use get_context or get_paper to begin.")));
    if (name == "get_context") {
        auto selection = m_selection();
        const auto selected = selection.take("paperId").toString();
        if (selection.take("outsideScope").toBool() || (!selected.isEmpty() && selected != m_paperId))
            selection = ReviewTools::error("outside_scope", "The current selection is outside the approved paper.");
        if (selection != m_context || !m_selectionRevision) {
            m_context = selection;
            ++m_selectionRevision;
        }
        selection.insert("selectionRevision", m_selectionRevision);
        return send(socket, identify(selection));
    }
    const PaperReview review(m_root, m_record);
    if (name == "get_paper")
        return send(socket, identify(review.summary(m_revision)));
    if (name == "get_technique")
        return send(socket, identify(review.technique(args.value("techniqueId").toString(), m_library.vocabulary())));
    render(args);
}

void ReviewServer::render(const QJsonObject &args)
{
    if (m_rendering)
        return send(m_peer, ReviewTools::error("busy", "Wait for the current evidence request to finish."));
    m_rendering = true;
    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    const auto scope = m_scope;
    const auto revision = m_revision;
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, scope, revision] {
        m_rendering = false;
        watcher->deleteLater();
        if (!connected() || m_scope != scope)
            return;
        if (m_revision != revision || !current())
            return send(m_peer, ReviewTools::error("stale_record", "The paper changed. Refresh gallery_status."));
        send(m_peer, identify(watcher->result()));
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
