#pragma once

#include <QHash>
#include <QJsonObject>
#include <QStringList>

class AuthorIndex final
{
public:
    /*! Groups published papers by every author, including papers without cards. */
    explicit AuthorIndex(const QList<QJsonObject> &documents);

    /*! Returns each distinct nonempty name in byline order. */
    static QStringList names(const QJsonObject &paper);

    /*! Normalizes capitalization, whitespace and Unicode composition for lookup. */
    static QString id(const QString &name);

    /*! Lists author IDs alphabetically, with missing bylines last. */
    QStringList ids() const;

    /*! Returns the first spelling encountered for an author. */
    QString label(const QString &id) const;

    /*! Lists publication details and visible card counts, newest first. */
    QList<QJsonObject> papers(const QString &id) const;

private:
    QStringList m_ids;
    QHash<QString, QString> m_labels;
    QHash<QString, QList<QJsonObject>> m_papers;
};
