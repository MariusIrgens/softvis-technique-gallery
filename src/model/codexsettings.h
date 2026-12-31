#pragma once

#include <QJsonObject>
#include <QStringList>

class QProcess;

struct CodexSettings final
{
    static constexpr int MinTimeout = 1;
    static constexpr int MaxTimeout = 3600;
    static constexpr int MinReviewers = 1;
    static constexpr int MaxReviewers = 5;
    QString path;
    QString model;
    QString effort;
    int timeout = 300;
    int reviewers = 3;

    /*! Reads this user's application preferences outside the portable library. */
    static CodexSettings load(const QString &folder);

    /*! Persists only validated preferences and reports any storage failure. */
    bool save(const QString &folder) const;

    /*! Validates CLI choices, the per-paper timeout and the reviewer limit. */
    bool valid() const;

    /*! Resolves a trusted custom path or PATH and desktop bundle defaults. */
    QString executable() const;

    /*! Returns explicit overrides only for choices the user has made. */
    QStringList overrides() const;

    /*! Disables integrations that are unnecessary for model lookup and structured text. */
    static QStringList restrictions();

    /*! Identifies the running application to the Codex model service. */
    static QJsonObject clientInfo();

    /*! Isolates a CLI process from the editor thread and project directory. */
    static void prepare(QProcess &process, const QString &workspace, bool captureErrors = false);
};
