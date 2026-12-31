#include "extractioncontract.h"
#include "vocabulary.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

/*!
    \class ExtractionContract
    \brief Checks a whole paper analysis before it can create gallery entries.

    The service supplies local identifiers and normalized rectangles, never file paths.
*/

QByteArray ExtractionContract::prompt(const Vocabulary &terms, int revision, const QJsonArray &pages)
{
    QJsonObject vocabulary;
    for (const auto &key : Vocabulary::keys()) {
        auto values = terms.terms(key);
        for (const auto &id : values.keys()) {
            if (terms.legacy(key, id))
                values.remove(id);
        }
        vocabulary.insert(key, values);
    }
    QFile rules(":/gallery/extraction-prompt.txt");
    if (!rules.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject input{{"vocabularyRevision", revision}, {"activeTerms", vocabulary}, {"pages", pages}};
    return rules.readAll() + QJsonDocument(input).toJson(QJsonDocument::Compact);
}

bool ExtractionContract::matches(const QJsonValue &value, const QJsonObject &shape)
{
    const auto type = shape.value("type");
    if (type.isArray()) {
        for (const auto &option : type.toArray()) {
            if (matches(value, {{"type", option}}))
                return true;
        }
        return false;
    }
    if (type == "object") {
        const auto props = shape.value("properties").toObject();
        const auto data = value.toObject();
        if (!value.isObject() || data.size() != props.size())
            return false;
        for (auto it = props.begin(); it != props.end(); ++it) {
            if (!matches(data.value(it.key()), it.value().toObject()))
                return false;
        }
        return true;
    }
    if (type == "array") {
        if (!value.isArray())
            return false;
        for (const auto &item : value.toArray()) {
            if (!matches(item, shape.value("items").toObject()))
                return false;
        }
        return true;
    }
    return (type == "string" && value.isString()) || (type == "null" && value.isNull())
            || (type == "integer" && value.isDouble() && value.toInt() == value.toDouble())
            || (type == "number" && value.isDouble());
}

QRectF ExtractionContract::region(const QJsonValue &value)
{
    const auto a = value.toArray();
    if (a.size() != 4)
        return {};
    const QRectF rect(a[0].toDouble(-1), a[1].toDouble(-1), a[2].toDouble(-1), a[3].toDouble(-1));
    if (!rect.isValid() || rect.left() < 0 || rect.top() < 0 || rect.right() > 1 || rect.bottom() > 1)
        return {};
    return rect;
}

QString ExtractionContract::validate(const QJsonObject &reply, int pages, int revision, const Vocabulary &terms)
{
    QFile schema(":/gallery/extraction-schema.json");
    if (!schema.open(QIODevice::ReadOnly) || !matches(reply, QJsonDocument::fromJson(schema.readAll()).object())
            || reply.value("schemaVersion") != 1 || reply.value("vocabularyRevision") != revision)
        return "Unexpected response structure or vocabulary revision. Retry extraction.";
    QJsonArray expected;
    for (int i = 1; i <= pages; ++i)
        expected.append(i);
    if (pages < 1 || reply.value("pagesExamined").toArray() != expected)
        return "The analysis did not cover every page. Retry the full paper.";
    const auto onPage = [pages](const QJsonObject &data) {
        const int page = data.value("page").toInt();
        return page > 0 && page <= pages;
    };
    const auto blank = [](const QJsonObject &data, const QString &key) {
        return data.value(key).toString().trimmed().isEmpty();
    };
    QSet<QString> figures;
    for (const auto &item : reply.value("figures").toArray()) {
        const auto figure = item.toObject();
        const auto id = figure.value("id").toString();
        if (blank(figure, "id") || blank(figure, "label") || figures.contains(id)
                || !onPage(figure) || region(figure.value("region")).isEmpty())
            return "Check the proposed figure IDs, page numbers and crop coordinates.";
        figures.insert(id);
    }
    const auto entries = reply.value("techniques").toArray();
    if (entries.isEmpty() ? blank(reply, "noTechniqueReason") : !reply.value("noTechniqueReason").isNull())
        return "A reason is required only when no technique qualifies.";
    QSet<QString> ids, individuals, referenced, components;
    for (const auto &item : entries) {
        const auto entry = item.toObject();
        const auto id = entry.value("id").toString();
        const auto kind = entry.value("kind").toString();
        for (const auto &key : {"name", "id", "what", "why", "how"}) {
            if (blank(entry, key))
                return "Missing technique name, identifier or summary.";
        }
        if (ids.contains(id) || (kind != "individual" && kind != "coordinated"))
            return "Invalid technique type or duplicate identifier.";
        ids.insert(id);
        if (kind == "individual")
            individuals.insert(id);
        QSet<QString> seen;
        for (const auto &link : entry.value("componentIds").toArray()) {
            if (kind != "coordinated" || seen.contains(link.toString()))
                return "Invalid coordination links.";
            components.insert(link.toString());
            seen.insert(link.toString());
        }
        if (!terms.accepts(entry.value("tags").toObject(), {}))
            return "An assigned term is invalid. Retry with the current vocabulary.";
        const auto images = entry.value("figureIds").toArray();
        if (!images.contains(entry.value("coverId")))
            return "Missing or unrelated gallery cover.";
        seen.clear();
        for (const auto &link : images) {
            if (!figures.contains(link.toString()) || seen.contains(link.toString()))
                return "Invalid or duplicate figure reference.";
            seen.insert(link.toString());
            referenced.insert(link.toString());
        }
        const auto evidence = entry.value("evidence").toArray();
        if (evidence.isEmpty())
            return "Missing evidence for a technique.";
        for (const auto &cite : evidence) {
            if (!onPage(cite.toObject()) || blank(cite.toObject(), "section"))
                return "Missing or invalid evidence page or section.";
        }
    }
    if (referenced != figures || !individuals.contains(components))
        return "Unreferenced figure or invalid coordination link.";
    for (const auto &value : reply.value("proposals").toArray()) {
        const auto p = value.toObject();
        if (!ids.contains(p.value("techniqueId").toString()) || !Vocabulary::keys().contains(p.value("category").toString())
                || !onPage(p) || blank(p, "label") || blank(p, "reason"))
            return "Invalid proposed term or evidence.";
    }
    for (const auto &value : reply.value("reviewIssues").toArray()) {
        const auto issue = value.toObject();
        if (blank(issue, "reason") || (!issue.value("page").isNull() && !onPage(issue)))
            return "Invalid review issue.";
    }
    return {};
}
