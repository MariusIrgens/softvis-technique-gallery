#pragma once

#include "reviewendpoint.h"

#include <QLocalServer>
#include <QSet>
#include <QTimer>
#include <functional>

class GalleryLibrary;
class QLocalSocket;

class ReviewServer final : public QObject
{
    Q_OBJECT

public:
    /*! Binds the window's library and a live, path-free selection provider. */
    ReviewServer(const GalleryLibrary &library, std::function<QJsonObject()> selection);

    /*! Withdraws the advertisement and disconnects every helper. */
    ~ReviewServer() override;

    /*! Offers one indexed paper, returning an explanation on failure. */
    QString start(const QString &paperId);

    /*! Offers only tag exploration across the current library. */
    QString startTags();

    /*! Reports whether the open offer is for tag exploration. */
    bool libraryTags() const;

    /*! Revokes the current offer, challenge and access to in-flight results. */
    void stop();

    /*! Authorizes the pending helper after the user confirms its code. */
    void approve();

    /*! Returns the offered identifier for local UI checks. */
    QString paperId() const;

    /*! Returns the current confirmation code or empty when no challenge is pending. */
    QString code() const;

    /*! Reports whether a helper has been approved. */
    bool connected() const;

    /*! Distinguishes short-lived gallery commands from a persistent MCP connection. */
    bool commandSession() const;

    /*! Reports the separate navigation permission for the current offer. */
    bool navigationAllowed() const;

    /*! Allows the user to grant or revoke previews for this session only. */
    void setNavigationAllowed(bool enabled);

signals:
    /*! Refreshes sharing controls following an authorization change. */
    void changed();

    /*! Asks the owning window to show an approved target and confirm display synchronously. */
    void previewRequested(int row, int figure, const QString &reason, bool &displayed);

private:
    /*! Opens a fresh, exclusive local scope after validating the user's choice. */
    QString offer(const QString &id, const QJsonObject &paper);

    /*! Restricts a library session to public tag data and bounded matches. */
    QJsonObject explore(const QString &name, const QJsonObject &args) const;

    /*! Assigns a revision when the visible, authorized context changes. */
    QJsonObject context();

    /*! Resolves an eligible card and optional figure without granting additional reads. */
    QJsonObject showInGallery(const QJsonObject &args);

    /*! Tracks a bounded number of local helper connections. */
    void acceptClients();

    /*! Checks framing, protocol and credentials before dispatching one call. */
    void receive(QLocalSocket *socket);

    /*! Handles status, challenge creation and authorized reads. */
    void dispatch(QLocalSocket *socket, const QString &client, const QString &name, const QJsonObject &args);

    /*! Checks the active folder and committed revision against the indexed copy. */
    bool current() const;

    /*! Dispatches one worker with only the approved immutable snapshot. */
    void render(QLocalSocket *socket, const QJsonObject &args);

    /*! Adds the identifiers required to guard a subsequent read. */
    QJsonObject identify(QJsonObject result) const;

    /*! Sends a single size-limited response. */
    static void send(QLocalSocket *socket, const QJsonObject &result);

    const GalleryLibrary &m_library;
    std::function<QJsonObject()> m_selection;
    bool m_navigationAllowed = false;
    ReviewEndpoint m_endpoint;
    QLocalServer m_server;
    QSet<QLocalSocket *> m_clients;
    QLocalSocket *m_peer = nullptr;
    QString m_commandClient;
    QTimer m_challenge;
    QString m_code;
    QString m_root;
    QString m_paperId;
    QString m_scope;
    QString m_revision;
    QJsonObject m_record;
    QJsonObject m_context;
    int m_selectionRevision = 0;
    bool m_rendering = false;
};
