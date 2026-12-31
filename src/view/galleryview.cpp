#include "galleryview.h"
#include "carddelegate.h"
#include "gallerystyle.h"
#include "model/gallerylibrary.h"

#include <QBoxLayout>
#include <QDir>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QSlider>

/*!
    \class GalleryView
    \brief Displays the visible techniques at the chosen preview size.

    The gallery stays alive while the researcher inspects a figure.
*/

GalleryView::GalleryView(const GalleryLibrary &library, QMenu *fileMenu, QWidget *parent)
    : QWidget(parent), m_library(library)
{
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *bar = new QFrame;
    bar->setObjectName("bar");
    auto *tools = new QHBoxLayout(bar);
    tools->setContentsMargins(32, 17, 32, 17);
    tools->setSpacing(12);
    auto *mark = new QLabel;
    mark->setPixmap(GalleryStyle::icon("grid").pixmap(28, 28));
    tools->addWidget(mark);
    auto *brand = GalleryStyle::label(tr("Technique Gallery"), "brand");
    brand->setWordWrap(false);
    tools->addWidget(brand);
    tools->addStretch(1);
    m_query = new QLineEdit;
    m_query->setObjectName("search");
    m_query->setPlaceholderText(tr("Search techniques, papers, tags…"));
    m_query->setClearButtonEnabled(true);
    m_query->addAction(GalleryStyle::icon("search"), QLineEdit::LeadingPosition);
    m_query->setMinimumWidth(235);
    m_query->setMaximumWidth(440);
    tools->addWidget(m_query, 6);
    tools->addStretch(1);
    m_import = GalleryStyle::button(tr("Import"), "primary");
    auto *picker = new QMenu(m_import);
    picker->addAction(tr("PDF files…"), this, [this] { emit importRequested(false); });
    picker->addAction(tr("Folder…"), this, [this] { emit importRequested(true); });
    m_import->setMenu(picker);
    tools->addWidget(m_import);
    m_location = GalleryStyle::button({}, "location");
    m_location->setIcon(GalleryStyle::icon("folder"));
    auto *menu = new QMenu(m_location);
    menu->addActions(fileMenu->actions());
    m_location->setMenu(menu);
    tools->addWidget(m_location);
    column->addWidget(bar);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(38, 24, 38, 14);
    header->setSpacing(12);
    header->addWidget(GalleryStyle::label(tr("Techniques"), "heading"));
    m_count = GalleryStyle::label({}, "count");
    header->addWidget(m_count, 0, Qt::AlignVCenter);
    m_tag = GalleryStyle::button({}, "quiet");
    m_tag->hide();
    connect(m_tag, &QPushButton::clicked, this, [this] { filterTag({}, {}); });
    header->addWidget(m_tag);
    header->addStretch();
    m_papers = GalleryStyle::button(tr("Papers"), "quiet");
    connect(m_papers, &QPushButton::clicked, this, &GalleryView::papersRequested);
    header->addWidget(m_papers);
    header->addWidget(GalleryStyle::label(tr("Card size"), "muted"));
    m_size = new QSlider(Qt::Horizontal);
    m_size->setObjectName("cardSize");
    m_size->setAccessibleName(tr("Card size"));
    m_size->setFixedWidth(116);
    m_size->setRange(0, 3);
    m_size->setValue(3);
    header->addWidget(m_size);
    column->addLayout(header);

    m_cards = new QListWidget;
    m_cards->setObjectName("cards");
    m_cards->setViewMode(QListView::IconMode);
    m_cards->setResizeMode(QListView::Adjust);
    m_cards->setMovement(QListView::Static);
    m_cards->setUniformItemSizes(true);
    m_cards->setMouseTracking(true);
    m_cards->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_cards->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_cards->setItemDelegate(new CardDelegate(library, m_cards));
    m_cards->viewport()->setCursor(Qt::PointingHandCursor);
    auto *grid = new QHBoxLayout;
    grid->setContentsMargins(30, 0, 30, 20);
    grid->addWidget(m_cards);
    column->addLayout(grid, 1);
    m_empty = new QWidget;
    auto *empty = new QVBoxLayout(m_empty);
    empty->addStretch();
    m_message = GalleryStyle::label({}, "title");
    m_message->setAlignment(Qt::AlignCenter);
    empty->addWidget(m_message);
    empty->addSpacing(12);
    m_action = GalleryStyle::button({}, "primary");
    empty->addWidget(m_action, 0, Qt::AlignHCenter);
    empty->addStretch(2);
    column->addWidget(m_empty, 2);

    auto *find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, this, [this] {
        m_query->setFocus();
        m_query->selectAll();
    });
    connect(m_query, &QLineEdit::textChanged, this, [this] { refresh(-1); });
    connect(m_query, &QLineEdit::returnPressed, this, [this] {
        if (!m_results.isEmpty())
            emit requested(m_results.first());
    });
    connect(m_size, &QSlider::valueChanged, this, &GalleryView::layoutCards);
    connect(m_action, &QPushButton::clicked, this, [this] {
        if (m_library.count()) {
            m_query->clear();
            filterTag({}, {});
        } else {
            emit emptyAction();
        }
    });
    const auto show = [this](QListWidgetItem *item) { emit requested(item->data(Qt::UserRole).toInt()); };
    connect(m_cards, &QListWidget::itemClicked, this, show);
    connect(m_cards, &QListWidget::itemActivated, this, show);
}

