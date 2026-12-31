#pragma once

#include <QObject>
#include <QStringList>

class QJsonObject;

class ImportChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Rejects partial responses, invalid references and out-of-bounds crops. */
    void checkContract();

    /*! Exercises isolated page requests, two vector crops, recovery and source navigation. */
    void extractPaper();

    /*! Checks the reviewer default, valid range, persistence and settings dialog. */
    void reviewerSettings();

    /*! Exercises overlapping requests, slot reuse, progress and shared vocabulary publication. */
    void parallelReviewers();

    /*! Verifies batch interruption, serial mode and reduced concurrency after a request limit. */
    void reviewerControls();

    /*! Removes queued and active papers individually without disrupting the other reviewers. */
    void removeFromQueue();

    /*! Checks persistent removal, duplicate imports, failed retries and offline restoration. */
    void restoreRemovedPaper();

    /*! Distinguishes rate limits from individual oversized requests. */
    void reviewerLimits();

    /*! Retries a mix of failed imports with one confirmation, leaving unrelated jobs untouched. */
    void retryFailedImports();

private:
    /*! Installs a temporary CLI that records the request and emits the given extraction result. */
    static bool simulateCli(const QString &path, const QJsonObject &reply, const QByteArray &end);

    /*! Queues four synthetic PDFs and installs a CLI that waits for per-paper replies. */
    static QStringList reviewerBatch(const QString &root, const QString &program);

    /*! Releases a waiting simulated reviewer with a tagged one-page extraction. */
    static bool releaseReviewer(const QString &program, int index, int revision, const QString &label);
};
