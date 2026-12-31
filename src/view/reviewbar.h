#pragma once

#include <QFrame>

class GalleryLibrary;
class QLabel;
class QPushButton;
class ReviewServer;

class ReviewBar final : public QFrame
{
    Q_OBJECT

public:
    /*! Shows local pairing state and keeps revocation visible during review. */
    ReviewBar(ReviewServer &server, const GalleryLibrary &library);

    /*! Displays manual MCP setup for the executable currently in use. */
    void showSetup();

private:
    /*! Updates the paper title, challenge and controls without moving the gallery. */
    void refresh();

    ReviewServer &m_server;
    const GalleryLibrary &m_library;
    QLabel *m_title;
    QLabel *m_message;
    QPushButton *m_copy;
    QPushButton *m_allow;
    QPushButton *m_stop;
};
