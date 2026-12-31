#include "importqueue.h"
#include "codexrequest.h"
#include "model/library/paperstore.h"
#include "paperreviewer.h"

#include <QDir>
#include <QEventLoop>
#include <QMap>
#include <QMutex>
#include <QSet>

/*!
    \class ImportQueue
    \brief Coordinates independent whole-paper requests outside the window’s event loop.

    Only fully published IDs cross back to the gallery. An interruption leaves private
    copies available for explicit resumption and never authorizes a new request at startup.
*/

ImportQueue::~ImportQueue()
{
    stop(false);
    wait();
}

QSet<QString> ImportQueue::requestsForRetry(const QString &root, const QStringList &jobs) const
{
    QSet<QString> requests;
    if (isRunning())
        return requests;
    const PaperStore store(root);
    for (const auto &id : jobs) {
        const auto dir = store.job(id);
        const auto job = store.pendingJob(id);
        if (!job.isEmpty() && job.value("status") != "Skipped"
                && !QFileInfo::exists(dir + "/reply.json") && !m_unsaved.contains(dir))
            requests.insert(id);
    }
    return requests;
}

void ImportQueue::startImport(const QString &root, const CodexSettings &settings, const QStringList &sources,
                              const QStringList &retry, const QSet<QString> &approvedRetries)
{
    if (isRunning() || root.isEmpty())
        return;
    m_settings = settings;
    m_sources = sources;
    m_root = root;
    m_retry = retry;
    m_approved = approvedRetries;
    m_probe = false;
    m_cancel = false;
    start();
}

void ImportQueue::testConnection(const CodexSettings &settings)
{
    if (isRunning())
        return;
    m_cancel = false;
    m_probe = true;
    m_settings = settings;
    start();
}

void ImportQueue::stop(bool cancel)
{
    if (isRunning()) {
        if (cancel)
            m_cancel = true;
        requestInterruption();
        emit interruptReviewers();
    }
}

bool ImportQueue::setSkipped(const QString &root, const QString &id, bool skipped)
{
    // Serialize the user's choice with dispatch and completion for this job.
    QMutexLocker lock(&m_jobs);
    if (isRunning() && (!skipped || root != m_root || m_probe))
        return false;
    auto *reviewer = m_reviewers.value(id);
    const bool changed = reviewer ? reviewer->skip() : PaperStore(root).setSkipped(id, skipped);
    if (!changed)
        return false;
    lock.unlock();
    emit jobsChanged();
    if (!isRunning())
        emit progress(skipped ? tr("Removed from queue · Show removed in Papers to restore")
                              : tr("Restored to queue · Open Papers to resume or retry"));
    return true;
}

QStringList ImportQueue::collect() const
{
    QStringList files;
    auto todo = m_sources;
    QSet<QString> seen;
    while (!todo.isEmpty() && !isInterruptionRequested()) {
        const QFileInfo info(todo.takeFirst());
        const auto path = info.canonicalFilePath();
        if (info.isSymLink() || (!path.isEmpty() && (seen.contains(path) || path == m_root
                || path.startsWith(m_root + "/"))))
            continue;
        if (!path.isEmpty())
            seen.insert(path);
        if (info.isDir()) {
            if (path.isEmpty() || (QFileInfo::exists(path + "/library.json")
                    && QFileInfo::exists(path + "/vocabulary.json")))
                continue;
            const auto entries = QDir(path).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot
                                                          | QDir::NoSymLinks, QDir::Name);
            for (const auto &entry : entries)
                todo.append(entry.absoluteFilePath());
        } else if (!info.suffix().compare("pdf", Qt::CaseInsensitive)) {
            files.append(info.absoluteFilePath());
        }
    }
    return files;
}

