#include "papersdialog.h"
#include "gallerystyle.h"
#include "model/importqueue.h"
#include "model/paperstore.h"
#include "pdfviewer.h"

#include <QBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>

/*!
    \class PapersDialog
    \brief Shows completed papers, zero results, review issues and pending imports.

    A saved reply allows the researcher to retry publication locally.
*/

PapersDialog::PapersDialog(const QString &root, ImportQueue &queue, const QString &summary, QWidget *parent)
    : QDialog(parent), m_root(root), m_queue(queue)
{
    setWindowTitle(tr("Papers and processing"));
    resize(790, 510);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);
    layout->addWidget(GalleryStyle::label(tr("Papers"), "heading"));
    auto *message = GalleryStyle::label(summary, "muted");
    layout->addWidget(message);
    m_list = new QListWidget;
    m_list->setWordWrap(true);
    layout->addWidget(m_list, 1);
    auto *notes = new QScrollArea;
    notes->setWidgetResizable(true);
    notes->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_detail = GalleryStyle::label({}, "summary");
    m_detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_detail->setMargin(12);
    notes->setWidget(m_detail);
    layout->addWidget(notes, 1);
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    m_view = GalleryStyle::button(tr("Open PDF"));
    m_review = GalleryStyle::button(tr("Review with Codex"));
    m_retry = GalleryStyle::button(tr("Retry"));
    m_resume = GalleryStyle::button(tr("Resume batch"));
    auto *pause = GalleryStyle::button(tr("Pause"));
    auto *cancel = GalleryStyle::button(tr("Cancel import"));
    auto *done = GalleryStyle::button(tr("Done"), "primary");
    for (auto button : {m_view, m_review, m_retry, m_resume, pause, cancel})
        actions->addWidget(button);
    actions->addStretch();
    actions->addWidget(done);
    connect(m_list, &QListWidget::currentRowChanged, this, &PapersDialog::describe);
    connect(m_review, &QPushButton::clicked, this, [this] {
        m_reviewId = selectedPaperId();
        accept();
    });
    connect(m_view, &QPushButton::clicked, this, [this] {
        PdfViewer::showPage(this, m_records.value(m_list->currentRow()).value("localPdf").toString(), 1);
    });
    connect(m_retry, &QPushButton::clicked, this, [this] {
        m_ids << m_records.value(m_list->currentRow()).value("paperId").toString();
        accept();
    });
    connect(m_resume, &QPushButton::clicked, this, [this] {
        for (const auto &record : std::as_const(m_records)) {
            const auto state = record.value("status").toString();
            if (record.value("pending").toBool() && (state == "Queued" || state == "Paused" || state == "Running"))
                m_ids << record.value("paperId").toString();
        }
        accept();
    });
    connect(pause, &QPushButton::clicked, this, [this] { m_queue.stop(false); });
    connect(cancel, &QPushButton::clicked, this, [this] { m_queue.stop(true); });
    connect(done, &QPushButton::clicked, this, &QDialog::reject);
    connect(&queue, &ImportQueue::progress, this, [this, message](const QString &step) {
        message->setText(step);
        if (step.startsWith(tr("Paper ")))
            refresh();
    });
    connect(&queue, &ImportQueue::result, this, [message](bool, const QString &text) { message->setText(text); });
    const auto update = [this, pause, cancel] {
        pause->setVisible(m_queue.isRunning());
        cancel->setVisible(m_queue.isRunning());
        refresh();
    };
    connect(&queue, &QThread::finished, this, update);
    update();
}

QString PapersDialog::selectedPaperId() const
{
    return m_records.value(m_list->currentRow()).value("paperId").toString();
}

QString PapersDialog::reviewPaperId() const
{
    return m_reviewId;
}

QStringList PapersDialog::retryIds() const
{
    return m_ids;
}

void PapersDialog::refresh()
{
    const auto selected = m_records.value(m_list->currentRow()).value("paperId");
    m_list->clear();
    m_records = PaperStore(m_root).records();
    bool resumable = false;
    int row = 0;
    for (const auto &record : std::as_const(m_records)) {
        if (record.value("paperId") == selected)
            row = m_list->count();
        const auto title = record.value("paper").toObject().value("title").toString(record.value("name").toString());
        auto status = record.value("status").toString(tr("Sample"));
        if (record.value("pending").toBool()) {
            if (status == "Running" && !m_queue.isRunning())
                status = tr("Paused");
            resumable |= status == "Queued" || status == "Paused";
        } else {
            const auto count = record.value("techniques").toArray().size();
            status += count == 1 ? tr("   ·   1 technique") : tr("   ·   %1 techniques").arg(count);
        }
        m_list->addItem(title + "\n" + status);
    }
    m_resume->setVisible(!m_queue.isRunning() && resumable);
    m_list->setCurrentRow(row);
    describe();
}

void PapersDialog::describe()
{
    const auto record = m_records.value(m_list->currentRow());
    m_view->setEnabled(record.contains("localPdf"));
    m_review->setVisible(!record.isEmpty() && !record.value("pending").toBool());
    m_retry->setVisible(!m_queue.isRunning() && record.value("pending").toBool());
    m_retry->setText(record.value("hasReply").toBool() ? tr("Retry save") : tr("Retry extraction"));
    QStringList details;
    for (const auto &key : {"message", "noTechniqueReason"}) {
        if (!record.value(key).toString().isEmpty())
            details << record.value(key).toString();
    }
    for (const auto &key : {"reviewIssues", "proposals"}) {
        for (const auto &item : record.value(key).toArray()) {
            const auto issue = item.toObject();
            QString line;
            if (issue.value("page").isDouble())
                line += tr("Page %1 · ").arg(issue.value("page").toInt());
            if (issue.contains("label"))
                line += issue.value("label").toString() + " — ";
            details << line + issue.value("reason").toString();
        }
    }
    if (m_records.isEmpty())
        details << tr("Import a PDF to get started.");
    if (details.isEmpty())
        details << tr("No review issues for this paper.");
    m_detail->setText(details.join("\n\n"));
}
