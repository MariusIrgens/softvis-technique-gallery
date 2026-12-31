#include "techniqueeditor.h"
#include "model/library/gallerylibrary.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>

/*!
    \class TechniqueEditor
    \brief Edits summaries, personal notes and controlled tags.

    The draft stays independent of the library until the researcher saves.
*/

TechniqueEditor::TechniqueEditor(GalleryLibrary &library, int row, bool tagsFirst, QWidget *parent)
    : QDialog(parent), m_library(library), m_row(row)
{
    const auto record = library.technique(row);
    m_tags = record.value("tags").toObject();
    setWindowTitle(tr("Edit technique"));
    resize(720, 600);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(14);
    layout->addWidget(GalleryStyle::label(tr("Edit technique"), "heading"));
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs, 1);

    auto *summary = new QWidget;
    auto *fields = new QVBoxLayout(summary);
    fields->setContentsMargins(16, 14, 16, 14);
    fields->addWidget(GalleryStyle::label(tr("Technique name"), "muted"));
    m_name = new QLineEdit(record.value("name").toString());
    m_name->setObjectName("name");
    fields->addWidget(m_name);
    for (const QString &key : {QString("what"), QString("why"), QString("how"), QString("notes")}) {
        auto *editor = new QPlainTextEdit(record.value(key).toString());
        editor->setObjectName(key);
        editor->setTabChangesFocus(true);
        m_text.insert(key, editor);
        if (key != "notes") {
            fields->addWidget(GalleryStyle::label(key.toUpper(), "section"));
            fields->addWidget(editor, key == "how" ? 3 : 2);
        }
    }
    tabs->addTab(summary, tr("Summary"));
    auto *tags = new QWidget;
    auto *tagLayout = new QVBoxLayout(tags);
    tagLayout->setContentsMargins(14, 14, 14, 14);
    auto *lists = new QHBoxLayout;
    m_categories = new QListWidget;
    m_categories->setObjectName("categories");
    m_categories->setAccessibleName(tr("Categories"));
    m_categories->setMinimumWidth(235);
    m_terms = new QListWidget;
    m_terms->setObjectName("terms");
    m_terms->setAccessibleName(tr("Terms"));
    m_terms->setSelectionMode(QAbstractItemView::NoSelection);
    m_terms->setWordWrap(true);
    lists->addWidget(m_categories, 2);
    lists->addWidget(m_terms, 3);
    tagLayout->addLayout(lists, 1);
    m_hint = GalleryStyle::label({}, "muted");
    m_hint->setMinimumHeight(36);
    tagLayout->addWidget(m_hint);
    for (const auto &key : Vocabulary::keys()) {
        m_categories->addItem(key);
        updateCount(m_categories->count() - 1);
    }
    connect(m_categories, &QListWidget::currentRowChanged, this, &TechniqueEditor::showTerms);
    connect(m_terms, &QListWidget::itemChanged, this, &TechniqueEditor::changeTerm);
    m_categories->setCurrentRow(0);
    tabs->addTab(tags, tr("Tags"));
    auto *notes = m_text.value("notes");
    notes->setPlaceholderText(tr("Add personal notes about this technique…"));
    tabs->addTab(notes, tr("Personal notes"));
    if (tagsFirst)
        tabs->setCurrentIndex(1);

    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *cancel = GalleryStyle::button(tr("Cancel"));
    auto *saveButton = GalleryStyle::button(tr("Save changes"), "primary");
    saveButton->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(saveButton);
    layout->addLayout(actions);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &TechniqueEditor::save);
}

void TechniqueEditor::updateCount(int index)
{
    const auto key = Vocabulary::keys().at(index);
    const auto label = m_library.vocabulary().label(key);
    const auto count = m_tags.value(key).toArray().size();
    m_categories->item(index)->setText(count ? QStringLiteral("%1   ·   %2").arg(label).arg(count) : label);
}

void TechniqueEditor::showTerms(int index)
{
    const QSignalBlocker blocker(m_terms);
    m_terms->clear();
    const auto &vocabulary = m_library.vocabulary();
    const auto key = Vocabulary::keys().at(index);
    const auto current = m_tags.value(key).toArray();
    const auto values = vocabulary.terms(key);
    const auto original = m_library.technique(m_row).value("tags").toObject().value(key).toArray();
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (vocabulary.legacy(key, it.key()) && !original.contains(it.key()))
            continue;
        auto *item = new QListWidgetItem(it.value().toString(), m_terms);
        item->setData(Qt::UserRole, it.key());
        item->setCheckState(current.contains(it.key()) ? Qt::Checked : Qt::Unchecked);
    }
    auto hint = tr("%1  /  %2     Leave unchecked for unknown.").arg(vocabulary.group(key),
                                                                  vocabulary.label(key));
    if (values.contains("none"))
        hint += tr(" Choose None only for verified absence.");
    m_hint->setText(hint);
}

void TechniqueEditor::changeTerm(QListWidgetItem *item)
{
    const QSignalBlocker blocker(m_terms);
    const int index = m_categories->currentRow();
    const auto key = Vocabulary::keys().at(index);
    const bool none = item->data(Qt::UserRole).toString() == "none";
    QJsonArray ids;
    for (int i = 0; i < m_terms->count(); ++i) {
        auto *option = m_terms->item(i);
        const auto id = option->data(Qt::UserRole).toString();
        if (item != option && item->checkState() == Qt::Checked && (none || id == "none"))
            option->setCheckState(Qt::Unchecked);
        if (option->checkState() == Qt::Checked)
            ids.append(id);
    }
    m_tags.insert(key, ids);
    updateCount(index);
}

void TechniqueEditor::save()
{
    QJsonObject changes{{"tags", m_tags}, {"name", m_name->text().trimmed()}};
    for (auto it = m_text.cbegin(); it != m_text.cend(); ++it)
        changes.insert(it.key(), it.value()->toPlainText().trimmed());
    if (!m_library.update(m_row, changes)) {
        QMessageBox::warning(this, tr("Could not save technique"), m_library.error());
        return;
    }
    accept();
}
