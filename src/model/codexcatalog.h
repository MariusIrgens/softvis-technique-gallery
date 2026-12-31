#pragma once

#include <QJsonArray>
#include <QObject>
#include <QTemporaryDir>

class QProcess;

class CodexCatalog final : public QObject
{
    Q_OBJECT

public:
    /*! Stops discovery when the settings window is destroyed. */
    ~CodexCatalog() override;

    /*! Starts a fresh model query for a resolved CLI path. */
    void refresh(const QString &program);

    /*! Stops the metadata process and ignores any outstanding replies. */
    void cancel();

    /*! Returns the current model choices in CLI display order. */
    const QJsonArray &models() const;

    /*! Returns the supported levels for the selected model or CLI default. */
    QStringList efforts(const QString &model) const;

signals:
    /*! Reports a completed list or a safe, recoverable discovery error. */
    void ready(const QString &error);

private:
    /*! Sends a single newline-delimited protocol message. */
    void send(const QJsonObject &message);

    /*! Consumes the initialization response and subsequent model pages. */
    void read();

    /*! Filters hidden and malformed records and follows any continuation cursor. */
    void page(const QJsonObject &result);

    /*! Stops the query and discards partial results after an error. */
    void finish(const QString &error = {});

    QTemporaryDir m_workspace;
    QProcess *m_process = nullptr;
    QJsonArray m_models;
    int m_request = 0;
};
