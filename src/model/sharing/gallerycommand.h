#pragma once

#include "reviewclient.h"

class GalleryCommand final
{
public:
    /*! Runs a single read-only request or prints usage without launching the window. */
    int run(const QStringList &arguments);

private:
    /*! Handles status and pairing, then applies the approved scope to a research query. */
    QJsonObject query(const QString &name, QJsonObject args, bool all);

    /*! Explains the next command for the running window's current sharing state. */
    QJsonObject connection(const QString &name);

    /*! Writes one JSON result and reports tool or output errors to the caller. */
    static int output(const QJsonObject &result);

    ReviewClient m_client;
    QByteArray m_identity;
    QString m_session;
};
