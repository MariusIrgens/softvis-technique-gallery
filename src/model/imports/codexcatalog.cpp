#include "codexcatalog.h"
#include "codexsettings.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

/*!
    \class CodexCatalog
    \brief Queries the installed CLI for visible models and reasoning levels.

    The short-lived app server handles only initialization and model discovery.
    It never opens a conversation or receives paper content.
*/

CodexCatalog::~CodexCatalog()
{
    cancel();
}

void CodexCatalog::refresh(const QString &program)
{
    cancel();
    m_models = {};
    if (program.isEmpty() || !m_workspace.isValid()) {
        emit ready(tr("Codex is unavailable. Choose the CLI executable or use automatic detection."));
        return;
    }
    m_request = 1;
    m_process = new QProcess(this);
    CodexSettings::prepare(*m_process, m_workspace.path());
    connect(m_process, &QProcess::started, this, [this] {
        send({{"id", m_request}, {"method", "initialize"},
              {"params", QJsonObject{{"clientInfo", CodexSettings::clientInfo()}}}});
    });
    connect(m_process, &QProcess::readyReadStandardOutput, this, &CodexCatalog::read);
    connect(m_process, &QProcess::errorOccurred, this, [this] {
        finish(tr("Could not run the Codex model lookup. Check the executable."));
    });
    connect(m_process, &QProcess::finished, this, [this] {
        finish(tr("This CLI did not return a model list. You can still test the defaults."));
    });
    QTimer::singleShot(15000, m_process, [this, process = m_process] {
        if (m_process == process)
            finish(tr("Model lookup timed out. Retry or use the defaults."));
    });
    m_process->start(program, QStringList{"app-server", "--listen", "stdio://"} + CodexSettings::restrictions());
}

void CodexCatalog::cancel()
{
    if (!m_process)
        return;
    auto *process = m_process;
    m_process = nullptr;
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(500);
    }
    process->deleteLater();
}

const QJsonArray &CodexCatalog::models() const
{
    return m_models;
}

QStringList CodexCatalog::efforts(const QString &model) const
{
    QStringList choices;
    for (const auto &entry : m_models) {
        const auto item = entry.toObject();
        if (model.isEmpty() ? !item.value("isDefault").toBool() : item.value("model") != model)
            continue;
        for (const auto &level : item.value("supportedReasoningEfforts").toArray()) {
            CodexSettings settings;
            settings.effort = level.toObject().value("reasoningEffort").toString();
            if (!settings.effort.isEmpty() && settings.valid() && !choices.contains(settings.effort))
                choices << settings.effort;
        }
        break;
    }
    return choices;
}

void CodexCatalog::send(const QJsonObject &message)
{
    m_process->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
}

void CodexCatalog::read()
{
    while (m_process && m_process->canReadLine()) {
        const auto reply = QJsonDocument::fromJson(m_process->readLine()).object();
        if (reply.value("id").toInt() != m_request || reply.contains("method"))
            continue;
        if (!reply.value("result").isObject()) {
            finish(tr("Codex could not list models. Check your sign-in or retry."));
            return;
        }
        if (m_request == 1) {
            send({{"method", "initialized"}, {"params", QJsonObject{}}});
            send({{"id", ++m_request}, {"method", "model/list"},
                  {"params", QJsonObject{{"limit", 100}, {"includeHidden", false}}}});
        } else {
            page(reply.value("result").toObject());
        }
    }
}

void CodexCatalog::page(const QJsonObject &result)
{
    if (!result.value("data").isArray() || m_request > 20) {
        finish(tr("Codex returned an incomplete model list."));
        return;
    }
    for (const auto &value : result.value("data").toArray()) {
        auto item = value.toObject();
        CodexSettings settings;
        settings.model = item.value("model").toString(item.value("id").toString());
        if (settings.model.isEmpty() || !settings.valid() || item.value("hidden").toBool())
            continue;
        const auto modes = item.value("inputModalities").toArray();
        if (!modes.isEmpty() && !modes.contains("image"))
            continue;
        item.insert("model", settings.model);
        m_models.append(item);
    }
    const auto cursor = result.value("nextCursor").toString();
    if (cursor.isEmpty()) {
        finish(m_models.isEmpty() ? tr("No models were listed. You can still test the defaults.") : QString());
        return;
    }
    send({{"id", ++m_request}, {"method", "model/list"},
          {"params", QJsonObject{{"limit", 100}, {"includeHidden", false}, {"cursor", cursor}}}});
}

void CodexCatalog::finish(const QString &error)
{
    cancel();
    if (!error.isEmpty())
        m_models = {};
    emit ready(error);
}
