#include "tagexplorer.h"
#include "authorindex.h"
#include "gallerylibrary.h"

#include <algorithm>

/*!
    \class TagExplorer
    \brief Computes card-level filters, facets and matrices from published records.

    All intersections use technique rows before counting distinct papers.
    This transient index never loads a PDF or changes the saved vocabulary.
*/

QStringList TagExplorer::keys()
{
    return Vocabulary::keys() + QStringList{"author", "venue", "year"};
}

TagExplorer::TagExplorer(const GalleryLibrary &library, const QJsonObject &filters, const QString &localSearch)
    : m_library(library), m_include(filters.value("include").toObject()), m_exclude(filters.value("exclude").toObject())
{
    const auto categories = keys();
    for (const auto &key : categories) {
        m_labels[key] = library.vocabulary().terms(key);
        m_labels[key].insert("@unknown", "Unknown");
    }
    QString previousPaper;
    QJsonArray byline;
    for (int row = 0; row < library.count(); ++row) {
        const auto paper = library.paper(row);
        const auto paperId = library.paperId(row);
        if (paperId != previousPaper) {
            previousPaper = paperId;
            byline = {};
            for (const auto &name : AuthorIndex::names(paper)) {
                const auto id = AuthorIndex::id(name);
                if (!m_labels["author"].contains(id))
                    m_labels["author"].insert(id, name);
                byline.append(id);
            }
        }
        const auto tags = library.technique(row).value("tags").toObject();
        if (localSearch.isEmpty() || library.matches(row, localSearch))
            m_base.insert(row);
        for (const auto &key : categories) {
            auto values = key == "author" ? byline : tags.value(key).toArray();
            if (key == "year" || key == "venue") {
                const auto value = paper.value(key).toVariant().toString().trimmed();
                if (!value.isEmpty()) {
                    m_labels[key].insert(value, value);
                    values = {value};
                }
            }
            if (values.isEmpty())
                values.append("@unknown");
            for (const auto &id : std::as_const(values))
                m_index[key][id.toString()].insert(row);
        }
    }
    for (const auto &side : {m_include, m_exclude}) {
        for (auto it = side.begin(); it != side.end(); ++it) {
            for (const auto &id : it.value().toArray()) {
                if (!m_labels.value(it.key()).contains(id.toString())) {
                    m_error = "Unknown category or term. Use get_tag_overview for valid IDs.";
                    return;
                }
            }
        }
    }
    m_matches = select();
}

bool TagExplorer::validTerms(const QJsonValue &value)
{
    if (!value.isObject())
        return false;
    const auto object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        const auto ids = it.value().toArray();
        if (!keys().contains(it.key()) || ids.isEmpty() || ids.size() > 100)
            return false;
        for (const auto &id : ids) {
            if (id.toString().isEmpty() || id.toString().size() > 512)
                return false;
        }
    }
    return true;
}

void TagExplorer::toggle(QJsonObject &filters, const QString &key, const QString &id, bool exclude)
{
    for (const QString field : {"include", "exclude"}) {
        auto values = filters.value(field).toObject();
        auto ids = values.value(key).toArray();
        if (ids.contains(id))
            ids.erase(std::find(ids.begin(), ids.end(), QJsonValue(id)));
        else if ((field == "exclude") == exclude)
            ids.append(id);
        if (ids.isEmpty())
            values.remove(key);
        else
            values.insert(key, ids);
        if (values.isEmpty())
            filters.remove(field);
        else
            filters.insert(field, values);
    }
}

void TagExplorer::narrow(QJsonObject &filters, const QString &key, const QString &id)
{
    auto included = filters.value("include").toObject();
    included.insert(key, QJsonArray{id});
    filters.insert("include", included);
}

QString TagExplorer::label(const QString &key) const
{
    if (key == "author")
        return "Author";
    if (key == "year")
        return "Year";
    if (key == "venue")
        return "Venue";
    return m_library.vocabulary().label(key);
}

QString TagExplorer::term(const QString &key, const QString &id) const
{
    return m_labels.value(key).value(id).toString();
}

QString TagExplorer::error() const
{
    return m_error;
}

QSet<int> TagExplorer::select(const QString &skip) const
{
    auto result = m_base;
    for (auto it = m_include.begin(); it != m_include.end(); ++it) {
        if (it.key() == skip)
            continue;
        QSet<int> any;
        for (const auto &id : it.value().toArray())
            any.unite(m_index.value(it.key()).value(id.toString()));
        result.intersect(any);
    }
    for (auto it = m_exclude.begin(); it != m_exclude.end(); ++it) {
        if (it.key() != skip) {
            for (const auto &id : it.value().toArray())
                result.subtract(m_index.value(it.key()).value(id.toString()));
        }
    }
    return result;
}

