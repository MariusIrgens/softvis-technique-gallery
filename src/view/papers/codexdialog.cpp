#include "codexdialog.h"
#include "view/gallerystyle.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

/*!
    \class CodexDialog
    \brief Configures local extraction without saving credentials in a library.

    Model discovery and the optional visual probe run separately from browsing.
*/

CodexDialog::CodexDialog(const QString &folder, bool test, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Codex settings"));
    resize(575, 460);
    const auto settings = CodexSettings::load(folder);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(16);
    layout->addWidget(GalleryStyle::label(tr("Codex settings"), "heading"));
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form);
    auto *row = new QHBoxLayout;
    m_path = new QLineEdit(settings.path);
    m_path->setPlaceholderText(tr("Automatic detection"));
    m_path->setToolTip(CodexSettings().executable());
    row->addWidget(m_path);
    auto *browse = GalleryStyle::button(tr("Choose…"));
    row->addWidget(browse);
    form->addRow(tr("CLI executable"), row);
    m_model = new QComboBox;
    m_effort = new QComboBox;
    for (auto *box : {m_model, m_effort}) {
        box->setEditable(true);
        box->lineEdit()->setPlaceholderText(tr("CLI default"));
        box->addItem("");
    }
    m_model->setCurrentText(settings.model);
    m_effort->setCurrentText(settings.effort);
    form->addRow(tr("Image model"), m_model);
    form->addRow(tr("Reasoning"), m_effort);
    m_timeout = new QSpinBox;
    m_timeout->setRange(CodexSettings::MinTimeout, CodexSettings::MaxTimeout);
    m_timeout->setSuffix(tr(" seconds"));
    m_timeout->setValue(settings.timeout);
    form->addRow(tr("Timeout"), m_timeout);
    m_reviewers = new QSpinBox;
    m_reviewers->setObjectName("parallelReviewers");
    m_reviewers->setRange(CodexSettings::MinReviewers, CodexSettings::MaxReviewers);
    m_reviewers->setValue(settings.reviewers);
    form->addRow(tr("Parallel paper reviewers"), m_reviewers);
    form->addRow(GalleryStyle::label(tr("Choose 1–5 reviewers for the next batch. "
                                        "Each reviewer handles one paper at a time."), "muted"));
    layout->addWidget(GalleryStyle::label(tr("Test connection sends a generated image with two labelled panels. "
                                            "Sign-in stays with the Codex CLI."), "muted"));
    m_status = GalleryStyle::label({}, "summary");
    layout->addWidget(m_status, 1);
    auto *buttons = new QHBoxLayout;
    m_test = GalleryStyle::button(tr("Test connection"));
    buttons->addWidget(m_test);
    buttons->addStretch();
    auto *cancel = GalleryStyle::button(tr("Cancel"));
    auto *save = GalleryStyle::button(tr("Save"), "primary");
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);
    const auto efforts = [this] {
        const auto level = m_effort->currentText();
        m_effort->clear();
        m_effort->addItem("");
        m_effort->addItems(m_catalog.efforts(m_model->currentText()));
        m_effort->setCurrentText(level);
    };
    connect(m_model, &QComboBox::currentTextChanged, this, efforts);
    connect(&m_catalog, &CodexCatalog::ready, this, [this, efforts](const QString &error) {
        const auto current = m_model->currentText();
        m_model->clear();
        m_model->addItem("");
        for (const auto &item : m_catalog.models())
            m_model->addItem(item.toObject().value("model").toString());
        m_model->setCurrentText(current);
        efforts();
        if (!m_probe.isRunning() && !error.isEmpty())
            m_status->setText(error);
    });
    const auto refresh = [this] { m_catalog.refresh(draft().executable()); };
    connect(m_path, &QLineEdit::editingFinished, this, refresh);
    connect(browse, &QPushButton::clicked, this, [this, refresh] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Choose the Codex CLI"));
        if (!path.isEmpty()) {
            m_path->setText(path);
            refresh();
        }
    });
    connect(&m_probe, &ImportQueue::progress, m_status, &QLabel::setText);
    connect(&m_probe, &ImportQueue::result, this, [this](bool, const QString &text) { m_status->setText(text); });
    connect(&m_probe, &QThread::finished, this, [this] { m_test->setEnabled(true); });
    connect(m_test, &QPushButton::clicked, this, &CodexDialog::probe);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(save, &QPushButton::clicked, this, [this, folder] {
        if (draft().save(folder))
            accept();
        else
            m_status->setText(tr("Check the executable, model, effort and preference folder."));
    });
    refresh();
    if (test)
        QTimer::singleShot(0, this, &CodexDialog::probe);
}

CodexSettings CodexDialog::draft() const
{
    CodexSettings settings;
    settings.path = m_path->text().trimmed();
    settings.model = m_model->currentText().trimmed();
    settings.effort = m_effort->currentText().trimmed();
    settings.timeout = m_timeout->value();
    settings.reviewers = m_reviewers->value();
    return settings;
}

void CodexDialog::probe()
{
    m_test->setEnabled(false);
    m_status->setText(tr("Checking the CLI…"));
    m_probe.testConnection(draft());
}
