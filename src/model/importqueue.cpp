#include "importqueue.h"
#include "codexrequest.h"
#include "extractioncontract.h"
#include "paperstore.h"
#include "vocabulary.h"
#include "vocabularygrowth.h"

#include <QDir>
#include <QJsonArray>
#include <QPdfDocument>
#include <QSet>

/*!
    \class ImportQueue
    \brief Processes papers one at a time outside the window's event loop.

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
        if (!dir.isEmpty() && !QFileInfo::exists(dir + "/reply.json") && !m_unsaved.contains(dir))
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
    m_probe = true;
    m_settings = settings;
    start();
}

void ImportQueue::stop(bool cancel)
{
    if (isRunning()) {
        m_cancel = cancel;
        requestInterruption();
    }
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
    int skipped = 0, failed = 0, saved = 0;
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
            ++skipped;
        } else {
            ids << id;
            m_approved.insert(id);
        }
    }
    for (int i = 0; i < ids.size(); ++i) {
        const auto id = ids.at(i);
        const auto dir = store.job(id);
        if (dir.isEmpty() || QFileInfo(dir + "/job.json").isSymLink())
            continue;
        const auto path = dir + "/job.json";
        auto job = PaperStore::read(path);
        if (job.isEmpty())
            continue;
        QString error;
        if (!isInterruptionRequested()) {
            emit progress(tr("Paper %1 of %2 · %3").arg(i + 1).arg(ids.size()).arg(job.value("name").toString()));
            job.insert("status", "Running");
            if (m_approved.contains(id) && !QFileInfo::exists(dir + "/reply.json") && !m_unsaved.contains(dir))
                job.insert("promptRevision", 2);
            job.remove("message");
            if (!PaperStore::write(path, job))
                error = tr("Unable to save job progress. Check the library.");
            else
                error = process(store, id);
            if (error.isEmpty()) {
                ++saved;
                emit published(m_root, id);
                continue;
            }
        }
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
    }
    QStringList summary;
    if (isInterruptionRequested())
        summary << (m_cancel ? tr("Cancelled") : tr("Paused"));
    if (saved)
        summary << tr("%1 saved").arg(saved);
    if (skipped)
        summary << tr("%1 already stored").arg(skipped);
    if (failed)
        summary << tr("%1 failed").arg(failed);
    if (summary.isEmpty())
        summary << tr("No PDFs found outside this library");
    emit result(!failed && firstError.isEmpty() && !isInterruptionRequested(),
                summary.join(" · ") + (firstError.isEmpty() ? QString() : "\n" + firstError));
}

QString ImportQueue::process(const PaperStore &store, const QString &id)
{
    const auto dir = store.job(id);
    if (!store.intact(id))
        return tr("Stored copy is missing or changed. Check the job folder.");
    auto vocabulary = PaperStore::read(dir + "/vocabulary.json");
    const auto active = PaperStore::read(m_root + "/vocabulary.json");
    if (!VocabularyGrowth::compatible(vocabulary, active))
        return tr("The queued vocabulary is missing or incompatible with the library.");
    QPdfDocument pdf;
    const auto status = pdf.load(dir + "/paper.pdf");
    if (status == QPdfDocument::Error::IncorrectPassword || status == QPdfDocument::Error::UnsupportedSecurityScheme)
        return tr("Protected PDF. Import an unlocked copy.");
    if (status != QPdfDocument::Error::None || pdf.pageCount() < 1)
        return tr("Unreadable PDF. Check the original and import a readable copy.");

    const auto path = dir + "/reply.json";
    const bool cached = QFileInfo::exists(path);
    auto reply = cached ? PaperStore::read(path) : m_unsaved.value(dir);
    const bool fresh = !cached && reply.isEmpty();
    if (fresh && !m_approved.contains(id))
        return tr("Saved analysis is missing. Choose Retry extraction to send a new request.");
    // Validate saved replies against their original inputs. Only a new request
    // can use terms learned from the preceding papers in this batch.
    if (fresh && vocabulary != active) {
        if (!PaperStore::write(dir + "/vocabulary.json", active))
            return tr("Could not update the queued vocabulary.");
        vocabulary = active;
    }
    Vocabulary terms;
    if (!terms.load(vocabulary))
        return tr("Invalid vocabulary.");
    const int revision = vocabulary.value("revision").toInt();
    if (fresh) {
        const auto error = analyze(pdf, terms, revision, reply);
        if (!error.isEmpty())
            return error;
    }
    if (isInterruptionRequested())
        return tr("Interrupted.");
    const auto invalid = ExtractionContract::validate(reply, pdf.pageCount(), revision, terms);
    if (!invalid.isEmpty())
        return invalid;
    for (const auto &figure : reply.value("figures").toArray()) {
        const auto data = figure.toObject();
        const auto rect = ExtractionContract::region(data.value("region"));
        const auto size = pdf.pagePointSize(data.value("page").toInt() - 1).scaled(3600, 3600, Qt::KeepAspectRatio);
        if (rect.width() * size.width() < 32 || rect.height() * size.height() < 32)
            return tr("The proposed crop for %1 is too small. Retry extraction.").arg(data.value("label").toString());
    }
    if (!cached && !PaperStore::write(path, reply)) {
        m_unsaved.insert(dir, reply);
        return tr("Cannot store the completed reply. Free space and retry before closing.");
    }
    m_unsaved.remove(dir);
    emit progress(tr("Saving figures from the PDF…"));
    return store.publish(id, pdf, reply);
}

QString ImportQueue::analyze(QPdfDocument &pdf, const Vocabulary &terms, int revision, QJsonObject &reply)
{
    CodexRequest request(m_settings);
    connect(&request, &CodexRequest::progress, this, &ImportQueue::progress, Qt::DirectConnection);
    QJsonArray pages;
    for (int i = 0; i < pdf.pageCount(); ++i) {
        if (isInterruptionRequested())
            return tr("Interrupted.");
        emit progress(tr("Preparing page %1 of %2…").arg(i + 1).arg(pdf.pageCount()));
        const auto size = pdf.pagePointSize(i).scaled(1800, 1800, Qt::KeepAspectRatio).toSize();
        const auto image = pdf.render(i, size, {}, QImage::Format_ARGB32, Qt::white);
        if (image.isNull() || !image.save(request.attachment(i + 1)))
            return tr("Could not prepare page %1. Check disk space and the PDF.").arg(i + 1);
        pages.append(QJsonObject{{"page", i + 1}, {"text", pdf.getAllText(i).text()}});
    }
    if (isInterruptionRequested())
        return tr("Interrupted.");
    emit progress(tr("Sending PDF pages to Codex…"));
    return request.analyze(ExtractionContract::prompt(terms, revision, pages), pages.size(), reply);
}
