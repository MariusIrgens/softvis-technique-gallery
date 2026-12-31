#pragma once

#include <QJsonObject>
#include <QStringList>

class Vocabulary final
{
public:
    /*! Lists the eleven keys in the researcher's grouping order. */
    static QStringList keys();

    /*! Loads the category definitions after checking the library format. */
    bool load(const QJsonObject &document);

    /*! Returns the display group for a category. */
    QString group(const QString &key) const;

    /*! Returns the editable display label for a category. */
    QString label(const QString &key) const;

    /*! Returns the term labels indexed by stable ID. */
    QJsonObject terms(const QString &key) const;

    /*! Identifies historical terms retained for existing records. */
    bool legacy(const QString &key, const QString &id) const;

    /*! Validates a complete set of tags, preserving any historical assignments. */
    bool accepts(const QJsonObject &tags, const QJsonObject &previous) const;

    /*! Resolves one category or all categories into display labels. */
    QStringList labels(const QJsonObject &tags, const QString &key = {}) const;

private:
    QJsonObject m_categories;
};
