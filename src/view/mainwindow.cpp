#include "mainwindow.h"
#include "canvasview.h"

#include <QAction>
#include <QToolBar>

/*!
    \class MainWindow
    \brief The MainWindow class connects the toolbar, model, and canvas.

    The example action shows how to pass model data to the canvas on demand.
*/

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_canvas(new CanvasView(this))
{
    setCentralWidget(m_canvas);

    auto *toolbar = addToolBar(tr("Tools"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);

    auto *example = toolbar->addAction(tr("Show example"));
    example->setCheckable(true);
    connect(example, &QAction::toggled, this, &MainWindow::setExampleVisible);
}

void MainWindow::setExampleVisible(bool visible)
{
    m_canvas->setValues(visible ? m_sampleData.values() : QList<int>{});
}
