#include "tagmatrix.h"
#include "model/library/tagexplorer.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>

/*!
    \class TagMatrix
    \brief Compares two categories using a selectable grid of joint counts.

    Color intensity is scaled to the most frequent visible combination.
    Every populated cell leads back to its matching gallery cards.
*/

TagMatrix::TagMatrix()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *axes = new QHBoxLayout;
    layout->addLayout(axes);
    m_rows = new QComboBox;
    m_rows->setObjectName("rowCategory");
    m_rows->setAccessibleName(tr("Row category"));
    m_columns = new QComboBox;
    m_columns->setObjectName("columnCategory");
    m_columns->setAccessibleName(tr("Column category"));
    for (auto *combo : {m_rows, m_columns}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(6);
    }
    auto *swap = GalleryStyle::button("⇄", "quiet");
    swap->setToolTip(tr("Swap rows and columns"));
    swap->setAccessibleName(swap->toolTip());
    axes->addWidget(GalleryStyle::label(tr("Rows"), "muted"));
    axes->addWidget(m_rows, 1);
    axes->addWidget(swap);
    axes->addWidget(GalleryStyle::label(tr("Columns"), "muted"));
    axes->addWidget(m_columns, 1);
    connect(swap, &QPushButton::clicked, this, [this] {
        m_rows->setCurrentIndex(m_columns->currentIndex());
    });
    connect(m_rows, &QComboBox::currentIndexChanged, this, [this] { changeAxis(m_rows, m_columns); });
    connect(m_columns, &QComboBox::currentIndexChanged, this, [this] { changeAxis(m_columns, m_rows); });
    layout->addWidget(GalleryStyle::label(tr("Darker cells have more matches. Choose a count to see the cards."), "muted"));
    m_grid = new QTableWidget;
    m_grid->setObjectName("tagMatrix");
    m_grid->setAccessibleName(tr("Techniques by tag pair"));
    m_grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_grid->verticalHeader()->setDefaultSectionSize(38);
    m_grid->horizontalHeader()->setMinimumSectionSize(84);
    m_grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_grid->horizontalHeader()->setStretchLastSection(true);
    m_grid->verticalHeader()->setMaximumWidth(225);
    m_grid->verticalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_grid->setCornerButtonEnabled(false);
    layout->addWidget(m_grid, 1);
    const auto open = [this](QTableWidgetItem *cell) {
        if (isVisible() && cell && cell->data(Qt::UserRole).isValid())
            emit chosen(cell->data(Qt::UserRole).toString(), cell->data(Qt::UserRole + 1).toString());
    };
    connect(m_grid, &QTableWidget::itemClicked, this, open);
    connect(m_grid, &QTableWidget::itemActivated, this, open);
}

void TagMatrix::reset(const TagExplorer &explorer)
{
    for (auto *combo : {m_rows, m_columns}) {
        const QSignalBlocker guard(combo);
        combo->clear();
        for (const auto &key : TagExplorer::keys())
            combo->addItem(explorer.label(key), key);
        combo->setCurrentIndex(combo->findData(combo == m_rows ? "actionTarget" : "generalization"));
        combo->setProperty("previous", combo->currentIndex());
    }
}

void TagMatrix::changeAxis(QComboBox *edited, QComboBox *other)
{
    if (edited->currentIndex() == other->currentIndex()) {
        const QSignalBlocker guard(other);
        other->setCurrentIndex(edited->property("previous").toInt());
        other->setProperty("previous", other->currentIndex());
    }
    edited->setProperty("previous", edited->currentIndex());
    emit axesChanged();
}

QString TagMatrix::rowKey() const
{
    return m_rows->currentData().toString();
}

QString TagMatrix::columnKey() const
{
    return m_columns->currentData().toString();
}

void TagMatrix::display(const TagExplorer &explorer, bool papers)
{
    const auto result = explorer.matrix(rowKey(), columnKey(), papers);
    m_grid->setAccessibleName(papers ? tr("Distinct papers by tag pair") : tr("Techniques by tag pair"));
    const auto rows = result.value("rows").toArray(), columns = result.value("columns").toArray();
    const auto cells = result.value("cells").toArray();
    const QString field = papers ? "papers" : "techniques";
    int maximum = 1;
    for (const auto &cell : cells)
        maximum = qMax(maximum, cell.toObject().value(field).toInt());
    m_grid->setUpdatesEnabled(false);
    m_grid->clear();
    m_grid->setRowCount(rows.size());
    m_grid->setColumnCount(columns.size());
    const auto headers = [this](const QJsonArray &terms, bool vertical) {
        QHash<QString, int> positions;
        for (int i = 0; i < terms.size(); ++i) {
            const auto term = terms[i].toObject();
            positions.insert(term.value("id").toString(), i);
            auto *header = new QTableWidgetItem(term.value("label").toString());
            header->setToolTip(header->text());
            if (vertical)
                m_grid->setVerticalHeaderItem(i, header);
            else
                m_grid->setHorizontalHeaderItem(i, header);
        }
        return positions;
    };
    const auto rowAt = headers(rows, true), columnAt = headers(columns, false);
    for (const auto &value : cells) {
        const auto cell = value.toObject();
        const auto row = cell.value("rowId").toString(), column = cell.value("columnId").toString();
        const int count = cell.value(field).toInt();
        auto *item = new QTableWidgetItem(QString::number(count));
        const double scale = double(count) / maximum;
        item->setTextAlignment(Qt::AlignCenter);
        item->setBackground(QColor(224 - int(215 * scale), 245 - int(130 * scale), 241 - int(132 * scale)));
        item->setForeground(scale > 0.73 ? QColor(Qt::white) : QColor("#112e39"));
        item->setData(Qt::UserRole, row);
        item->setData(Qt::UserRole + 1, column);
        item->setToolTip(tr("%1 × %2 · %3 techniques in %4 papers")
                         .arg(explorer.term(rowKey(), row), explorer.term(columnKey(), column))
                         .arg(cell.value("techniques").toInt()).arg(cell.value("papers").toInt()));
        m_grid->setItem(rowAt.value(row), columnAt.value(column), item);
    }
    m_grid->setUpdatesEnabled(true);
}
