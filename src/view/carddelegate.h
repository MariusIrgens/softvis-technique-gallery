#pragma once

#include <QStyledItemDelegate>

class GalleryLibrary;

class CardDelegate final : public QStyledItemDelegate
{
public:
    static constexpr int wideCardWidth = 700;

    /*! Reads card data from the current library as rows become visible. */
    CardDelegate(const GalleryLibrary &library, QObject *parent);

    /*! Paints a complete cover and the identifying details of its technique. */
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;

private:
    /*! Draws a fitted preview at the current display resolution. */
    void drawCover(QPainter *painter, const QRect &area, const QString &file) const;

    const GalleryLibrary &m_library;
};
