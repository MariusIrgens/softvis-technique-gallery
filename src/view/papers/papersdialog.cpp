#include "papersdialog.h"
#include "model/imports/importqueue.h"
#include "model/library/paperstore.h"
#include "pdfviewer.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>

/*!
    \class PapersDialog
    \brief Shows completed papers, zero results, extraction notes and pending imports.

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
    auto *header = new QHBoxLayout;
    layout->addLayout(header);
    m_heading = GalleryStyle::label(tr("Papers"), "heading");
    header->addWidget(m_heading, 1);
    m_removed = GalleryStyle::button({});
    m_removed->setObjectName("showRemoved");
    m_removed->setCheckable(true);
    header->addWidget(m_removed);
    m_resume = GalleryStyle::button(tr("Resume batch"));
    m_retryFailed = GalleryStyle::button({});
    m_retryFailed->setObjectName("retryAllFailed");
    m_retryFailed->setToolTip(tr("Retry every failed import in this library. Saved analyses are reused."));
    header->addWidget(m_resume);
    header->addWidget(m_retryFailed);
    auto *message = GalleryStyle::label(summary, "muted");
    message->setAccessibleName(tr("Import progress"));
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
    m_skip = GalleryStyle::button({});
    m_skip->setObjectName("removeFromQueue");
    m_skip->setAutoDefault(false);
    auto *pause = GalleryStyle::button(tr("Pause"));
    auto *cancel = GalleryStyle::button(tr("Cancel import"));
    auto *done = GalleryStyle::button(tr("Done"), "primary");
    for (auto button : {m_view, m_review, m_retry, m_skip, pause, cancel})
        actions->addWidget(button);
    actions->addStretch();
    actions->addWidget(done);
    connect(m_list, &QListWidget::currentRowChanged, this, &PapersDialog::describe);
    connect(m_removed, &QPushButton::clicked, this, &PapersDialog::refresh);
    connect(m_skip, &QPushButton::clicked, this, [this] {
        if (!m_queue.setSkipped(m_root, selectedPaperId(), !m_removed->isChecked())) {
            refresh();
            QMessageBox::warning(this, tr("Cannot update queue"),
                                 tr("The paper may already be saving or complete. Check the library and try again."));
        }
    });
    connect(m_review, &QPushButton::clicked, this, [this] {
        m_reviewId = selectedPaperId();
        accept();
    });
    connect(m_view, &QPushButton::clicked, this, [this] {
        PdfViewer::showPage(this, m_records.value(m_list->currentRow()).value("localPdf").toString(), 1);
    });
    connect(m_retry, &QPushButton::clicked, this, [this] {
        m_ids = {selectedPaperId()};
        accept();
    });
    connect(m_retryFailed, &QPushButton::clicked, this, [this] {
        m_ids = m_failedIds;
        accept();
    });
    connect(m_resume, &QPushButton::clicked, this, [this] {
        m_ids = m_resumeIds;
        accept();
    });
    connect(pause, &QPushButton::clicked, this, [this] { m_queue.stop(false); });
    connect(cancel, &QPushButton::clicked, this, [this] { m_queue.stop(true); });
    connect(done, &QPushButton::clicked, this, &QDialog::reject);
    connect(&queue, &ImportQueue::progress, message, &QLabel::setText);
    connect(&queue, &ImportQueue::jobsChanged, this, &PapersDialog::refresh);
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
    const auto selected = selectedPaperId();
    const auto oldRow = m_list->currentRow();
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    m_records.clear();
    QList<QJsonObject> removed;
    for (const auto &record : PaperStore(m_root).records(true)) {
        if (record.value("pending").toBool() && record.value("status") == "Skipped")
            removed.append(record);
        else
            m_records.append(record);
    }
    if (removed.isEmpty())
        m_removed->setChecked(false);
    const bool showingRemoved = m_removed->isChecked();
    m_heading->setText(showingRemoved ? tr("Removed from queue") : tr("Papers"));
    m_removed->setVisible(!removed.isEmpty());
    m_removed->setText(showingRemoved ? tr("Back to papers") : tr("Show removed (%1)").arg(removed.size()));
    if (showingRemoved)
        m_records = removed;
    m_failedIds = PaperStore::pendingIds(m_records, {"Failed"});
    m_resumeIds = PaperStore::pendingIds(m_records, {"Queued", "Paused", "Running"});
    m_retryFailed->setText(tr("Retry all failed (%1)").arg(m_failedIds.size()));
    m_retryFailed->setVisible(!m_queue.isRunning() && !m_failedIds.isEmpty());
    m_resume->setVisible(!m_queue.isRunning() && !m_resumeIds.isEmpty());
    int row = m_records.isEmpty() ? -1 : qBound(0, oldRow, int(m_records.size()) - 1);
    for (const auto &record : std::as_const(m_records)) {
        if (record.value("paperId").toString() == selected)
            row = m_list->count();
        const auto title = record.value("paper").toObject().value("title").toString(record.value("name").toString());
        auto status = record.value("status").toString(tr("Complete"));
        if (showingRemoved) {
            status = tr("Removed from queue");
        } else if (record.value("pending").toBool()) {
            if (status == "Running" && !m_queue.isRunning())
                status = tr("Paused");
        } else {
            const auto count = record.value("techniques").toArray().size();
            status += count == 1 ? tr("   ·   1 technique") : tr("   ·   %1 techniques").arg(count);
        }
        m_list->addItem(title + "\n" + status);
    }
    m_list->setCurrentRow(row);
    describe();
}

void PapersDialog::describe()
{
    const auto record = m_records.value(m_list->currentRow());
    const bool removed = m_removed->isChecked();
    const bool pending = record.value("pending").toBool();
    m_view->setEnabled(record.contains("localPdf"));
    m_review->setVisible(!record.isEmpty() && !pending);
    m_retry->setVisible(!m_queue.isRunning() && pending && !removed);
    m_retry->setText(record.value("hasReply").toBool() ? tr("Retry save") : tr("Retry extraction"));
    m_skip->setVisible(pending);
    m_skip->setEnabled(!removed || !m_queue.isRunning());
    m_skip->setText(removed ? tr("Restore to queue") : tr("Remove from queue"));
    m_skip->setToolTip(removed ? tr("Return this paper to the queue without starting a review.")
                               : tr("Stop reviewing this paper and skip it on future imports. The PDF is kept."));
    QStringList details;
    if (removed) {
        details << tr("This PDF is kept in the library. Folder imports, resume and retries will skip it.");
        if (m_queue.isRunning())
            details << tr("You can restore this paper when the batch finishes.");
    }
    for (const auto &key : {"message", "noTechniqueReason"}) {
        if (!record.value(key).toString().isEmpty())
            details << record.value(key).toString();
    }
    for (const auto &item : record.value("reviewIssues").toArray()) {
        const auto issue = item.toObject();
        QString line;
        if (issue.value("page").isDouble())
            line += tr("Page %1 · ").arg(issue.value("page").toInt());
        details << line + issue.value("reason").toString();
    }
    if (m_records.isEmpty())
        details << tr("Import a PDF to get started.");
    if (details.isEmpty())
        details << tr("No extraction notes.");
    m_detail->setText(details.join("\n\n"));
}
