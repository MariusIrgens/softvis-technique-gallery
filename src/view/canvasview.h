#pragma once

#include <QGraphicsView>

class CanvasView final : public QGraphicsView
{
public:
    /*! Creates a pannable figure viewport. */
    explicit CanvasView(QWidget *parent = nullptr);

    /*! Fits an uncropped image in the viewport. */
    void setImage(const QString &path);

    /*! Changes magnification relative to the fitted figure. */
    void zoom(int steps);

protected:
    /*! Keeps the current magnification when the window changes size. */
    void resizeEvent(QResizeEvent *event) override;

private:
    /*! Fits the image while preserving its aspect ratio. */
    void fitImage();

    int m_steps = 0;
};
