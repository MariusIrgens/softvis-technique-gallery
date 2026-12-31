#include "paperreviewer.h"
#include "codexrequest.h"
#include "model/library/paperstore.h"
#include "model/schema/extractioncontract.h"
#include "model/schema/vocabulary.h"
#include "model/schema/vocabularygrowth.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QMutex>
#include <QPdfDocument>

/*!
    \class PaperReviewer
    \brief Extracts a single paper in an isolated workspace.

    Each reviewer owns its PDF and job files. Publication takes the batch's
    shared lock so each vocabulary merge sees the preceding commit.
*/

PaperReviewer::PaperReviewer(const QString &root, const QString &id, const CodexSettings &settings,
                             bool approved, const QJsonObject &unsaved, QMutex &publication)
    : m_root(root), m_id(id), m_settings(settings), m_approved(approved), m_unsaved(unsaved),
      m_publication(publication)
{
}

QString PaperReviewer::error() const
{
    return m_error;
}

QJsonObject PaperReviewer::unsaved() const
{
    return m_unsaved;
}

bool PaperReviewer::limited() const
{
    return m_limited;
}

bool PaperReviewer::skip()
{
    QMutexLocker guard(&m_gate);
    if (m_publishing || !PaperStore(m_root).setSkipped(m_id, true))
        return false;
    requestInterruption();
    return true;
}

void PaperReviewer::run()
{
    m_error = process(PaperStore(m_root));
}

QString PaperReviewer::process(const PaperStore &store)
{
    const auto dir = store.job(m_id);
    if (!store.intact(m_id))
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
    auto reply = cached ? PaperStore::read(path) : m_unsaved;
    const bool fresh = !cached && reply.isEmpty();
    if (fresh && !m_approved)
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
        m_unsaved = reply;
        return tr("Cannot store the completed reply. Free space and retry before closing.");
    }
    m_unsaved = {};
    emit progress(tr("Waiting to save…"));
    QMutexLocker lock(&m_publication);
    {
        // Either skipping wins or publication does. Never hold the UI up while rendering.
        QMutexLocker guard(&m_gate);
        if (isInterruptionRequested())
            return tr("Interrupted.");
        m_publishing = true;
    }
    emit progress(tr("Saving figures from the PDF…"));
    return store.publish(m_id, pdf, reply);
}

QString PaperReviewer::analyze(QPdfDocument &pdf, const Vocabulary &terms, int revision, QJsonObject &reply)
{
    CodexRequest request(m_settings);
    connect(&request, &CodexRequest::progress, this, &PaperReviewer::progress, Qt::DirectConnection);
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
    const auto error = request.analyze(ExtractionContract::prompt(terms, revision, pages), pages.size(), reply);
    m_limited = request.limited();
    return error;
}
