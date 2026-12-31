#pragma once

#include "model/schema/vocabulary.h"

#include <QLockFile>
#include <memory>

class GalleryLibrary final
{
public:
    /*! Uses local preferences independent of the app name and installation path. */
    explicit GalleryLibrary(const QString &settingsFolder = {});

    /*! Opens the last chosen library or initializes an isolated sample on first use. */
    bool restore();

    /*! Opens a library or creates one in an empty directory when requested. */
    bool open(const QString &folder, bool create = false);

    /*! Installs the bundled sample in an empty library on request. */
    bool addSample();

    /*! Indexes an atomically published paper without changing existing row numbers. */
    bool appendPublished(const QString &id);

    /*! Resolves the source PDF in the selected technique's paper directory. */
    QString sourcePdf(int row) const;

    /*! Returns the local preference directory shared by installed and development builds. */
    QString settingsFolder() const;

    /*! Returns the directory where the demonstration library belongs. */
    QString sampleFolder() const;

    /*! Returns the active folder or an empty string if opening failed. */
    QString folder() const;

    /*! Describes the last operation's failure. */
    QString error() const;

    /*! Returns the active library's vocabulary. */
    const Vocabulary &vocabulary() const;

    /*! Counts active techniques across all papers. */
    int count() const;

    /*! Returns the editable record of one technique. */
    QJsonObject technique(int row) const;

    /*! Returns the publication metadata for a technique. */
    QJsonObject paper(int row) const;

    /*! Resolves a selected gallery row to its paper, or empty for no selection. */
    QString paperId(int row) const;

    /*! Identifies bundled example records so research counts can omit them. */
    bool isSample(int row) const;

    /*! Returns the indexed publication snapshot for one exact paper identifier. */
    QJsonObject publishedPaper(const QString &id) const;

    /*! Returns the ordered figures for a technique, with resolved local image paths. */
    QList<QJsonObject> figures(int row) const;

    /*! Returns the index of the current cover in the filmstrip. */
    int coverIndex(int row) const;

    /*! Matches the query against a technique, its tags and its own paper. */
    bool matches(int row, const QString &query) const;

    /*! Saves changes to the editable fields without replacing unrelated paper data. */
    bool update(int row, const QJsonObject &changes);

private:
    /*! Checks a paper and its linked images before indexing active techniques. */
    bool validatePaper(const QString &root, const QString &id, const QJsonObject &document,
                       const Vocabulary &vocabulary);

    /*! Reads a JSON object and reports malformed or unavailable files. */
    QJsonObject read(const QString &path);

    /*! Writes one complete JSON document by atomic replacement. */
    bool write(const QString &path, const QJsonObject &document);

    /*! Retains a user-facing failure reason. */
    bool fail(const QString &message);

    QString m_settings;
    QString m_root;
    QString m_error;
    std::unique_ptr<QLockFile> m_lock;
    QJsonObject m_definitions;
    Vocabulary m_vocabulary;
    QList<QJsonObject> m_documents;
    QList<QPair<int, int>> m_rows;
};
