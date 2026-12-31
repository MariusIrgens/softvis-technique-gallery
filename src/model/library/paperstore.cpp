#include "paperstore.h"
#include "model/schema/extractioncontract.h"
#include "model/schema/vocabularygrowth.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPdfDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QThread>

/*!
    \class PaperStore
    \brief Keeps uncommitted PDF jobs separate from visible gallery records.

    Both directories use the copied document's digest as the permanent paper ID.
*/

PaperStore::PaperStore(const QString &root)
    : m_root(root)
{
}

QJsonObject PaperStore::read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject{};
}

bool PaperStore::write(const QString &path, const QJsonObject &record)
{
    QSaveFile file(path);
    const auto data = QJsonDocument(record).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

bool PaperStore::saveAutomatic(const QString &path, const QJsonObject &before, const QJsonObject &after)
{
    if (QFileInfo(path).isSymLink() || read(path) != before)
        return false;
    if (before == after)
        return true;
    const auto backup = path + ".before-automatic";
    if (QFileInfo(backup).isSymLink() || (QFileInfo::exists(backup) ? read(backup).isEmpty() : !write(backup, before)))
        return false;
    return read(path) == before && write(path, after);
}

QString PaperStore::job(const QString &id) const
{
    static const QRegularExpression key("\\A[0-9a-f]{64}\\z");
    const auto folder = m_root + "/jobs/" + id;
    if (m_root.isEmpty() || !key.match(id).hasMatch() || QFileInfo(m_root + "/jobs").isSymLink()
            || QFileInfo(folder).isSymLink())
        return {};
    return folder;
}

QJsonObject PaperStore::pendingJob(const QString &id) const
{
    const auto dir = job(id);
    if (dir.isEmpty() || QFileInfo(dir + "/job.json").isSymLink()
            || QFileInfo::exists(m_root + "/papers/" + id))
        return {};
    return read(dir + "/job.json");
}

bool PaperStore::setSkipped(const QString &id, bool skipped) const
{
    const auto dir = job(id);
    auto record = pendingJob(id);
    const auto status = record.value("status").toString();
    if (dir.isEmpty() || status.isEmpty() || (status == "Skipped") == skipped)
        return false;
    if (skipped) {
        record.insert("previousStatus", status == "Running" ? QString("Paused") : status);
        record.insert("status", "Skipped");
    } else {
        record.insert("status", record.take("previousStatus").toString("Paused"));
    }
    return write(dir + "/job.json", record);
}

QList<QJsonObject> PaperStore::records(bool includeSkipped) const
{
    QList<QJsonObject> result;
    if (m_root.isEmpty())
        return result;
    for (const bool pending : {true, false}) {
        const QDir base(m_root + (pending ? "/jobs" : "/papers"));
        if (QFileInfo(base.path()).isSymLink())
            continue;
        const auto ids = base.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const auto &id : ids) {
            if (id == legacySampleId)
                continue;
            const auto dir = base.filePath(id);
            auto record = pending ? pendingJob(id) : read(dir + "/paper.json");
            if (record.isEmpty() || (pending && !includeSkipped && record.value("status") == "Skipped"))
                continue;
            if (record.value("status") == "Needs review")
                record.insert("status", pending ? "Failed" : "Complete");
            record.insert("pending", pending);
            record.insert("paperId", id);
            record.insert("hasReply", pending && QFileInfo::exists(dir + "/reply.json"));
            const QFileInfo pdf(dir + "/paper.pdf");
            if (!pdf.isSymLink() && pdf.isFile())
                record.insert("localPdf", pdf.filePath());
            else
                record.remove("localPdf");
            result.append(record);
        }
    }
    return result;
}

QStringList PaperStore::pendingIds(const QList<QJsonObject> &records, const QStringList &states)
{
    QStringList ids;
    for (const auto &record : records) {
        if (record.value("pending").toBool() && states.contains(record.value("status").toString()))
            ids.append(record.value("paperId").toString());
    }
    return ids;
}

