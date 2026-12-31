#include "reviewendpoint.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonDocument>
#include <QLocalServer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

/*!
    \class ReviewEndpoint
    \brief Publishes one local review endpoint per user profile.

    Access is restricted by the containing directory even on systems where
    the socket itself ignores permission bits. No paper information goes here.
*/

QString ReviewEndpoint::directory(bool create)
{
    const auto home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const auto owner = QFileInfo(home).ownerId();
    const auto key = QCryptographicHash::hash(home.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
    const auto base = QDir("/tmp").canonicalPath();
    if (home.isEmpty() || base.isEmpty() || owner == uint(-1))
        return {};
    const auto path = base + "/technique-gallery-" + key;
    const auto permissions = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;
    if (create && !QFileInfo::exists(path) && !QDir().mkdir(path, permissions))
        return {};
    const QFileInfo info(path);
    const auto others = QFile::ReadOther | QFile::WriteOther | QFile::ExeOther
            | QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup;
    if (!info.isDir() || info.isSymLink() || info.ownerId() != owner || (info.permissions() & others))
        return {};
    return path;
}

QString ReviewEndpoint::publish(QLocalServer &server)
{
    const auto base = directory(true);
    if (base.isEmpty())
        return "Cannot create a private folder for the local connection.";
    auto lock = std::make_unique<QLockFile>(base + "/owner.lock");
    lock->setStaleLockTime(0);
    if (!lock->tryLock())
        return "Another gallery window is sharing. Stop sharing there first.";
    const auto path = base + "/" + QUuid::createUuid().toString(QUuid::Id128);
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(path))
        return "Cannot listen for local requests. Check local socket access.";
    const auto secret = QUuid::createUuid().toString(QUuid::Id128);
    const auto data = encode({{"address", path}, {"secret", secret}, {"version", version}, {"commands", true}});
    QSaveFile file(base + "/active.json");
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
            || file.write(data) != data.size() || !file.commit()) {
        server.close();
        return "Cannot publish the local review connection.";
    }
    m_advertisement = file.fileName();
    m_lock = std::move(lock);
    m_secret = secret;
    return {};
}

void ReviewEndpoint::withdraw()
{
    if (m_lock)
        QFile::remove(m_advertisement);
    m_secret.clear();
    m_lock.reset();
}

QString ReviewEndpoint::secret() const
{
    return m_secret;
}

QJsonObject ReviewEndpoint::discover()
{
    const auto base = directory(false);
    if (base.isEmpty())
        return {};
    QFile file(base + "/active.json");
    if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly) || file.size() > 1024)
        return {};
    const auto data = QJsonDocument::fromJson(file.readAll()).object();
    const auto address = data.value("address").toString();
    if (QFileInfo(address).absolutePath() != base || !address.startsWith(base + "/")
            || QFileInfo(address).fileName().size() != 32 || data.value("secret").toString().size() != 32)
        return {};
    return data;
}

QByteArray ReviewEndpoint::encode(const QJsonObject &data)
{
    return QJsonDocument(data).toJson(QJsonDocument::Compact) + '\n';
}
