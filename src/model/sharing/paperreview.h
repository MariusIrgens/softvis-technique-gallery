#pragma once

#include <QJsonObject>

class QImage;
class Vocabulary;

class PaperReview final
{
public:
    /*! Captures one approved publication for a bounded read or background render. */
    PaperReview(const QString &root, const QJsonObject &record);

    /*! Lists visible techniques, extraction notes and automatic vocabulary decisions. */
    QJsonObject summary(const QString &revision) const;

    /*! Resolves the selected card's ordered figures, components and vocabulary. */
    QJsonObject technique(const QString &id, const Vocabulary &vocabulary) const;

    /*! Returns one checked crop or one PDF page using an independent document. */
    QJsonObject evidence(const QJsonObject &args) const;

private:
    /*! Copies only explicitly shared record fields. */
    static QJsonObject fields(const QJsonObject &source, const QStringList &keys);

    /*! Finds a paper-local figure and excludes all storage details. */
    QJsonObject figure(const QString &id) const;

    /*! Encodes a size-limited image as a single MCP content item. */
    static QJsonObject withImage(QJsonObject result, QImage image);

    QString m_root;
    QJsonObject m_record;
};
