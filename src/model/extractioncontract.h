#pragma once

#include <QJsonObject>
#include <QRectF>

class Vocabulary;

class ExtractionContract final
{
public:
    /*! Builds an isolated request using active terms and pages in attachment order. */
    static QByteArray prompt(const Vocabulary &terms, int revision, const QJsonArray &pages);

    /*! Returns the first problem with a proposed result or an empty string on success. */
    static QString validate(const QJsonObject &reply, int pages, int revision, const Vocabulary &terms);

    /*! Converts a normalized top-left region to a checked rectangle. */
    static QRectF region(const QJsonValue &value);

private:
    /*! Checks the closed objects, arrays and primitive types in the bundled schema. */
    static bool matches(const QJsonValue &value, const QJsonObject &shape);
};
