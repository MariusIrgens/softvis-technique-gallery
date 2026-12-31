#include "tagsidebar.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QCheckBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTimer>

/*!
    \class TagSidebar
    \brief Displays comparable term frequencies beside the gallery.

    Each row offers separate include and exclude actions. Counts incorporate
    the user's search and the selections in all other categories.
*/

TagSidebar::TagSidebar()
{
    setObjectName("tagSidebar");
    setFixedWidth(288);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 8);
    auto *help = GalleryStyle::label(tr("Select to include  ·  Use − to exclude"), "muted");
    help->setContentsMargins(16, 12, 12, 4);
    layout->addWidget(help);
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(m_scroll, 1);
    m_sample = new QCheckBox(tr("Include sample technique"));
    m_sample->setObjectName("includeSample");
    layout->addWidget(m_sample, 0, Qt::AlignHCenter);
    connect(m_sample, &QCheckBox::toggled, this, &TagSidebar::sampleChanged);
}

void TagSidebar::display(const QJsonObject &overview, bool papers, bool mixed)
{
    const QSignalBlocker guard(m_sample);
    m_sample->setVisible(mixed);
    m_sample->setChecked(overview.value("includeSample").toBool());
    const int position = m_scroll->verticalScrollBar()->value();
    const auto focus = focusWidget() ? focusWidget()->objectName() : QString();
    if (auto *previous = m_scroll->takeWidget())
        previous->deleteLater();
    auto *contents = new QWidget;
    contents->setObjectName("tagGroups");
    auto *layout = new QVBoxLayout(contents);
    layout->setContentsMargins(12, 0, 12, 10);
    layout->setSpacing(3);
    QString group;
    for (const auto &entry : overview.value("categories").toArray()) {
        const auto category = entry.toObject();
        if (group != category.value("group").toString()) {
            group = category.value("group").toString();
            auto *heading = GalleryStyle::label(group.toUpper(), "section");
            heading->setContentsMargins(5, 11, 0, 3);
            layout->addWidget(heading);
        }
        addCategory(layout, category, papers);
    }
    layout->addStretch();
    m_scroll->setWidget(contents);
    QTimer::singleShot(0, contents, [this, contents, position, focus] {
        m_scroll->verticalScrollBar()->setValue(position);
        if (!focus.isEmpty() && !window()->focusWidget()) {
            if (auto *item = contents->findChild<QPushButton *>(focus))
                item->setFocus();
        }
    });
}

void TagSidebar::addCategory(QVBoxLayout *layout, const QJsonObject &category, bool papers)
{
    const auto key = category.value("key").toString();
    const auto terms = category.value("terms").toArray();
    int active = 0, maximum = 1;
    const QString field = papers ? "availablePapers" : "availableTechniques";
    for (const auto &value : terms) {
        const auto item = value.toObject();
        maximum = qMax(maximum, item.value(field).toInt());
        active += item.value("included").toBool() || item.value("excluded").toBool();
    }
    auto *heading = GalleryStyle::button({}, "category");
    heading->setProperty("category", key);
    layout->addWidget(heading);
    auto *body = new QWidget;
    auto *rows = new QVBoxLayout(body);
    rows->setContentsMargins(0, 0, 0, 4);
    rows->setSpacing(2);
    layout->addWidget(body);
    const auto title = category.value("label").toString() + (active ? QString("  ·  %1").arg(active) : QString());
    const auto expand = [this, key, heading, body, title](bool open) {
        if (open)
            m_expanded.insert(key);
        else
            m_expanded.remove(key);
        heading->setText((open ? QStringLiteral("▾  ") : QStringLiteral("▸  ")) + title);
        body->setVisible(open);
    };
    heading->setCheckable(true);
    heading->setChecked(m_expanded.contains(key));
    connect(heading, &QPushButton::toggled, body, expand);
    expand(heading->isChecked());
    if (!heading->isChecked()) {
        connect(heading, &QPushButton::toggled, this, &TagSidebar::expanded);
        return;
    }
    for (const auto &value : terms) {
        const auto item = value.toObject();
        const auto id = item.value("id").toString();
        const auto label = item.value("label").toString();
        const bool include = item.value("included").toBool(), exclude = item.value("excluded").toBool();
        const int count = item.value(field).toInt();
        auto *row = new QHBoxLayout;
        row->setSpacing(4);
        rows->addLayout(row);
        auto *column = new QVBoxLayout;
        column->setSpacing(0);
        row->addLayout(column, 1);
        auto *action = GalleryStyle::button({}, "term");
        action->setObjectName("term-" + key + "-" + id);
        action->setProperty("tagAction", exclude ? "negative" : include ? "positive" : "neutral");
        action->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        const QString prefix = include ? "✓ " : exclude ? "− " : "";
        const auto shown = action->fontMetrics().elidedText(prefix + label, Qt::ElideRight, 165);
        action->setText(QString(shown).replace("&", "&&"));
        action->setToolTip(tr("%1 · %2 techniques in %3 papers with other filters applied")
                           .arg(label).arg(item.value("availableTechniques").toInt()).arg(item.value("availablePapers").toInt()));
        action->setAccessibleName(tr("Include %1").arg(label));
        action->setCheckable(true);
        action->setChecked(include);
        connect(action, &QPushButton::clicked, this, [this, key, id] { emit toggled(key, id, false); });
        column->addWidget(action);
        auto *bar = new QProgressBar;
        bar->setTextVisible(false);
        bar->setRange(0, maximum);
        bar->setValue(count);
        bar->setFixedHeight(3);
        bar->setAccessibleName(label);
        column->addWidget(bar);
        auto *total = GalleryStyle::label(QString::number(count), "muted");
        total->setWordWrap(false);
        total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        total->setMinimumWidth(24);
        row->addWidget(total);
        auto *minus = GalleryStyle::button("−", "exclude");
        minus->setFixedWidth(25);
        minus->setCheckable(true);
        minus->setChecked(exclude);
        minus->setToolTip(tr("Exclude %1").arg(label));
        minus->setAccessibleName(minus->toolTip());
        connect(minus, &QPushButton::clicked, this, [this, key, id] { emit toggled(key, id, true); });
        row->addWidget(minus);
    }
}
