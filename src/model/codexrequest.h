#pragma once

#include "codexsettings.h"
#include <QObject>
#include <QTemporaryDir>

class CodexRequest final : public QObject
{
    Q_OBJECT
public:
    /*! Constructs an isolated working directory for one request on the import thread. */
    explicit CodexRequest(const CodexSettings &settings);

    /*! Reserves a page attachment path in this request's temporary directory. */
    QString attachment(int page) const;

    /*! Sends the provided pages and reads a complete structured response. */
    QString analyze(const QByteArray &prompt, int pages, QJsonObject &reply);

    /*! Reports a request or usage limit on the last failed CLI turn. */
    bool limited() const;

    /*! Verifies local setup and recognition of two labelled image regions. */
    QString probe();

signals:
    /*! Reports progress without disclosing paper text or CLI transcripts. */
    void progress(const QString &message);

private:
    /*! Runs the event stream with bounded waits and cooperative cancellation. */
    QString request(const QByteArray &prompt, int pages, QJsonObject &reply, bool test);

    CodexSettings m_settings;
    QTemporaryDir m_workspace;
    bool m_limited = false;
};
