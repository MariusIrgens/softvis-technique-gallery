#pragma once

#include "model/gallerylibrary.h"

#include <QMainWindow>

class GalleryView;
class QStackedWidget;
class TechniqueDetail;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    /*! Opens the selected library using an optional isolated settings directory. */
    explicit MainWindow(const QString &settingsFolder = {}, QWidget *parent = nullptr);

private:
    /*! Asks for a new or existing library directory. */
    void chooseLibrary(bool create);

    /*! Displays the active library after a successful switch or first launch. */
    void showLibrary();

    /*! Offers a recovery action for an unavailable library or an empty collection. */
    void handleEmpty();

    GalleryLibrary m_library;
    QStackedWidget *m_pages;
    GalleryView *m_gallery;
    TechniqueDetail *m_detail;
    QAction *m_reveal;
};
