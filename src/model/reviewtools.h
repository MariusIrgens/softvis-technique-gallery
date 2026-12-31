#pragma once

#include <QJsonArray>
#include <QJsonObject>

class ReviewTools final
{
public:
    /*! Lists the six research tools with their closed input schemas. */
    static QJsonArray definitions();

    /*! Describes protocol compatibility without identifying the paper or library. */
    static QJsonObject status(const QString &state, const QString &message);

    /*! Rejects unknown operations, extra keys and ambiguous evidence requests. */
    static bool accepts(const QString &tool, const QJsonObject &arguments);

    /*! Returns a safe diagnostic that cannot reveal a library path. */
    static QJsonObject error(const QString &code, const QString &message);

    /*! Explains how to enable sharing when no gallery is listening. */
    static QJsonObject offline();
};
