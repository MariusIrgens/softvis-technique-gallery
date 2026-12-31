#pragma once

#include <QJsonObject>
#include <QLockFile>
#include <memory>

class QLocalServer;

class ReviewEndpoint final
{
public:
    static constexpr int version = 2;
    static constexpr int requestLimit = 16384;
    static constexpr int responseLimit = 4 * 1024 * 1024;
    static constexpr int timeoutMs = 15000;

    /*! Reserves a private socket and publishes the current sharing credentials. */
    QString publish(QLocalServer &server);

    /*! Removes only the advertisement owned by this window. */
    void withdraw();

    /*! Returns the random secret for the active sharing period. */
    QString secret() const;

    /*! Finds the currently shared endpoint without opening a library. */
    static QJsonObject discover();

    /*! Encodes a bounded, single-line local message. */
    static QByteArray encode(const QJsonObject &data);

private:
    /*! Checks ownership and permissions of the account's short socket directory. */
    static QString directory(bool create);

    QString m_secret;
    QString m_advertisement;
    std::unique_ptr<QLockFile> m_lock;
};