void ImportQueue::run()
{
    if (m_probe) {
        CodexRequest probe(m_settings);
        connect(&probe, &CodexRequest::progress, this, &ImportQueue::progress, Qt::DirectConnection);
        const auto error = probe.probe();
        emit result(error.isEmpty(), error.isEmpty() ? tr("Connected. Both labels and panel boundaries matched.") : error);
        return;
    }
    const PaperStore store(m_root);
    QStringList ids = m_retry;
    int duplicates = 0, removed = 0, failed = 0, saved = 0;
    QString firstError;
    const auto files = collect();
    for (int i = 0; i < files.size() && !isInterruptionRequested(); ++i) {
        emit progress(tr("Copying PDF %1 of %2…").arg(i + 1).arg(files.size()));
        QString id;
        bool duplicate = false;
        const auto error = store.enqueue(files.at(i), id, duplicate);
        if (!error.isEmpty()) {
            if (firstError.isEmpty())
                firstError = QFileInfo(files.at(i)).fileName() + " — " + error;
            ++failed;
        } else if (duplicate) {
            ++duplicates;
        } else {
            ids << id;
            m_approved.insert(id);
        }
    }
    ids.removeDuplicates();
    const int configured = qBound(CodexSettings::MinReviewers, m_settings.reviewers, CodexSettings::MaxReviewers);
    int limit = configured;
    QMutex publication;
    QEventLoop loop;
    QMap<int, QString> active;
    int next = 0;
    const auto report = [&] {
        QStringList lines;
        lines << tr("%1 of %2 processed · %3 active").arg(next - active.size() - removed)
                         .arg(ids.size() - removed).arg(active.size());
        if (limit < configured)
            lines.first() += tr(" · Codex limit reached, reduced to %1 at a time").arg(limit);
        for (auto it = active.cbegin(); it != active.cend(); ++it)
            lines << tr("Reviewer %1 · %2").arg(it.key()).arg(it.value());
        emit progress(lines.join('\n'));
    };
    const auto finish = [&](const QString &path, QJsonObject job, const QString &error) {
        if (isInterruptionRequested()) {
            job.insert("status", m_cancel ? "Cancelled" : "Paused");
        } else {
            job.insert("status", "Failed");
            job.insert("message", error);
            if (firstError.isEmpty())
                firstError = job.value("name").toString() + " — " + error;
            ++failed;
        }
        PaperStore::write(path, job);
    };
    // All scheduling and reply-cache changes run on this queue thread. The
    // event loop delivers progress, stop requests and out-of-order completions.
    while (next < ids.size() || !active.isEmpty()) {
        if (!active.isEmpty() && (active.size() >= limit || next == ids.size() || isInterruptionRequested())) {
            loop.exec();
            continue;
        }
        const auto id = ids.at(next++);
        QMutexLocker dispatch(&m_jobs);
        const auto dir = store.job(id);
        const auto path = dir + "/job.json";
        auto job = store.pendingJob(id);
        if (job.isEmpty())
            continue;
        if (job.value("status") == "Skipped") {
            ++removed;
            continue;
        }
        if (isInterruptionRequested()) {
            finish(path, job, {});
            continue;
        }
        job.insert("status", "Running");
        const bool approved = m_approved.contains(id);
        if (approved && !QFileInfo::exists(dir + "/reply.json") && !m_unsaved.contains(dir))
            job.insert("promptRevision", 2);
        job.remove("message");
        if (!PaperStore::write(path, job)) {
            finish(path, job, tr("Unable to save job progress. Check the library."));
            continue;
        }
        int slot = 1;
        while (active.contains(slot))
            ++slot;
        const auto name = job.value("name").toString().simplified();
        active.insert(slot, name + tr(" · Preparing PDF…"));
        auto *reviewer = new PaperReviewer(m_root, id, m_settings, approved, m_unsaved.take(dir), publication);
        m_reviewers.insert(id, reviewer);
        connect(this, &ImportQueue::interruptReviewers, reviewer, &QThread::requestInterruption);
        connect(reviewer, &PaperReviewer::progress, &loop, [&, slot, name](const QString &step) {
            active[slot] = name + " · " + step;
            report();
        });
        connect(reviewer, &QThread::finished, &loop, [&, slot, reviewer, dir, id, path, job] {
            reviewer->wait();
            active.remove(slot);
            if (!reviewer->unsaved().isEmpty())
                m_unsaved.insert(dir, reviewer->unsaved());
            const bool publishedPaper = reviewer->error().isEmpty();
            QMutexLocker completion(&m_jobs);
            m_reviewers.remove(id);
            if (publishedPaper) {
                ++saved;
            } else if (store.pendingJob(id).value("status") == "Skipped") {
                ++removed;
            } else {
                if (reviewer->limited() && limit > CodexSettings::MinReviewers)
                    --limit;
                finish(path, job, reviewer->error());
            }
            completion.unlock();
            delete reviewer;
            if (publishedPaper)
                emit published(m_root, id);
            emit jobsChanged();
            report();
            loop.quit();
        });
        reviewer->start();
        if (isInterruptionRequested())
            reviewer->requestInterruption();
        dispatch.unlock();
        report();
        emit jobsChanged();
    }
    QStringList summary;
    if (isInterruptionRequested())
        summary << (m_cancel ? tr("Cancelled") : tr("Paused"));
    if (limit < configured)
        summary << tr("Reduced to %1 at a time after a Codex limit").arg(limit);
    if (saved)
        summary << tr("%1 saved").arg(saved);
    if (removed)
        summary << tr("%1 removed from queue").arg(removed);
    if (duplicates)
        summary << tr("%1 already stored").arg(duplicates);
    if (failed)
        summary << tr("%1 failed").arg(failed);
    if (summary.isEmpty())
        summary << tr("No PDFs found outside this library");
    emit result(!failed && firstError.isEmpty() && !isInterruptionRequested(),
                summary.join(" · ") + (firstError.isEmpty() ? QString() : "\n" + firstError));
}
