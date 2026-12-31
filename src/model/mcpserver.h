#pragma once

#include "reviewclient.h"

class McpServer final
{
public:
    /*! Serves newline-delimited requests until the client closes standard input. */
    int run();

private:
    /*! Negotiates MCP, lists capabilities and validates tool requests. */
    QJsonObject dispatch(const QByteArray &line);

    /*! Packages safe structured data, a text fallback and optional inline image. */
    static QJsonObject content(QJsonObject data);

    ReviewClient m_client;
    bool m_initialized = false;
};
