#pragma once

#include <QIcon>

class QLabel;
class QPushButton;

class GalleryStyle final
{
public:
    /*! Returns the shared stylesheet for the gallery and its dialogs. */
    static QString sheet();

    /*! Makes a selectable plain text label with an optional style name. */
    static QLabel *label(const QString &text, const QString &style = {});

    /*! Creates an action with a consistent minimum height and pointer. */
    static QPushButton *button(const QString &text, const QString &style = {});

    /*! Draws the gallery mark or a small control icon. */
    static QIcon icon(const QString &name);
};
