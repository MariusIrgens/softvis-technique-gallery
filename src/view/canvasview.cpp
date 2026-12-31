#include "canvasview.h"

#include <QGraphicsScene>
#include <QPalette>

/*!
    \class CanvasView
    \brief The CanvasView class displays graphics in the starter window.

    Replace the example bars in setValues() with your own drawing code.
*/

CanvasView::CanvasView(QWidget *parent)
    : QGraphicsView(parent)
{
    setScene(new QGraphicsScene(this));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}

void CanvasView::setValues(const QList<int> &values)
{
    scene()->clear();

    constexpr qreal barWidth = 28;
    constexpr qreal barGap = 12;
    constexpr qreal unitHeight = 12;
    const auto brush = palette().highlight();
    qreal x = 0;
    for (int value : values) {
        const qreal height = value * unitHeight;
        const QRectF bar(x, -height, barWidth, height);
        scene()->addRect(bar.normalized(), Qt::NoPen, brush);
        x += barWidth + barGap;
    }

    fitDrawing();
}

void CanvasView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    fitDrawing();
}

void CanvasView::fitDrawing()
{
    const QRectF drawing = scene()->itemsBoundingRect();
    if (drawing.isEmpty()) {
        resetTransform();
        return;
    }

    constexpr qreal padding = 24;
    setSceneRect(drawing.adjusted(-padding, -padding, padding, padding));
    fitInView(sceneRect(), Qt::KeepAspectRatio);
}
