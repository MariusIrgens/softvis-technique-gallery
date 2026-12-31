#include "vocabulary.h"

#include <QJsonArray>
#include <QSet>

/*!
    \class Vocabulary
    \brief Interprets the controlled categories saved in a library.

    IDs are local to each category. Unknown values and verified absence have
    distinct representations even if a display label changes.
*/

QStringList Vocabulary::keys()
{
    return {"domain", "datasetType", "source", "attributes", "actionTarget",
            "generalization", "marks", "channels", "facet", "manipulate", "reduce"};
}

bool Vocabulary::load(const QJsonObject &document)
{
    if (document.value("schemaVersion").toInt() != 1 || document.value("revision").toInt() < 1)
        return false;
    const auto categories = document.value("categories").toObject();
    for (const auto &key : keys()) {
        const auto category = categories.value(key).toObject();
        const auto values = category.value("terms").toObject();
        if (category.value("label").toString().isEmpty() || values.isEmpty())
            return false;
        for (auto it = values.begin(); it != values.end(); ++it) {
            if (it.key().isEmpty() || it.value().toString().trimmed().isEmpty())
                return false;
        }
    }
    m_categories = categories;
    return true;
}

QString Vocabulary::group(const QString &key) const
{
    return m_categories.value(key).toObject().value("group").toString();
}

QString Vocabulary::label(const QString &key) const
{
    return m_categories.value(key).toObject().value("label").toString();
}

QJsonObject Vocabulary::terms(const QString &key) const
{
    return m_categories.value(key).toObject().value("terms").toObject();
}

bool Vocabulary::legacy(const QString &key, const QString &id) const
{
    return m_categories.value(key).toObject().value("legacyOnly").toArray().contains(id);
}

bool Vocabulary::accepts(const QJsonObject &tags, const QJsonObject &previous) const
{
    if (tags.size() != keys().size())
        return false;
    for (const auto &key : keys()) {
        if (!tags.value(key).isArray())
            return false;
        const auto ids = tags.value(key).toArray();
        const auto values = terms(key);
        QSet<QString> seen;
        for (const auto &value : ids) {
            const auto id = value.toString();
            if (!values.contains(id) || seen.contains(id))
                return false;
            if (legacy(key, id) && !previous.value(key).toArray().contains(id))
                return false;
            if (id == "none" && (ids.size() != 1 || (key != "facet" && key != "manipulate" && key != "reduce")))
                return false;
            seen.insert(id);
        }
    }
    return true;
}

QStringList Vocabulary::labels(const QJsonObject &tags, const QString &key) const
{
    QStringList result;
    const auto categories = key.isEmpty() ? keys() : QStringList{key};
    for (const auto &category : categories) {
        const auto values = terms(category);
        for (const auto &id : tags.value(category).toArray())
            result << values.value(id.toString()).toString();
    }
    return result;
}
