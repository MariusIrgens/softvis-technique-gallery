#include "reviewclient.h"
#include "reviewendpoint.h"
#include "reviewtools.h"

#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QJsonDocument>

/*!
    \class ReviewClient
    \brief Sends bounded research queries to the gallery window over its private socket.

    MCP keeps one socket open. Short-lived commands identify their caller
    separately for each sharing period without exposing a chat ID to the window.
*/

QJsonObject ReviewClient::call(const QString &name, const QJsonObject &arguments, const QByteArray &commandId)
{
    if (!ReviewTools::accepts(name, arguments))
        return ReviewTools::error("invalid_arguments", "Check the tool name and arguments.");
    const auto endpoint = ReviewEndpoint::discover();
    const auto address = endpoint.value("address").toString();
    if (!m_address.isEmpty() && address != m_address && !commandId.isEmpty())
        return ReviewTools::error("disconnected", "Sharing changed. Check gallery status again.");
    if (address != m_address || endpoint.isEmpty()) {
        m_socket.abort();
        m_address = address;
    }
    if (!endpoint.isEmpty() && endpoint.value("version") != ReviewEndpoint::version)
        return ReviewTools::error("incompatible", "Update the helper and gallery to matching versions.");
    if (!endpoint.isEmpty() && !commandId.isEmpty() && !endpoint.value("commands").toBool())
        return ReviewTools::error("incompatible", "Reopen the updated Technique Gallery to use local commands.");
    if (!address.isEmpty() && m_socket.state() == QLocalSocket::UnconnectedState) {
        m_socket.setReadBufferSize(ReviewEndpoint::responseLimit + 1);
        m_socket.connectToServer(address);
        m_socket.waitForConnected(1000);
    }
    if (m_socket.state() != QLocalSocket::ConnectedState) {
        if (!commandId.isEmpty() && !address.isEmpty())
            return ReviewTools::error("unavailable", "Cannot reach the local gallery. Check local socket access.");
        auto data = ReviewTools::offline();
        if (name != "gallery_status" && name != "gallery_connect")
            data.insert("error", "no_shared_window");
        return data;
    }
    QJsonObject request{{"version", ReviewEndpoint::version}, {"secret", endpoint.value("secret")},
                        {"tool", name}, {"args", arguments}};
    if (!commandId.isEmpty()) {
        const auto material = endpoint.value("secret").toString().toUtf8() + commandId;
        const auto digest = QCryptographicHash::hash(material, QCryptographicHash::Sha256);
        request.insert("commandClient", QString::fromLatin1(digest.toHex()));
    }
    const auto bytes = ReviewEndpoint::encode(request);
    QDeadlineTimer timer(ReviewEndpoint::timeoutMs);
    if (bytes.size() > ReviewEndpoint::requestLimit)
        return ReviewTools::error("too_large", "Request a smaller query.");
    if (m_socket.write(bytes) == bytes.size()) {
        m_socket.flush();
        while (!m_socket.canReadLine() && m_socket.bytesAvailable() <= ReviewEndpoint::responseLimit
               && !timer.hasExpired() && m_socket.waitForReadyRead(timer.remainingTime())) {
        }
        if (m_socket.canReadLine()) {
            const auto data = QJsonDocument::fromJson(m_socket.readLine()).object();
            if (!data.isEmpty())
                return data;
        }
    }
    m_socket.abort();
    return ReviewTools::error("disconnected", "Review ended or timed out. Check gallery_status and pair again.");
}
