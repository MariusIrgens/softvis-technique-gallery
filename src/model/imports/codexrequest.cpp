#include "codexrequest.h"
#include "model/schema/extractioncontract.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QProcess>
#include <QRegularExpression>
#include <QThread>

/*!
    \class CodexRequest
    \brief Runs an ephemeral image request in the worker thread.

    Only the final structured message of a successful completed turn can become a result.
*/

CodexRequest::CodexRequest(const CodexSettings &settings)
    : m_settings(settings)
{
}

QString CodexRequest::attachment(int page) const
{
    return m_workspace.isValid() ? m_workspace.filePath(QString("page-%1.png").arg(page)) : QString();
}

QString CodexRequest::analyze(const QByteArray &prompt, int pages, QJsonObject &reply)
{
    return request(prompt, pages, reply, false);
}

bool CodexRequest::limited() const
{
    return m_limited;
}

QString CodexRequest::request(const QByteArray &prompt, int pages, QJsonObject &reply, bool test)
{
    m_limited = false;
    const auto program = m_settings.executable();
    if (program.isEmpty() || !m_settings.valid())
        return tr("Check the CLI executable, model and timeout in Codex settings.");
    const auto schema = m_workspace.filePath("schema.json");
    if (!m_workspace.isValid() || prompt.isEmpty()
            || !QFile::copy(test ? ":/gallery/probe-schema.json" : ":/gallery/extraction-schema.json", schema))
        return tr("Cannot prepare a temporary Codex request. Check available disk space.");
    QStringList args{"exec", "--ignore-user-config", "--json", "--ephemeral", "--skip-git-repo-check",
                     "--sandbox", "read-only", "--web-search", "disabled", "--no-subagents",
                     "-C", m_workspace.path(), "--output-schema", schema};
    args << CodexSettings::restrictions() << m_settings.overrides();
    for (int i = 1; i <= pages; ++i)
        args << "--image" << attachment(i);
    args << "-";
    QProcess process;
    CodexSettings::prepare(process, m_workspace.path(), true);
    QElapsedTimer elapsed;
    elapsed.start();
    process.start(program, args);
    if (!process.waitForStarted(5000))
        return tr("Could not start Codex. Check the executable in Settings.");
    process.write(prompt);
    process.closeWriteChannel();
    QByteArray data, diagnostics;
    QString last;
    bool complete = false, invalid = false;
    while (true) {
        if (QThread::currentThread()->isInterruptionRequested() || elapsed.elapsed() > m_settings.timeout * 1000) {
            process.kill();
            process.waitForFinished(2000);
            return tr("Codex was interrupted or timed out. Check the timeout before retrying.");
        }
        if (process.state() != QProcess::NotRunning)
            process.waitForReadyRead(100);
        const bool done = process.state() == QProcess::NotRunning;
        diagnostics = (diagnostics + process.readAllStandardError()).right(8192);
        data += process.readAllStandardOutput();
        if (done)
            data += '\n';
        int end;
        while ((end = data.indexOf('\n')) >= 0) {
            const auto line = data.left(end).trimmed();
            data.remove(0, end + 1);
            if (line.isEmpty())
                continue;
            const auto event = QJsonDocument::fromJson(line).object();
            const auto type = event.value("type").toString();
            const auto item = event.value("item").toObject();
            if (type.isEmpty() || complete || type == "turn.failed") {
                invalid = true;
                diagnostics += line.left(2048);
            } else if (type == "turn.started") {
                emit progress(pages == 1 ? tr("Codex is examining 1 page…")
                                         : tr("Codex is examining %1 pages…").arg(pages));
            } else if (type == "item.completed" && item.value("type") == "agent_message") {
                last = item.value("text").toString();
            } else if (type == "turn.completed") {
                complete = true;
            } else if (type == "error") {
                diagnostics += line.left(2048);
            }
        }
        if (done)
            break;
    }
    const auto result = QJsonDocument::fromJson(last.toUtf8());
    if (invalid || !complete || !result.isObject() || process.exitStatus() != QProcess::NormalExit
            || process.exitCode() != 0 || process.bytesToWrite() != 0) {
        const auto lower = diagnostics.toLower();
        // A request ID or character offset can also contain the digits 401 or 429.
        static const QRegularExpression signIn(R"(login|unauthorized|\b401\b)");
        static const QRegularExpression throttled(
                R"(\b429\b|too many requests|quota|(?:rate|usage|request|concurrency|spending)[ _-]?limit)");
        const auto diagnostic = QString::fromUtf8(lower);
        if (signIn.match(diagnostic).hasMatch())
            return tr("Sign in with the selected Codex CLI and retry.");
        if (lower.contains("image") && lower.contains("support"))
            return tr("Select a model with image input in Codex settings.");
        if (lower.contains("unexpected argument") || lower.contains("unknown feature"))
            return tr("This CLI lacks required options. Choose the current Codex CLI in Settings.");
        if (throttled.match(diagnostic).hasMatch()) {
            m_limited = true;
            return tr("Codex reported a usage or request limit. Check your account and request size.");
        }
        if (lower.contains("limit"))
            return tr("Codex reported a limit. Check the request size before retrying.");
        return tr("Codex did not complete a valid response. Test the connection, then retry.");
    }
    reply = result.object();
    return {};
}

QString CodexRequest::probe()
{
    if (!m_workspace.isValid() || m_settings.executable().isEmpty())
        return tr("Choose an executable Codex CLI in Settings.");
    QProcess check;
    CodexSettings::prepare(check, m_workspace.path(), true);
    for (const auto &args : {QStringList{"--version"}, QStringList{"login", "status"}}) {
        check.start(m_settings.executable(), args);
        if (!check.waitForFinished(5000) || check.exitStatus() != QProcess::NormalExit || check.exitCode()) {
            check.kill();
            return tr("Cannot verify Codex. Check the CLI and sign in with codex login.");
        }
        if (args.first() == "--version")
            emit progress(QString::fromUtf8(check.readAllStandardOutput()).trimmed() + tr(" · Checking sign-in…"));
    }
    QImage image(1000, 500, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    QFont font;
    font.setPixelSize(56);
    p.setFont(font);
    p.setPen(Qt::white);
    const QStringList labels{"OAK 27", "PINE 84"};
    for (int i = 0; i < 2; ++i) {
        const QRect panel(50 + 500 * i, 100, 400, 300);
        p.fillRect(panel, QColor(i ? "#7c488f" : "#086d67"));
        p.drawText(panel, Qt::AlignCenter, labels[i]);
    }
    p.end();
    if (!image.save(attachment(1)))
        return tr("Cannot prepare the image test.");
    QJsonObject reply;
    const auto error = request("Read both colored panels left to right. Return their exact labels and bounding "
                               "boxes as [x,y,width,height] in fractions of the full image from top left. "
                               "Do not use any tools.", 1, reply, true);
    if (!error.isEmpty())
        return error;
    const auto panels = reply.value("panels").toArray();
    for (int i = 0; i < 2; ++i) {
        const auto panel = panels.at(i).toObject();
        const auto rect = ExtractionContract::region(panel.value("region"));
        if (panels.size() != 2 || panel.value("label").toString().simplified() != labels[i]
                || qAbs(rect.x() - (0.05 + i * 0.5)) > 0.06 || qAbs(rect.y() - 0.2) > 0.06
                || qAbs(rect.width() - 0.4) > 0.08 || qAbs(rect.height() - 0.6) > 0.08)
            return tr("The model missed a label or panel boundary. Try another image-capable model.");
    }
    return {};
}
