#pragma once

#include "codexsettings.h"

#include <QSet>
#include <QThread>
#include <atomic>

class PaperStore;
class QPdfDocument;
class Vocabulary;

class ImportQueue final : public QThread
{
    Q_OBJECT
public:
    /*! Waits for the active worker to leave the library before its lock is released. */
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

signals:
    /*! Reports the current paper, page count or connection step. */
    void progress(const QString &text);

    /*! Announces a committed paper for indexing in the main thread. */
    void published(const QString &root, const QString &id);

    /*! Reports the final summary after a batch or connection check. */
    void result(bool success, const QString &summary);

private:
    /*! Serializes copying, CLI requests, rendering and publication in this worker. */
    void run() override;

    /*! Scans sources without following directory cycles or entering the active library. */
    QStringList collect() const;

    /*! Runs one recoverable job using a previously completed reply when available. */
    QString process(const PaperStore &store, const QString &id);

    /*! Pairs full page images and page text for one whole-paper request. */
    QString analyze(QPdfDocument &pdf, const Vocabulary &terms, int revision, QJsonObject &reply);

    QString m_root;
    CodexSettings m_settings;
    QStringList m_sources;
    QStringList m_retry;
    bool m_probe = false;
    QSet<QString> m_approved;
    std::atomic_bool m_cancel{false};
    QHash<QString, QJsonObject> m_unsaved;
};
