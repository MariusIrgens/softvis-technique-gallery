#pragma once

#include "model/sampledata.h"

#include <QMainWindow>

class CanvasView;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    /*! Creates the toolbar and empty canvas. */
    explicit MainWindow(QWidget *parent = nullptr);

private:
    /*! Shows or clears the example when the toolbar action is toggled. */
    void setExampleVisible(bool visible);

    SampleData m_sampleData;
    CanvasView *m_canvas;
};
