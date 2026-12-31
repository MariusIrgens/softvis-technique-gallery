#pragma once

#include "codexsettings.h"

#include <QMutex>
#include <QSet>
#include <QThread>
#include <atomic>

class PaperReviewer;

class ImportQueue final : public QThread
{
    Q_OBJECT
public:
    /*! Waits for all reviewers to leave the library before releasing its lock. */
    ~ImportQueue() override;

    /*! Identifies retries without a saved or in-memory reply while the queue is idle. */
    QSet<QString> requestsForRetry(const QString &root, const QStringList &jobs) const;

    /*! Imports selected sources and allows new requests only for explicitly approved retries. */
    void startImport(const QString &root, const CodexSettings &settings, const QStringList &sources,
                     const QStringList &retry = {}, const QSet<QString> &approvedRetries = {});

    /*! Runs a synthetic image and sign-in check without opening a library. */
    void testConnection(const CodexSettings &settings);

    /*! Requests a safe stop, keeping all unfinished copies available for retry. */
    void stop(bool cancel);

    /*! Removes one job from the current and future batches, or restores it while idle. */
    bool setSkipped(const QString &root, const QString &id, bool skipped);

signals:
    /*! Reports a batch summary and a separate line for each active reviewer. */
    void progress(const QString &text);

    /*! Announces a change to the durable job list in the current library. */
    void jobsChanged();

    /*! Forwards a pause or cancellation to all active reviewer threads. */
    void interruptReviewers();

    /*! Announces a committed paper for indexing in the main thread. */
    void published(const QString &root, const QString &id);

    /*! Reports the final summary after a batch or connection check. */
    void result(bool success, const QString &summary);

private:
    /*! Copies and deduplicates sources, then dispatches a bounded set of reviewers. */
    void run() override;

    /*! Scans sources without following directory cycles or entering the active library. */
    QStringList collect() const;

    QString m_root;
    CodexSettings m_settings;
    QStringList m_sources;
    QStringList m_retry;
    bool m_probe = false;
    QSet<QString> m_approved;
    std::atomic_bool m_cancel{false};
    QMutex m_jobs;
    QHash<QString, PaperReviewer *> m_reviewers;
    QHash<QString, QJsonObject> m_unsaved;
};
