#pragma once

#include <QJsonObject>

class VocabularyGrowth final
{
public:
    /*! Checks that a new revision only adds terms to the original categories. */
    static bool compatible(const QJsonObject &before, const QJsonObject &after);

    /*! Resolves evidence-backed labels into category-local IDs and records the outcome. */
    static void apply(QJsonObject &definitions, QJsonObject &paper);

private:
    /*! Forms a stable, punctuation-independent identifier from a label. */
    static QString key(const QString &label);

    /*! Returns a familiar label for a known variant in this category. */
    static QString preferred(const QString &category, const QString &id);

    /*! Applies the gallery's label conventions, preserving acronyms and action-target pairs. */
    static QString display(const QString &category, const QString &candidate);

    /*! Reuses an equivalent active term or adds one new term to its category. */
    static QString resolve(const QString &name, QJsonObject &category, const QString &label, bool &created);
};
