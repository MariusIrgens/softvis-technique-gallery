#include "reviewbar.h"
#include "gallerystyle.h"
#include "model/gallerylibrary.h"
#include "model/reviewserver.h"

#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

/*!
    \class ReviewBar
    \brief Presents the paper offered to Codex and the local confirmation code.

    The researcher can copy setup instructions and a first question without
    modifying Codex settings or launching an extraction.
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
    m_copy = GalleryStyle::button(tr("Copy chat prompt"));
    m_allow = GalleryStyle::button(tr("Allow"), "primary");
    m_stop = GalleryStyle::button(tr("Stop sharing"));
    layout->addWidget(m_copy);
    layout->addWidget(m_allow);
    layout->addWidget(m_stop);
    connect(m_copy, &QPushButton::clicked, this, [this] {
        const auto prompt = m_server.libraryTags()
                ? tr("Use technique_gallery. Call gallery_status and gallery_connect, show me the code and wait for "
                     "approval. Then check gallery_status and get_context. Use get_tag_overview, find_techniques "
                     "and get_tag_matrix to explore my active tag filters. Count techniques and distinct papers "
                     "separately. Use only gallery tools.")
                : tr("Use technique_gallery. Call gallery_status and, if ready, "
            "gallery_connect. Show me the code and wait for me to approve in the gallery. After approval, "
            "check status and get_context, then use get_paper to list the cards and review issues. "
            "Keep vocabulary proposals separate. Let's check one issue at a time against the saved figures "
            "and PDF pages. Only use the gallery tools to read the paper.");
        QApplication::clipboard()->setText(prompt);
        m_copy->setText(tr("Prompt copied"));
    });
    connect(m_allow, &QPushButton::clicked, &server, &ReviewServer::approve);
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
    m_copy->setVisible(!pending && !m_server.connected());
    m_copy->setText(tr("Copy chat prompt"));
    m_allow->setVisible(pending);
    m_stop->setText(pending ? tr("Decline") : tr("Stop sharing"));
    const auto shortTitle = m_title->fontMetrics().elidedText(title, Qt::ElideRight, 370);
    m_title->setToolTip(title);
    if (pending) {
        m_title->setText(tr("Match code %1  ·  %2").arg(m_server.code(), shortTitle));
        m_message->setText(tags ? tr("Match the code to share library tags, filters, titles, venues, years and IDs "
                                     "across chats on this connection. Notes, PDFs and images stay private.")
                              : tr("Only allow a matching code. Codex can request this paper’s cards, issues, "
                              "selection, text and images. Notes stay private. Chats may share this connection."));
    } else if (m_server.connected()) {
        m_title->setText(tr("Sharing with Codex  ·  %1").arg(shortTitle));
        m_message->setText(tags ? tr("Read-only access to library tags and publication details, including new imports.")
                               : tr("Read-only access to this paper. Stop sharing when you finish your review."));
    } else {
        m_title->setText(tr("Ready for Codex  ·  %1").arg(shortTitle));
        m_message->setText(tr("Paste the prompt into a local Codex chat, then match the code here. "
                              "For first-time setup, open Codex → Research chat setup."));
    }
    show();
}

void ReviewBar::showSetup()
{
    QDialog dialog(window());
    dialog.setWindowTitle(tr("Research chat setup"));
    dialog.setMinimumWidth(550);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(12);
    layout->addWidget(GalleryStyle::label(tr("Connect a local Codex chat"), "heading"));
    layout->addWidget(GalleryStyle::label(tr("1. Run the command below in Terminal, or add a STDIO server named "
                                               "technique_gallery in Codex settings. Use this executable and "
                                               "the single argument --mcp."), "summary"));
    const auto path = QCoreApplication::applicationFilePath();
    auto *field = new QLineEdit(path);
    field->setReadOnly(true);
    field->setAccessibleName(tr("MCP server executable"));
    field->setCursorPosition(0);
    layout->addWidget(field);
    const auto command = "codex mcp add technique_gallery -- '" + QString(path).replace("'", "'\\''") + "' --mcp";
    auto *commandLabel = GalleryStyle::label(command, "muted");
    commandLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    layout->addWidget(commandLabel);
    layout->addWidget(GalleryStyle::label(tr("2. Restart Codex and check /mcp in a new local chat. "
                                               "Keep the executable at this path. An installed copy can also "
                                               "connect to a development window."), "summary"));
    layout->addWidget(GalleryStyle::label(tr("3. Choose Codex → Explore library tags or select a saved paper "
                                               "in Papers and choose Review with Codex. "
                                               "Copy the chat prompt. Allow only a matching code. "
                                               "Stop sharing to end access for all chats on this connection."), "summary"));
    auto *buttons = new QHBoxLayout;
    auto *copy = GalleryStyle::button(tr("Copy setup command"));
    auto *done = GalleryStyle::button(tr("Done"), "primary");
    buttons->addWidget(copy);
    buttons->addStretch();
    buttons->addWidget(done);
    layout->addLayout(buttons);
    connect(copy, &QPushButton::clicked, &dialog, [copy, command] {
        QApplication::clipboard()->setText(command);
        copy->setText(tr("Command copied"));
    });
    connect(done, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}
