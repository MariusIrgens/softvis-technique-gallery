#pragma once

#include <QJsonObject>
#include <QLocalSocket>

class McpServer final
{
public:
    /*! Serves newline-delimited requests until the client closes standard input. */
    int run();

private:
    /*! Negotiates MCP, lists capabilities and validates tool requests. */
    QJsonObject dispatch(const QByteArray &line);

    /*! Uses one persistent socket so approval stays with the requesting process. */
    QJsonObject forward(const QString &name, const QJsonObject &arguments);

    /*! Packages safe structured data, a text fallback and optional inline image. */
    static QJsonObject content(QJsonObject data);

    QLocalSocket m_socket;
    QString m_address;
    bool m_initialized = false;
};
