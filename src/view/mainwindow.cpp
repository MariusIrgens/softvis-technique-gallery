#include "mainwindow.h"
#include "gallerystyle.h"
#include "galleryview.h"
#include "techniquedetail.h"

#include <QDesktopServices>
#include <QFileDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QUrl>

/*!
    \class MainWindow
    \brief Connects library actions, the gallery and the selected technique.

    A failed folder switch leaves the current library and selection available.
*/

MainWindow::MainWindow(const QString &settingsFolder, QWidget *parent)
    : QMainWindow(parent), m_library(settingsFolder)
{
    setWindowTitle(tr("Technique Gallery"));
    setWindowIcon(GalleryStyle::icon("grid"));
    setMinimumSize(795, 545);
    resize(1100, 750);
    setStyleSheet(GalleryStyle::sheet());
    auto *file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("Create Library…"), QKeySequence::New, this, [this] { chooseLibrary(true); });
    file->addAction(tr("Open Library…"), QKeySequence::Open, this, [this] { chooseLibrary(false); });
    m_reveal = file->addAction(tr("Show Library Folder"), this, [this] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_library.folder())))
            QMessageBox::warning(this, tr("Could not show folder"), m_library.folder());
    });
    file->addSeparator();
    file->addAction(tr("Open Sample Library"), this, [this] {
        if (m_library.open(m_library.sampleFolder()))
            showLibrary();
        else
            QMessageBox::warning(this, tr("Could not open sample"), m_library.error());
    });

    m_pages = new QStackedWidget;
    setCentralWidget(m_pages);
    m_gallery = new GalleryView(m_library, file);
    m_detail = new TechniqueDetail(m_library);
    m_pages->addWidget(m_gallery);
    m_pages->addWidget(m_detail);
    connect(m_gallery, &GalleryView::requested, this, [this](int row) {
        m_detail->open(row, m_gallery->results());
        m_pages->setCurrentWidget(m_detail);
    });
    connect(m_gallery, &GalleryView::emptyAction, this, &MainWindow::handleEmpty);
    connect(m_detail, &TechniqueDetail::back, this, [this](int row) {
        m_pages->setCurrentWidget(m_gallery);
        m_gallery->refresh(row);
    });
    connect(m_detail, &TechniqueDetail::tagRequested, this, [this](const QString &label) {
        m_pages->setCurrentWidget(m_gallery);
        m_gallery->search(label);
        m_gallery->refresh(-1);
    });
    m_library.restore();
    showLibrary();
}

void MainWindow::chooseLibrary(bool create)
{
    const auto message = create ? tr("Choose a new or empty library folder")
                                : tr("Choose the folder containing library.json");
    const auto folder = QFileDialog::getExistingDirectory(this, message);
    if (folder.isEmpty())
        return;
    if (m_library.open(folder, create))
        showLibrary();
    else
        QMessageBox::warning(this, tr("Could not open library"), m_library.error());
}

void MainWindow::showLibrary()
{
    m_reveal->setEnabled(!m_library.folder().isEmpty());
    m_pages->setCurrentWidget(m_gallery);
    m_gallery->reload();
}

void MainWindow::handleEmpty()
{
    if (m_library.folder().isEmpty())
        m_library.restore();
    else if (!m_library.addSample())
        QMessageBox::warning(this, tr("Could not add sample"), m_library.error());
    showLibrary();
}
