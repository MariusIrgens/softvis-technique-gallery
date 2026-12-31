#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QStringList>

class GalleryLibrary;

class TagExplorer final
{
public:
    /*! Indexes only loaded rows. The optional local search may include private notes. */
    explicit TagExplorer(const GalleryLibrary &library, const QJsonObject &filters = {}, const QString &localSearch = {});

    /*! Lists the controlled categories followed by publication fields. */
    static QStringList keys();

    /*! Checks the shape and sizes of category-to-term lists before transport. */
    static bool validTerms(const QJsonValue &value);

    /*! Toggles one include or exclusion and removes any opposite assignment. */
    static void toggle(QJsonObject &filters, const QString &key, const QString &id, bool exclude);

    /*! Narrows one matrix axis to a single included value. */
    static void narrow(QJsonObject &filters, const QString &key, const QString &id);

    /*! Returns the display name for a controlled or derived field. */
    QString label(const QString &key) const;

    /*! Returns the term label, including the reserved unknown bucket. */
    QString term(const QString &key, const QString &id) const;

    /*! Reports schema or unknown term errors instead of silently widening a query. */
    QString error() const;

    /*! Indicates whether a sample can be toggled alongside real records. */
    bool mixed() const;

    /*! Returns matching rows in the same order as the gallery. */
    QList<int> rows() const;

    /*! Reports distinct techniques and papers in the current selection. */
    QJsonObject totals() const;

    /*! Reports exact counts and alternative term counts ignoring this category's own filter. */
    QJsonObject overview(const QString &category = {}, bool byPaper = false) const;

    /*! Gives counts for co-occurrences on a single technique, with deduplicated paper totals. */
    QJsonObject matrix(const QString &rowKey, const QString &columnKey, bool byPaper = false) const;

    /*! Returns a bounded page of public identifiers, titles, tags and publication metadata. */
    QJsonObject find(int offset, int limit) const;

private:
    /*! Applies every condition except an optional facet whose alternatives are being displayed. */
    QSet<int> select(const QString &skip = {}) const;

    /*! Counts the distinct publications represented by a set of technique rows. */
    int papers(const QSet<int> &rows) const;

    /*! Orders terms by frequency, with labels as a stable secondary order. */
    QJsonArray terms(const QString &key, bool axis, bool byPaper) const;

    const GalleryLibrary &m_library;
    QJsonObject m_include;
    QJsonObject m_exclude;
    QHash<QString, QJsonObject> m_labels;
    QHash<QString, QHash<QString, QSet<int>>> m_index;
    QSet<int> m_base;
    QSet<int> m_matches;
    bool m_mixed = false;
    bool m_includeSample = false;
    QString m_error;
};