QList<int> TagExplorer::rows() const
{
    auto result = m_matches.values();
    std::sort(result.begin(), result.end());
    return result;
}

int TagExplorer::papers(const QSet<int> &rows) const
{
    QSet<QString> ids;
    for (const auto row : rows)
        ids.insert(m_library.paperId(row));
    return ids.size();
}

QJsonObject TagExplorer::totals() const
{
    return {{"techniques", m_matches.size()}, {"papers", papers(m_matches)}};
}

QJsonArray TagExplorer::terms(const QString &key, bool axis, bool byPaper) const
{
    const auto others = axis ? m_matches : select(key);
    const auto labels = m_labels.value(key);
    const auto index = m_index.value(key);
    const auto included = m_include.value(key).toArray();
    const auto excluded = m_exclude.value(key).toArray();
    QList<QJsonObject> entries;
    for (auto it = labels.begin(); it != labels.end(); ++it) {
        const auto id = it.key();
        const auto matches = index.value(id) & m_matches;
        if (axis && (matches.isEmpty() || (!included.isEmpty() && !included.contains(id))))
            continue;
        QJsonObject item{{"id", id}, {"label", it.value()}, {"techniques", matches.size()}, {"papers", papers(matches)}};
        if (!axis) {
            const auto available = index.value(id) & others;
            item.insert("availableTechniques", available.size());
            item.insert("availablePapers", papers(available));
            item.insert("included", included.contains(id));
            item.insert("excluded", excluded.contains(id));
        }
        entries.append(item);
    }
    const QString order = axis ? (byPaper ? "papers" : "techniques")
                               : (byPaper ? "availablePapers" : "availableTechniques");
    std::sort(entries.begin(), entries.end(), [&order](const auto &a, const auto &b) {
        const auto left = a.value(order).toInt(), right = b.value(order).toInt();
        if (left != right)
            return left > right;
        return a.value("label").toString() < b.value("label").toString();
    });
    QJsonArray result;
    for (const auto &item : std::as_const(entries))
        result.append(item);
    return result;
}

QJsonObject TagExplorer::overview(const QString &category, bool byPaper) const
{
    auto result = totals();
    QJsonArray categories;
    for (const auto &key : keys()) {
        if (!category.isEmpty() && category != key)
            continue;
        const auto group = m_library.vocabulary().group(key);
        categories.append(QJsonObject{{"key", key}, {"label", label(key)}, {"group", group.isEmpty() ? "Publication" : group},
                                      {"terms", terms(key, false, byPaper)}});
    }
    result.insert("categories", categories);
    return result;
}

QJsonObject TagExplorer::matrix(const QString &rowKey, const QString &columnKey, bool byPaper) const
{
    auto result = totals();
    const auto rows = terms(rowKey, true, byPaper), columns = terms(columnKey, true, byPaper);
    result.insert("rowCategory", rowKey);
    result.insert("columnCategory", columnKey);
    result.insert("rows", rows);
    result.insert("columns", columns);
    QJsonArray cells;
    for (const auto &row : rows) {
        const auto rid = row.toObject().value("id").toString();
        const auto rowsWithTag = m_index.value(rowKey).value(rid) & m_matches;
        for (const auto &column : columns) {
            const auto cid = column.toObject().value("id").toString();
            const auto both = rowsWithTag & m_index.value(columnKey).value(cid);
            if (!both.isEmpty())
                cells.append(QJsonObject{{"rowId", rid}, {"columnId", cid}, {"techniques", both.size()},
                                         {"papers", papers(both)}});
        }
    }
    result.insert("cells", cells);
    return result;
}

QJsonObject TagExplorer::find(int offset, int limit) const
{
    auto result = totals();
    QJsonArray matches;
    for (int row : rows().mid(offset, limit)) {
        const auto card = m_library.technique(row);
        const auto paper = m_library.paper(row);
        QJsonObject tags;
        for (const auto &key : Vocabulary::keys())
            tags.insert(key, card.value("tags").toObject().value(key).toArray());
        matches.append(QJsonObject{{"paperId", m_library.paperId(row)}, {"paperTitle", paper.value("title").toString()},
                                   {"venue", paper.value("venue").toString()}, {"year", paper.value("year").toVariant().toString()},
                                   {"techniqueId", card.value("id").toString()}, {"name", card.value("name").toString()},
                                   {"authors", QJsonArray::fromStringList(AuthorIndex::names(paper))}, {"tags", tags}});
    }
    result.insert("results", matches);
    result.insert("offset", offset);
    if (offset + matches.size() < m_matches.size())
        result.insert("nextOffset", offset + matches.size());
    return result;
}
