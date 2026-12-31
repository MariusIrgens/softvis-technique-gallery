#include "galleryview.h"
#include "carddelegate.h"
#include "model/library/gallerylibrary.h"
#include "model/library/tagexplorer.h"
#include "tagmatrix.h"
#include "tagsidebar.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QComboBox>
#include <QDir>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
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
    header->setContentsMargins(20, 12, 20, 10);
    header->setSpacing(8);
    m_tags = GalleryStyle::button(tr("Tags"), "mode");
    m_tags->setCheckable(true);
    m_tags->setToolTip(tr("Show or hide tag filters"));
    header->addWidget(m_tags);
    m_compare = GalleryStyle::button(tr("Matrix"), "mode");
    m_compare->setCheckable(true);
    m_compare->setToolTip(tr("Compare two tag categories"));
    header->addWidget(m_compare);
    m_unit = new QComboBox;
    m_unit->setObjectName("countBy");
    m_unit->setAccessibleName(tr("Count by"));
    m_unit->addItems({tr("By technique"), tr("By paper")});
    m_unit->setToolTip(tr("Count techniques or distinct papers in the sidebar and matrix"));
    header->addWidget(m_unit);
    m_count = GalleryStyle::label({}, "count");
    m_count->setWordWrap(false);
    header->addWidget(m_count, 0, Qt::AlignVCenter);
    header->addStretch();
    m_authors = GalleryStyle::button(tr("Authors"), "quiet");
    m_authors->setToolTip(tr("Browse all published papers by author"));
    connect(m_authors, &QPushButton::clicked, this, &GalleryView::authorsRequested);
    header->addWidget(m_authors);
    m_papers = GalleryStyle::button(tr("Papers"), "quiet");
    connect(m_papers, &QPushButton::clicked, this, &GalleryView::papersRequested);
    header->addWidget(m_papers);
    m_sizeLabel = GalleryStyle::label(tr("Card size"), "muted");
    header->addWidget(m_sizeLabel);
    m_size = new QSlider(Qt::Horizontal);
    m_size->setObjectName("cardSize");
    m_size->setAccessibleName(tr("Card size"));
    m_size->setToolTip(tr("Card size"));
    m_size->setMinimumWidth(64);
    m_size->setMaximumWidth(116);
    m_size->setRange(0, 3);
    m_size->setValue(3);
    header->addWidget(m_size);
    column->addLayout(header);

    auto *filters = new QHBoxLayout;
    filters->setContentsMargins(20, 0, 20, 0);
    m_chips = new QScrollArea;
    m_chips->setFixedHeight(42);
    m_chips->setObjectName("activeFilters");
    m_chips->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    filters->addWidget(m_chips, 1);
    m_clear = GalleryStyle::button(tr("Clear filters"), "quiet");
    filters->addWidget(m_clear);
    column->addLayout(filters);
    connect(m_clear, &QPushButton::clicked, this, [this] { filterTag({}, {}); });
    m_sidebar = new TagSidebar;
    m_matrix = new TagMatrix;
    auto *grid = new QHBoxLayout;
    grid->setContentsMargins(16, 0, 16, 12);
    grid->setSpacing(12);
    grid->addWidget(m_sidebar);
    grid->addWidget(m_matrix, 1);
    column->addLayout(grid, 1);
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
    grid->addWidget(m_cards);
    grid->setStretchFactor(m_cards, 1);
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
    grid->addWidget(m_empty, 1);
    connect(m_tags, &QPushButton::toggled, this, [this] { refresh(-2); });
    connect(m_compare, &QPushButton::toggled, this, [this](bool matrix) {
        m_sizeLabel->setVisible(!matrix && width() >= 900);
        m_size->setVisible(!matrix);
        refresh(-2);
    });
    connect(m_unit, &QComboBox::currentIndexChanged, this, [this] { refresh(-2); });
    connect(m_sidebar, &TagSidebar::expanded, this, [this] {
        const TagExplorer explorer(m_library, m_filters, m_query->text());
        const bool papers = m_unit->currentIndex() == 1;
        m_sidebar->display(explorer.overview({}, papers), papers);
    });
    connect(m_sidebar, &TagSidebar::toggled, this, [this](const QString &key, const QString &id, bool exclude) {
        TagExplorer::toggle(m_filters, key, id, exclude);
        refresh(-1);
    });
    connect(m_matrix, &TagMatrix::axesChanged, this, [this] {
        m_matrix->display(TagExplorer(m_library, m_filters, m_query->text()), m_unit->currentIndex() == 1);
    });
    connect(m_matrix, &TagMatrix::chosen, this, [this](const QString &row, const QString &column) {
        TagExplorer::narrow(m_filters, m_matrix->rowKey(), row);
        TagExplorer::narrow(m_filters, m_matrix->columnKey(), column);
        m_compare->setChecked(false);
        m_cards->scrollToTop();
    });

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
        } else if (!m_library.folder().isEmpty()) {
            emit importRequested(false);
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
    m_filters = {};
    m_matrix->reset(TagExplorer(m_library));
    m_compare->setChecked(false);
    m_tags->setChecked(m_library.count() > 1);
    m_papers->setEnabled(!path.isEmpty());
    m_authors->setEnabled(!path.isEmpty());
    setBusy(false);
    m_query->setEnabled(m_library.count() > 0);
    m_query->clear();
    m_size->setValue(m_library.count() > 1 ? 2 : 3);
    refresh(-1);
}

