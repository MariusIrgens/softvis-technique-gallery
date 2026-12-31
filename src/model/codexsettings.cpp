#include "codexsettings.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

/*!
    \class CodexSettings
    \brief Stores the user's Codex preferences for the gallery.

    Empty selections leave the CLI in charge of its defaults. Credentials
    remain with Codex and never enter the application preferences.
*/

QJsonObject CodexSettings::clientInfo()
{
    return {{"name", QStringLiteral("technique_gallery")},
            {"title", QGuiApplication::applicationDisplayName()},
            {"version", QStringLiteral("1.0")}};
}

CodexSettings CodexSettings::load(const QString &folder)
{
    QSettings store(folder + "/codex.ini", QSettings::IniFormat);
    store.setFallbacksEnabled(false);
    CodexSettings settings;
    settings.path = store.value("executable").toString();
    settings.model = store.value("model").toString();
    settings.effort = store.value("reasoning").toString();
    settings.timeout = store.value("timeout", settings.timeout).toInt();
    const int reviewers = store.value("reviewers").toInt();
    if (reviewers >= MinReviewers && reviewers <= MaxReviewers)
        settings.reviewers = reviewers;
    return settings;
}

bool CodexSettings::save(const QString &folder) const
{
    if (!valid() || (!path.isEmpty() && executable().isEmpty()))
        return false;
    QSettings store(folder + "/codex.ini", QSettings::IniFormat);
    store.setValue("executable", path);
    store.setValue("model", model);
    store.setValue("reasoning", effort);
    store.setValue("timeout", timeout);
    store.setValue("reviewers", reviewers);
    store.sync();
    return store.status() == QSettings::NoError;
}

bool CodexSettings::valid() const
{
    static const QRegularExpression id(QStringLiteral("\\A[a-zA-Z0-9][a-zA-Z0-9._:/-]{0,159}\\z"));
    static const QRegularExpression level(QStringLiteral("\\A[a-z][a-z0-9_-]{0,30}\\z"));
    return (model.isEmpty() || id.match(model).hasMatch())
            && (effort.isEmpty() || level.match(effort).hasMatch())
            && timeout >= MinTimeout && timeout <= MaxTimeout
            && reviewers >= MinReviewers && reviewers <= MaxReviewers;
}

QString CodexSettings::executable() const
{
    if (!path.isEmpty()) {
        const QFileInfo file(path);
        return file.isAbsolute() && file.isFile() && file.isExecutable() ? path : QString();
    }
    const auto found = QStandardPaths::findExecutable(QStringLiteral("codex"));
    if (!found.isEmpty())
        return found;
#ifdef Q_OS_MACOS
    for (const auto &app : {QStringLiteral("/Applications/ChatGPT.app"),
                            QStringLiteral("/Applications/Codex.app")}) {
        const auto resources = app + "/Contents/Resources/";
        for (const auto &name : {QStringLiteral("codex-cli/CodexCLI.app/Contents/MacOS/codex"),
                                 QStringLiteral("codex")}) {
            const QFileInfo file(resources + name);
            if (file.isFile() && file.isExecutable())
                return file.absoluteFilePath();
        }
    }
#endif
    return {};
}

QStringList CodexSettings::overrides() const
{
    QStringList args;
    if (!model.isEmpty())
        args << "--model" << model;
    if (!effort.isEmpty())
        args << "-c" << QStringLiteral("model_reasoning_effort=\"%1\"").arg(effort);
    return args;
}

QStringList CodexSettings::restrictions()
{
    return {"--disable", "shell_tool", "--disable", "unified_exec",
            "--disable", "apps", "--disable", "plugins", "--disable", "memories",
            "--disable", "hooks", "--disable", "multi_agent", "--disable", "multi_agent_v2",
            "--disable", "view_image", "--disable", "image_generation"};
}

void CodexSettings::prepare(QProcess &process, const QString &workspace, bool captureErrors)
{
    process.setWorkingDirectory(workspace);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.remove("CODEX_THREAD_ID");
    process.setProcessEnvironment(environment);
    if (!captureErrors)
        process.setStandardErrorFile(QProcess::nullDevice());
}
