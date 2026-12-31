#include "reviewbar.h"
#include "gallerystyle.h"
#include "model/library/gallerylibrary.h"
#include "model/sharing/reviewserver.h"

#include <QApplication>
#include <QBoxLayout>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

/*!
    \class ReviewBar
    \brief Presents the paper offered to Codex and the local confirmation code.

    Copying a gallery command leaves Codex settings and paper imports untouched.
*/

ReviewBar::ReviewBar(ReviewServer &server, const GalleryLibrary &library)
    : m_server(server), m_library(library)
{
    setObjectName("reviewBar");
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(18, 10, 18, 10);
    layout->setSpacing(12);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(3);
    m_title = GalleryStyle::label({}, "title");
    m_message = GalleryStyle::label({}, "muted");
    labels->addWidget(m_title);
    labels->addWidget(m_message);
    layout->addLayout(labels, 1);
    m_copy = GalleryStyle::button(tr("Copy command"));
    m_navigation = new QCheckBox(tr("Allow navigation"));
    m_navigation->setObjectName("allowNavigation");
    m_navigation->setToolTip(tr("Let Codex show suggested techniques in this window for this session. "
                                "Back returns to your previous view. No edits are made."));
    m_allow = GalleryStyle::button(tr("Allow"), "primary");
    m_stop = GalleryStyle::button(tr("Stop sharing"));
    layout->addWidget(m_copy);
    layout->addWidget(m_navigation);
    layout->addWidget(m_allow);
    layout->addWidget(m_stop);
    connect(m_copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(galleryCommand("connect"));
        m_copy->setText(tr("Command copied"));
    });
    connect(m_allow, &QPushButton::clicked, &server, &ReviewServer::approve);
    connect(m_navigation, &QCheckBox::clicked, &server, &ReviewServer::setNavigationAllowed);
    connect(m_stop, &QPushButton::clicked, &server, &ReviewServer::stop);
    connect(&server, &ReviewServer::changed, this, &ReviewBar::refresh);
    refresh();
}

void ReviewBar::refresh()
{
    const auto id = m_server.paperId();
    const bool tags = m_server.libraryTags();
    if (id.isEmpty() && !tags) {
        hide();
        return;
    }
    const auto paper = m_library.publishedPaper(id).value("paper").toObject();
    const auto title = tags ? tr("Library tags · All papers") : paper.value("title").toString(tr("Untitled paper"));
    const bool pending = !m_server.code().isEmpty();
    m_navigation->setVisible(pending || m_server.connected());
    m_navigation->setChecked(m_server.navigationAllowed());
    m_copy->setVisible(!pending && !m_server.connected());
    m_copy->setText(tr("Copy command"));
    m_allow->setVisible(pending);
    m_stop->setText(pending ? tr("Decline") : tr("Stop sharing"));
    const auto shortTitle = m_title->fontMetrics().elidedText(title, Qt::ElideRight, 370);
    m_title->setToolTip(title);
    if (pending) {
        m_title->setText(tr("Match code %1  ·  %2").arg(m_server.code(), shortTitle));
        const auto scope = tags ? tr("Shares library tags, filters, titles, authors, venues, years and IDs. Notes and PDFs stay private.")
                                : tr("Shares this paper’s cards, selection, text and images. Notes stay private.");
        m_message->setText(scope + (m_server.commandSession() ? tr(" Allow only a matching code.")
                                                             : tr(" Other chats may use this MCP connection.")));
    } else if (m_server.connected()) {
        m_title->setText(tr("Sharing with Codex  ·  %1").arg(shortTitle));
        const auto scope = tags ? tr("Read-only access to tags and publication details, including new imports.")
                                : tr("Read-only access to this paper.");
        m_message->setText(scope + (m_server.commandSession() ? tr(" Ends after 30 minutes of inactivity.")
                                                             : tr(" Stop sharing when you finish.")));
    } else {
        m_title->setText(tr("Ready for Codex  ·  %1").arg(shortTitle));
        m_message->setText(tr("Paste the command into a local Codex chat, then match the code here."));
    }
    show();
}

QString ReviewBar::galleryCommand(const QString &action)
{
    auto path = QCoreApplication::applicationFilePath();
    return "'" + path.replace("'", "'\\''") + "' gallery " + action + " --json";
}

void ReviewBar::showSetup()
{
    QDialog dialog(window());
    dialog.setWindowTitle(tr("Gallery commands"));
    dialog.setMinimumWidth(590);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(12);
    layout->addWidget(GalleryStyle::label(tr("Use the gallery from a local chat"), "heading"));
    layout->addWidget(GalleryStyle::label(tr("1. Choose Codex → Explore library tags or open a paper and choose "
                                              "Review with Codex."), "summary"));
    layout->addWidget(GalleryStyle::label(tr("2. In the sharing bar, choose Copy command and paste it into your "
                                              "local Codex chat. No registration or restart is needed."), "summary"));
    layout->addWidget(GalleryStyle::label(tr("3. Match the six-digit code and choose Allow. Enable Allow navigation "
                                              "if you want Codex to show recommendations. Stop sharing ends access."), "summary"));
    layout->addWidget(GalleryStyle::label(tr("Check the connection"), "title"));
    auto *field = new QLineEdit(galleryCommand("status"));
    field->setReadOnly(true);
    field->setAccessibleName(tr("Gallery status command"));
    field->setCursorPosition(0);
    layout->addWidget(field);
    layout->addWidget(GalleryStyle::label(tr("Use gallery --help with this executable to list read-only commands."), "muted"));
    auto *buttons = new QHBoxLayout;
    auto *copy = GalleryStyle::button(tr("Copy status command"));
    auto *executable = GalleryStyle::button(tr("Copy executable path"));
    auto *done = GalleryStyle::button(tr("Done"), "primary");
    buttons->addWidget(copy);
    buttons->addWidget(executable);
    buttons->addStretch();
    buttons->addWidget(done);
    layout->addLayout(buttons);
    connect(copy, &QPushButton::clicked, &dialog, [copy] {
        QApplication::clipboard()->setText(galleryCommand("status"));
        copy->setText(tr("Command copied"));
    });
    connect(executable, &QPushButton::clicked, &dialog, [executable] {
        QApplication::clipboard()->setText(QCoreApplication::applicationFilePath());
        executable->setText(tr("Path copied"));
    });
    connect(done, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}
