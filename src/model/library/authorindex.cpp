#include "authorindex.h"

#include <QJsonArray>
#include <QSet>
#include <algorithm>

/*!
    \class AuthorIndex
    \brief Groups a library's publications by the names saved in their bylines.

    Names are compared in full. Initials and alternate spellings stay separate.
*/

QString AuthorIndex::id(const QString &name)
{
    return name.simplified().normalized(QString::NormalizationForm_C).toCaseFolded();
}

QStringList AuthorIndex::names(const QJsonObject &paper)
{
    QStringList result;
    QSet<QString> seen;
    for (const auto &value : paper.value("authors").toArray()) {
        const auto name = value.toString().simplified();
        const auto key = id(name);
        if (key.isEmpty() || key == "@unknown" || seen.contains(key))
            continue;
        seen.insert(key);
        result.append(name);
    }
    return result;
}

AuthorIndex::AuthorIndex(const QList<QJsonObject> &documents)
{
    for (const auto &doc : documents) {
        const auto paper = doc.value("paper").toObject();
        const auto authors = names(paper);
        int count = 0;
        for (const auto &card : doc.value("techniques").toArray()) {
            if (!card.toObject().value("removed").toBool())
                ++count;
        }
        const QJsonObject entry{{"paperId", doc.value("paperId")}, {"title", paper.value("title")},
                                {"year", paper.value("year")}, {"venue", paper.value("venue")},
                                {"authors", QJsonArray::fromStringList(authors)}, {"techniques", count}};
        if (authors.isEmpty()) {
            m_labels.insert("@unknown", "Unknown");
            m_papers["@unknown"].append(entry);
        }
        for (const auto &name : authors) {
            const auto key = id(name);
            if (!m_labels.contains(key))
                m_labels.insert(key, name);
            m_papers[key].append(entry);
        }
    }
    for (auto &works : m_papers) {
        std::stable_sort(works.begin(), works.end(), [](const auto &a, const auto &b) {
            const int first = a.value("year").toInt(), second = b.value("year").toInt();
            if (first != second)
                return first > second;
            return QString::localeAwareCompare(a.value("title").toString(), b.value("title").toString()) < 0;
        });
    }
    m_ids = m_labels.keys();
    m_ids.removeAll("@unknown");
    std::sort(m_ids.begin(), m_ids.end(), [](const QString &a, const QString &b) {
        return QString::localeAwareCompare(a, b) < 0;
    });
    if (m_labels.contains("@unknown"))
        m_ids.append("@unknown");
}

QStringList AuthorIndex::ids() const
{
    return m_ids;
}

QString AuthorIndex::label(const QString &id) const
{
    return m_labels.value(id);
}

QList<QJsonObject> AuthorIndex::papers(const QString &id) const
{
    return m_papers.value(id);
}
