#pragma once

#include <QJsonObject>
#include <QStringList>

class QPdfDocument;

class PaperStore final
{
public:
    // Older builds reserved this directory for the bundled example. Imported IDs are PDF digests.
    static constexpr auto legacySampleId = "sample-matrix";

    /*! Resolves job and publication directories inside the locked library. */
    explicit PaperStore(const QString &root);

    /*! Reads a JSON record without modifying library state on error. */
    static QJsonObject read(const QString &path);

    /*! Atomically replaces a job or staging record. */
    static bool write(const QString &path, const QJsonObject &record);

    /*! Preserves the original JSON before an automatic update and rejects conflicting edits. */
    static bool saveAutomatic(const QString &path, const QJsonObject &before, const QJsonObject &after);

    /*! Returns a contained job directory for a content digest. */
    QString job(const QString &id) const;

    /*! Lists saved papers and outstanding jobs, optionally including removed jobs for restoration. */
    QList<QJsonObject> records(bool includeSkipped = false) const;

    /*! Reads one unfinished job without following links or reopening a published paper. */
    QJsonObject pendingJob(const QString &id) const;

    /*! Removes or restores a job without losing its PDF, saved analysis or duplicate protection. */
    bool setSkipped(const QString &id, bool skipped) const;

    /*! Selects unpublished jobs in the requested states, preserving the displayed order. */
    static QStringList pendingIds(const QList<QJsonObject> &records, const QStringList &states);

    /*! Stages a private copy and identifies identical content before queuing it. */
    QString enqueue(const QString &source, QString &id, bool &duplicate) const;

    /*! Confirms that the supplied copy still matches the recorded digest. */
    bool intact(const QString &id) const;

    /*! Renders validated source rectangles and atomically installs a complete paper. */
    QString publish(const QString &id, QPdfDocument &pdf, QJsonObject record) const;

private:
    /*! Hashes a copied document without loading the entire PDF into memory. */
    static QString digest(const QString &file);

    QString m_root;
};
