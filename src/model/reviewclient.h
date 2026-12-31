#pragma once

#include <QJsonObject>
#include <QLocalSocket>

class ReviewClient final
{
public:
    /*! Forwards one tool call using a persistent MCP socket or a command session. */
    QJsonObject call(const QString &name, const QJsonObject &arguments, const QByteArray &commandId = {});

private:
    QLocalSocket m_socket;
    QString m_address;
};
