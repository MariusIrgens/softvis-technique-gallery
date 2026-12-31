#pragma once

#include "codexsettings.h"

#include <QMutex>
#include <QThread>

class PaperStore;
class QPdfDocument;
class Vocabulary;

class PaperReviewer final : public QThread
{
    Q_OBJECT
public:
    /*! Creates a single-use reviewer with the consent and any retained reply for this paper. */
    PaperReviewer(const QString &root, const QString &id, const CodexSettings &settings,
                  bool approved, const QJsonObject &unsaved, QMutex &publication);

    /*! Returns the failure description after the thread finishes. */
    QString error() const;

    /*! Returns a completed reply that could not be saved to the job folder. */
    QJsonObject unsaved() const;

    /*! Reports whether Codex rejected this request due to a usage or request limit. */
    bool limited() const;

    /*! Marks this job skipped and interrupts its request unless publication has started. */
    bool skip();

signals:
    /*! Describes the current stage without sending paper text or diagnostics to the UI. */
    void progress(const QString &text);

private:
    /*! Owns the PDF and CLI process for the entire job on the reviewer thread. */
    void run() override;

    /*! Validates against the job snapshot, caches the reply and serializes publication. */
    QString process(const PaperStore &store);

    /*! Pairs full page images and page text for one whole-paper request. */
    QString analyze(QPdfDocument &pdf, const Vocabulary &terms, int revision, QJsonObject &reply);

    QString m_root;
    QString m_id;
    CodexSettings m_settings;
    bool m_approved;
    QJsonObject m_unsaved;
    QMutex &m_publication;
    QMutex m_gate;
    bool m_publishing = false;
    QString m_error;
    bool m_limited = false;
};