void GalleryView::refresh(int row)
{
    const TagExplorer explorer(m_library, m_filters, m_query->text());
    const int position = row == -1 ? 0 : m_cards->verticalScrollBar()->value();
    if (row == -2)
        row = currentRow();
    m_cards->clear();
    m_results = explorer.rows();
    for (int i : std::as_const(m_results)) {
        auto *item = new QListWidgetItem(m_library.technique(i).value("name").toString(), m_cards);
        item->setData(Qt::UserRole, i);
        if (i == row)
            m_cards->setCurrentItem(item);
    }
    showTags(explorer);
    m_size->setEnabled(!m_results.isEmpty());
    m_cards->setVisible(!m_results.isEmpty() && !m_compare->isChecked());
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
            m_action->setText(tr("Import PDFs…"));
        }
    }
    layoutCards();
    m_cards->doItemsLayout();
    m_cards->verticalScrollBar()->setValue(position);
}

void GalleryView::showTags(const TagExplorer &explorer)
{
    const bool papers = m_unit->currentIndex() == 1;
    const int count = explorer.totals().value("papers").toInt();
    const auto techniques = m_results.size() == 1 ? tr("1 technique") : tr("%1 techniques").arg(m_results.size());
    const auto publications = count == 1 ? tr("1 paper") : tr("%1 papers").arg(count);
    m_count->setText(techniques + " · " + publications);
    m_tags->setEnabled(m_library.count() > 0);
    m_compare->setEnabled(m_library.count() > 0);
    m_sidebar->setVisible(m_tags->isChecked());
    m_matrix->setVisible(m_compare->isChecked() && !m_results.isEmpty());
    if (!m_sidebar->isHidden())
        m_sidebar->display(explorer.overview({}, papers), papers);
    if (!m_matrix->isHidden())
        m_matrix->display(explorer, papers);
    showFilters(explorer);
}

void GalleryView::showFilters(const TagExplorer &explorer)
{
    if (auto *previous = m_chips->takeWidget())
        previous->deleteLater();
    auto *strip = new QWidget;
    auto *layout = new QHBoxLayout(strip);
    layout->setContentsMargins(0, 0, 0, 0);
    for (const QString field : {"include", "exclude"}) {
        const auto terms = m_filters.value(field).toObject();
        for (auto it = terms.begin(); it != terms.end(); ++it) {
            const auto key = it.key();
            for (const auto &value : it.value().toArray()) {
                const bool exclude = field == "exclude";
                const auto id = value.toString();
                const auto term = explorer.term(key, id);
                const bool qualify = key == "author" || id == "@unknown" || id == "none";
                const auto text = (exclude ? tr("Exclude ") : QString())
                                  + (qualify ? explorer.label(key) + " · " : "") + term;
                auto *remove = GalleryStyle::button(fontMetrics().elidedText(text, Qt::ElideMiddle, 240)
                                                   .replace("&", "&&") + "   ×", exclude ? "negativeChip" : "chip");
                remove->setToolTip(tr("Remove filter · %1 · %2").arg(explorer.label(key), term));
                layout->addWidget(remove);
                connect(remove, &QPushButton::clicked, this, [this, key, id, exclude] {
                    TagExplorer::toggle(m_filters, key, id, exclude);
                    refresh(-1);
                });
            }
        }
    }
    m_chips->setWidget(strip);
    strip->ensurePolished();
    strip->setFixedSize(layout->sizeHint());
    m_chips->setVisible(layout->count() > 0);
    m_clear->setVisible(layout->count() > 0);
}

int GalleryView::currentRow() const
{
    auto *item = m_cards->currentItem();
    return item && item->isSelected() ? item->data(Qt::UserRole).toInt() : -1;
}

QJsonObject GalleryView::filterState() const
{
    auto state = m_filters;
    state.insert("hasSearch", !m_query->text().isEmpty());
    state.insert("countBy", m_unit->currentIndex() ? "papers" : "techniques");
    if (m_compare->isChecked()) {
        state.insert("rowCategory", m_matrix->rowKey());
        state.insert("columnCategory", m_matrix->columnKey());
    }
    return state;
}

QList<int> GalleryView::results() const
{
    return m_results;
}

void GalleryView::filterTag(const QString &category, const QString &id)
{
    if (id.isEmpty())
        m_filters = {};
    else {
        if (m_filters.value("exclude").toObject().value(category).toArray().contains(id))
            TagExplorer::toggle(m_filters, category, id, true);
        TagExplorer::narrow(m_filters, category, id);
        m_compare->setChecked(false);
    }
    refresh(-1);
}

void GalleryView::showAuthor(const QString &id)
{
    const QSignalBlocker guard(m_query);
    m_query->clear();
    m_filters = {};
    filterTag("author", id);
}

void GalleryView::appendResults()
{
    if (m_library.count())
        m_action->setEnabled(true);
    m_query->setEnabled(m_library.count() > 0);
    refresh(m_cards->currentItem() ? m_cards->currentItem()->data(Qt::UserRole).toInt() : -2);
}

void GalleryView::setBusy(bool busy)
{
    m_import->setEnabled(!busy && !m_library.folder().isEmpty());
    m_action->setEnabled(!busy || m_library.count() > 0);
    m_papers->setText(busy ? tr("Processing…") : tr("Papers"));
}

void GalleryView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_sizeLabel->setVisible(!m_compare->isChecked() && width() >= 900);
    layoutCards();
}

void GalleryView::layoutCards()
{
    constexpr int minimumCardWidth = 237;
    const int available = qMax(minimumCardWidth, width() - 50 - (m_sidebar->isHidden() ? 0 : 300));
    const int columns = qMin(4 - m_size->value(), available / minimumCardWidth);
    const int w = available / columns;
    const int h = w >= CardDelegate::wideCardWidth
            ? qBound(410, height() - 188, qMin(720, int(w * 0.6)))
            : qMin(530, int(w * 0.83) + 98);
    m_cards->setGridSize(QSize(w, h));
    for (int i = 0; i < m_cards->count(); ++i)
        m_cards->item(i)->setSizeHint(QSize(w, h));
}