QString PaperStore::digest(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

QString PaperStore::enqueue(const QString &source, QString &id, bool &duplicate) const
{
    const auto base = m_root + "/jobs";
    if (m_root.isEmpty() || !QFileInfo::exists(m_root + "/library.json") || QFileInfo(base).isSymLink()
            || !QDir(m_root).mkpath("jobs"))
        return "Cannot create the library's jobs directory.";
    QTemporaryDir staging(base + "/.copy-XXXXXX");
    const auto pdf = staging.filePath("paper.pdf");
    if (!staging.isValid() || !QFile::copy(source, pdf))
        return "Cannot copy this file. Check available space and whether the PDF is available locally.";
    id = digest(pdf);
    const auto destination = job(id);
    if (destination.isEmpty())
        return "Cannot verify the copied PDF.";
    duplicate = QFileInfo::exists(m_root + "/papers/" + id) || QFileInfo::exists(destination);
    if (duplicate)
        return {};
    if (!QFile::copy(m_root + "/vocabulary.json", staging.filePath("vocabulary.json"))
            || !write(staging.filePath("job.json"), {{"name", QFileInfo(source).fileName()}, {"status", "Queued"}})
            || !QDir().rename(staging.path(), destination))
        return "Cannot save the queued PDF. Check the library folder.";
    staging.setAutoRemove(false);
    return {};
}

bool PaperStore::intact(const QString &id) const
{
    const auto dir = job(id);
    if (dir.isEmpty() || QFileInfo::exists(m_root + "/papers/" + id))
        return false;
    for (const auto &name : {"paper.pdf", "job.json", "reply.json", "vocabulary.json"}) {
        if (QFileInfo(dir + "/" + name).isSymLink())
            return false;
    }
    return digest(dir + "/paper.pdf") == id;
}

QString PaperStore::publish(const QString &id, QPdfDocument &pdf, QJsonObject record) const
{
    const auto dir = job(id);
    const QString papers = m_root + "/papers";
    const auto definitions = read(m_root + "/vocabulary.json");
    if (!intact(id) || QFileInfo(papers).isSymLink()
            || !VocabularyGrowth::compatible(read(dir + "/vocabulary.json"), definitions))
        return "The stored PDF or vocabulary changed unexpectedly. Reopen the library before retrying.";
    QTemporaryDir draft(papers + "/.publishing-XXXXXX");
    if (!draft.isValid() || !QDir(draft.path()).mkdir("images")
            || !QFile::copy(dir + "/paper.pdf", draft.filePath("paper.pdf")))
        return "Could not stage the paper. Free space and retry saving.";
    auto figures = record.value("figures").toArray();
    int last = -1;
    QImage page;
    for (int i = 0; i < figures.size(); ++i) {
        if (QThread::currentThread()->isInterruptionRequested())
            return "Interrupted while rendering.";
        auto figure = figures.at(i).toObject();
        const int index = figure.value("page").toInt() - 1;
        if (last != index) {
            const auto size = pdf.pagePointSize(index).scaled(3600, 3600, Qt::KeepAspectRatio).toSize();
            page = pdf.render(index, size, {}, QImage::Format_ARGB32, Qt::white);
            if (page.isNull())
                return "Cannot render a source page. Check the stored PDF.";
            last = index;
        }
        const auto region = ExtractionContract::region(figure.value("region"));
        const QRect rect = QRectF(region.x() * page.width(), region.y() * page.height(),
                                  region.width() * page.width(), region.height() * page.height())
                                   .toAlignedRect().intersected(page.rect());
        if (rect.width() < 32 || rect.height() < 32)
            return "A crop is too small. Review the proposed region and retry extraction.";
        const auto relative = QString("images/figure-%1.png").arg(i + 1);
        const auto path = draft.filePath(relative);
        if (!page.copy(rect).save(path) || !QImageReader(path).canRead())
            return "Cannot write a readable crop. Check free space and retry saving.";
        figure.insert("imagePath", "papers/" + id + "/" + relative);
        figures.replace(i, figure);
    }
    record.insert("figures", figures);
    record.insert("paperId", id);
    record.insert("sha256", id);
    const auto jobInfo = read(dir + "/job.json");
    record.insert("promptRevision", jobInfo.value("promptRevision").toInt(1));
    record.insert("extractedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    record.insert("name", jobInfo.value("name"));
    const auto title = record.value("paper").toObject().value("title").toString().simplified();
    auto issues = record.value("reviewIssues").toArray();
    if (!title.isEmpty()) {
        for (const auto &existing : records()) {
            if (existing.value("paper").toObject().value("title").toString().simplified()
                        .compare(title, Qt::CaseInsensitive) == 0) {
                issues.append(QJsonObject{{"reason", "Another PDF has the same title."},
                                          {"page", QJsonValue::Null}});
                break;
            }
        }
    }
    record.insert("reviewIssues", issues);
    record.insert("status", "Complete");
    auto expanded = definitions;
    VocabularyGrowth::apply(expanded, record);
    if (!write(draft.filePath("paper.json"), record) || QThread::currentThread()->isInterruptionRequested())
        return "Could not stage the paper. Retry saving the completed analysis.";
    if (!saveAutomatic(m_root + "/vocabulary.json", definitions, expanded))
        return "Could not save the vocabulary. Check the library and retry saving.";
    if (!QDir().rename(draft.path(), papers + "/" + id))
        return "Could not publish the paper. Retry saving the completed analysis.";
    draft.setAutoRemove(false);
    pdf.close();
    for (const auto &name : {"job.json", "paper.pdf", "vocabulary.json", "reply.json"})
        QFile::remove(dir + "/" + name);
    QDir().rmdir(dir);
    return {};
}
