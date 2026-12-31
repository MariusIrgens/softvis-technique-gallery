#pragma once

#include <QGraphicsView>
#include <QList>

class CanvasView final : public QGraphicsView
{
public:
    /*! Creates an empty graphics canvas. */
    explicit CanvasView(QWidget *parent = nullptr);

    /*! Draws one bar per value and clears the canvas for an empty list. */
    void setValues(const QList<int> &values);

protected:
    /*! Fits the drawing to the resized viewport. */
    void resizeEvent(QResizeEvent *event) override;

private:
    /*! Centers the drawing with padding around it. */
    void fitDrawing();
};