void GalleryView::reload()
{
    const auto path = m_library.folder();
    const auto name = path.isEmpty() ? tr("Choose library") : QDir(path).dirName();
    const auto shortName = fontMetrics().elidedText(name, Qt::ElideMiddle, 154);
    m_location->setText(QStringLiteral(" %1   ▾").arg(QString(shortName).replace("&", "&&")));
    m_location->setToolTip(path);
    m_category.clear();
    m_term.clear();
    m_tag->hide();
    m_papers->setEnabled(!path.isEmpty());
    setBusy(false);
    m_query->setEnabled(m_library.count() > 0);
    m_query->clear();
    m_size->setValue(m_library.count() > 1 ? 1 : 3);
    refresh(-1);
}

void GalleryView::refresh(int row)
{
    const int position = row == -1 ? 0 : m_cards->verticalScrollBar()->value();
    m_cards->clear();
    m_results.clear();
    for (int i = 0; i < m_library.count(); ++i) {
        if (!m_term.isEmpty() && !m_library.technique(i).value("tags").toObject()
                .value(m_category).toArray().contains(m_term))
            continue;
        if (!m_library.matches(i, m_query->text()))
            continue;
        m_results << i;
        auto *item = new QListWidgetItem(m_library.technique(i).value("name").toString(), m_cards);
        item->setData(Qt::UserRole, i);
        if (i == row)
            m_cards->setCurrentItem(item);
    }
    m_count->setText(QString::number(m_results.size()));
    m_size->setEnabled(!m_results.isEmpty());
    m_cards->setVisible(!m_results.isEmpty());
    m_empty->setVisible(m_results.isEmpty());
    if (m_results.isEmpty()) {
        if (m_library.folder().isEmpty()) {
            m_message->setText(m_library.error());
            m_action->setText(tr("Retry"));
        } else if (m_library.count()) {
            m_message->setText(tr("No matching techniques"));
            m_action->setText(tr("Clear search and filter"));
        } else {
            m_message->setText(tr("Drop PDFs or folders here, or choose Import."));
            m_action->setText(tr("Add sample technique"));
        }
    }
    layoutCards();
    m_cards->doItemsLayout();
    m_cards->verticalScrollBar()->setValue(position);
}

int GalleryView::currentRow() const
{
    auto *item = m_cards->currentItem();
    return item && item->isSelected() ? item->data(Qt::UserRole).toInt() : -1;
}

QJsonObject GalleryView::filterState() const
{
    return {{"category", m_category}, {"termId", m_term}, {"hasSearch", !m_query->text().isEmpty()}};
}

QList<int> GalleryView::results() const
{
    return m_results;
}

void GalleryView::filterTag(const QString &category, const QString &id)
{
    m_category = category;
    m_term = id;
    const auto label = m_library.vocabulary().terms(category).value(id).toString();
    m_tag->setText(fontMetrics().elidedText(label, Qt::ElideRight, 150) + "   ×");
    m_tag->setToolTip(tr("Remove filter · %1").arg(label));
    m_tag->setVisible(!id.isEmpty());
    if (!id.isEmpty())
        m_query->clear();
    refresh(-1);
}

void GalleryView::appendResults()
{
    m_query->setEnabled(m_library.count() > 0);
    refresh(m_cards->currentItem() ? m_cards->currentItem()->data(Qt::UserRole).toInt() : -2);
}

void GalleryView::setBusy(bool busy)
{
    m_import->setEnabled(!busy && !m_library.folder().isEmpty());
    m_papers->setText(busy ? tr("Processing…") : tr("Papers"));
}

void GalleryView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutCards();
}

void GalleryView::layoutCards()
{
    constexpr int minimumCardWidth = 237;
    const int available = qMax(minimumCardWidth, width() - 76);
    m_size->setMinimum(qMax(0, 4 - available / minimumCardWidth));
    const int columns = 4 - m_size->value();
    const int w = available / columns;
    const int h = w >= CardDelegate::wideCardWidth
            ? qBound(410, height() - 188, qMin(720, int(w * 0.6)))
            : qMin(530, int(w * 0.83) + 98);
    m_cards->setGridSize(QSize(w, h));
    for (int i = 0; i < m_cards->count(); ++i)
        m_cards->item(i)->setSizeHint(QSize(w, h));
}
