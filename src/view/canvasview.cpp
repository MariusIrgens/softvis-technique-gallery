#include "canvasview.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>

/*!
    \class CanvasView
    \brief Displays one full figure with optional zoom and drag navigation.

    Each new figure starts fitted to the viewport.
*/

CanvasView::CanvasView(QWidget *parent)
    : QGraphicsView(parent)
{
    setScene(new QGraphicsScene(this));
    setFrameShape(QFrame::NoFrame);
    setBackgroundBrush(Qt::white);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFocusPolicy(Qt::NoFocus);
}

void CanvasView::setImage(const QString &path)
{
    scene()->clear();
    const QPixmap image(path);
    if (image.isNull())
        scene()->addText(tr("Figure unavailable"));
    else
        scene()->addPixmap(image)->setTransformationMode(Qt::SmoothTransformation);
    setSceneRect(scene()->itemsBoundingRect());
    zoom(0);
}

void CanvasView::zoom(int steps)
{
    m_steps = steps ? qBound(0, m_steps + steps, 6) : 0;
    setDragMode(m_steps ? QGraphicsView::ScrollHandDrag : QGraphicsView::NoDrag);
    fitImage();
}

void CanvasView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    fitImage();
}

void CanvasView::fitImage()
{
    if (sceneRect().isEmpty())
        return;
    fitInView(sceneRect(), Qt::KeepAspectRatio);
    const auto factor = qPow(1.4, m_steps);
    scale(factor, factor);
}
