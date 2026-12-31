#include "authordialog.h"
#include "model/library/gallerylibrary.h"
#include "view/gallerystyle.h"
#include "view/papers/pdfviewer.h"

#include <QBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>

/*!
    \class AuthorDialog
    \brief Browses publications by author independently of the gallery filters.

    Readers can open the selected paper or return to the gallery with all
    techniques by the chosen author.
*/

AuthorDialog::AuthorDialog(const GalleryLibrary &library, const QString &id, QWidget *parent)
    : QDialog(parent), m_library(library), m_index(library.authorIndex())
{
    setWindowTitle(tr("Authors"));
    resize(940, 600);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(16);
    auto *columns = new QHBoxLayout;
    columns->setSpacing(20);
    layout->addLayout(columns, 1);
    auto *directory = new QVBoxLayout;
    columns->addLayout(directory, 2);
    directory->addWidget(GalleryStyle::label(tr("Authors"), "heading"));
    m_search = new QLineEdit;
    m_search->setObjectName("authorSearch");
    m_search->setPlaceholderText(tr("Search by name…"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(GalleryStyle::icon("search"), QLineEdit::LeadingPosition);
    directory->addWidget(m_search);
    m_names = new QTableWidget(0, 2);
    m_names->setObjectName("authors");
    m_names->setHorizontalHeaderLabels({tr("Author"), tr("Papers")});
    m_names->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_names->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_names->verticalHeader()->hide();
    m_names->verticalHeader()->setDefaultSectionSize(34);
    m_names->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_names->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_names->setSelectionMode(QAbstractItemView::SingleSelection);
    m_names->setShowGrid(false);
    m_names->setWordWrap(false);
    directory->addWidget(m_names, 1);

    auto *details = new QVBoxLayout;
    columns->addLayout(details, 3);
    details->addWidget(GalleryStyle::label(tr("ALL PUBLICATIONS"), "section"));
    m_heading = GalleryStyle::label({}, "title");
    details->addWidget(m_heading);
    m_counts = GalleryStyle::label({}, "muted");
    details->addWidget(m_counts);
    m_papers = new QListWidget;
    m_papers->setObjectName("authorPapers");
    m_papers->setAccessibleName(tr("Papers by selected author"));
    m_papers->setWordWrap(true);
    m_papers->setTextElideMode(Qt::ElideNone);
    m_papers->setResizeMode(QListView::Adjust);
    m_papers->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_papers->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    details->addWidget(m_papers, 1);

    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto *close = GalleryStyle::button(tr("Close"), "quiet");
    actions->addWidget(close);
    actions->addStretch();
    m_open = GalleryStyle::button(tr("Open PDF"), "secondary");
    actions->addWidget(m_open);
    m_show = GalleryStyle::button(tr("Show techniques"), "primary");
    m_show->setToolTip(tr("Replace the gallery search and filters with this author"));
    actions->addWidget(m_show);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_show, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_search, &QLineEdit::textChanged, this, [this] { showNames(selectedAuthor()); });
    connect(m_names, &QTableWidget::currentCellChanged, this, &AuthorDialog::showPapers);
    connect(m_papers, &QListWidget::currentRowChanged, this, [this] {
        m_open->setEnabled(!selectedPdf().isEmpty());
    });
    connect(m_open, &QPushButton::clicked, this, [this] { PdfViewer::showPage(this, selectedPdf(), 1); });
    connect(m_papers, &QListWidget::itemActivated, m_open, &QPushButton::click);
    showNames(id);
    m_search->setFocus();
}

void AuthorDialog::reload()
{
    m_index = m_library.authorIndex();
    showNames(selectedAuthor());
}

QString AuthorDialog::selectedAuthor() const
{
    const auto *item = m_names->item(m_names->currentRow(), 0);
    return item ? item->data(Qt::UserRole).toString() : QString{};
}

void AuthorDialog::showNames(const QString &preferred)
{
    const QSignalBlocker guard(m_names);
    const auto search = AuthorIndex::id(m_search->text());
    const auto ids = m_index.ids().filter(search);
    m_names->setRowCount(ids.size());
    int selected = 0;
    for (int row = 0; row < ids.size(); ++row) {
        const auto &id = ids.at(row);
        auto *name = new QTableWidgetItem(m_index.label(id));
        name->setData(Qt::UserRole, id);
        m_names->setItem(row, 0, name);
        auto *count = new QTableWidgetItem(QString::number(m_index.papers(id).size()));
        count->setTextAlignment(Qt::AlignCenter);
        m_names->setItem(row, 1, count);
        if (id == preferred)
            selected = row;
    }
    if (m_names->rowCount())
        m_names->setCurrentCell(selected, 0);
    showPapers();
}

void AuthorDialog::showPapers()
{
    const auto id = selectedAuthor();
    const auto works = m_index.papers(id);
    const auto *previous = m_papers->currentItem();
    const auto preferred = previous ? previous->data(Qt::UserRole).toString() : QString{};
    m_papers->clear();
    m_open->setEnabled(false);
    m_show->setEnabled(false);
    if (works.isEmpty()) {
        m_heading->setText(m_index.ids().isEmpty() ? tr("No published papers yet") : tr("No matching authors"));
        m_counts->clear();
        return;
    }
    int total = 0, selected = 0;
    const auto techniques = [](int count) {
        return count == 1 ? tr("1 technique") : tr("%1 techniques").arg(count);
    };
    for (const auto &paper : works) {
        const int count = paper.value("techniques").toInt();
        total += count;
        QStringList metadata{paper.value("year").toVariant().toString(), paper.value("venue").toString(),
                             techniques(count)};
        metadata.removeAll({});
        QStringList lines{paper.value("title").toString(tr("Untitled paper")),
                          paper.value("authors").toVariant().toStringList().join(", "), metadata.join("  ·  ")};
        lines.removeAll({});
        auto *item = new QListWidgetItem(lines.join('\n'), m_papers);
        item->setData(Qt::UserRole, paper.value("paperId").toString());
        if (item->data(Qt::UserRole).toString() == preferred)
            selected = m_papers->count() - 1;
    }
    m_heading->setText(id == "@unknown" ? tr("Unknown author") : m_index.label(id));
    const auto papers = works.size() == 1 ? tr("1 paper") : tr("%1 papers").arg(works.size());
    m_counts->setText(papers + "  ·  " + techniques(total));
    m_papers->setCurrentRow(selected);
    m_show->setEnabled(total > 0);
}

QString AuthorDialog::selectedPdf() const
{
    const auto *item = m_papers->currentItem();
    return item ? m_library.sourcePdf(item->data(Qt::UserRole).toString()) : QString{};
}
