#pragma once

#include <QFrame>

class GalleryLibrary;
class QCheckBox;
class QLabel;
class QPushButton;
class ReviewServer;

class ReviewBar final : public QFrame
{
    Q_OBJECT

public:
    /*! Shows local pairing state and keeps revocation visible during review. */
    ReviewBar(ReviewServer &server, const GalleryLibrary &library);

    /*! Shows the running application's executable and first read-only command. */
    void showSetup();

private:
    /*! Quotes the executable for a local chat or terminal, including spaces and apostrophes. */
    static QString galleryCommand(const QString &action);

    /*! Updates the paper title, challenge and controls without moving the gallery. */
    void refresh();

    ReviewServer &m_server;
    const GalleryLibrary &m_library;
    QLabel *m_title;
    QLabel *m_message;
    QPushButton *m_copy;
    QCheckBox *m_navigation;
    QPushButton *m_allow;
    QPushButton *m_stop;
};
