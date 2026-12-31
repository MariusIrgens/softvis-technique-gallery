#include "carddelegate.h"
#include "model/library/gallerylibrary.h"

#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPixmapCache>

/*!
    \class CardDelegate
    \brief Draws one card per technique in the gallery grid.

    Wide cards also have room for the task and source paper.
*/

CardDelegate::CardDelegate(const GalleryLibrary &library, QObject *parent)
    : QStyledItemDelegate(parent), m_library(library)
{
}

void CardDelegate::drawCover(QPainter *painter, const QRect &area, const QString &file) const
{
    const qreal scale = painter->device()->devicePixelRatioF();
    const QSize pixels = area.size() * scale;
    const auto key = file + QStringLiteral("/%1x%2/%3").arg(pixels.width()).arg(pixels.height())
            .arg(QFileInfo(file).lastModified().toMSecsSinceEpoch());
    QPixmap cover;
    if (!QPixmapCache::find(key, &cover)) {
        QImageReader reader(file);
        reader.setScaledSize(reader.size().scaled(pixels, Qt::KeepAspectRatio));
        cover = QPixmap::fromImage(reader.read());
        if (cover.isNull()) {
            painter->drawText(area, Qt::AlignCenter, tr("Image unavailable"));
            return;
        }
        cover.setDevicePixelRatio(scale);
        QPixmapCache::insert(key, cover);
    }
    QRect target(QPoint(), cover.deviceIndependentSize().toSize());
    target.moveCenter(area.center());
    painter->drawPixmap(target, cover);
}

void CardDelegate::paint(QPainter *p, const QStyleOptionViewItem &option,
                         const QModelIndex &index) const
{
    const int row = index.data(Qt::UserRole).toInt();
    const auto record = m_library.technique(row);
    const auto paper = m_library.paper(row);
    const auto images = m_library.figures(row);
    const auto title = record.value("name").toString();
    const auto authors = paper.value("authors").toVariant().toStringList().join(", ");
    const auto publication = (paper.value("venue").toString() + " "
                              + paper.value("year").toVariant().toString()).trimmed();
    const auto source = publication.isEmpty() ? authors : publication;
    const auto imageCount = images.size() > 1 ? tr("%1 figures").arg(images.size()) : tr("1 figure");
    const auto bounds = option.rect.adjusted(8, 6, -8, -12);
    const bool wide = option.rect.width() >= wideCardWidth;
    const bool active = option.state & (QStyle::State_MouseOver | QStyle::State_HasFocus);
    const QColor ink("#182f42"), muted("#597084"), accent("#06756e"), line("#d8e2e9");
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(34, 62, 85, 9));
    p->drawRoundedRect(bounds.translated(0, 3), 15, 15);
    p->setBrush(Qt::white);
    p->setPen(QPen(active ? accent : line, active ? 1.6 : 1));
    p->drawRoundedRect(bounds, 15, 15);
    const auto font = [&](int size, QFont::Weight weight) {
        QFont f = option.font;
        f.setPixelSize(size);
        f.setWeight(weight);
        p->setFont(f);
    };
    const auto oneLine = [&](const QRect &rect, const QString &text) {
        p->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter,
                    p->fontMetrics().elidedText(text, Qt::ElideRight, rect.width()));
    };
    QRect preview = bounds;
    if (wide)
        preview.setWidth(bounds.width() * 0.55);
    else
        preview.setBottom(bounds.bottom() - 99);
    const int pad = wide ? 26 : 14;
    const auto cover = images.at(m_library.coverIndex(row));
    drawCover(p, preview.adjusted(pad, pad, -pad, -pad), cover.value("imagePath").toString());

    p->setPen(line);
    if (wide) {
        p->drawLine(preview.right(), bounds.top() + 24, preview.right(), bounds.bottom() - 24);
        const int margin = bounds.width() / 28;
        const int x = preview.right() + margin;
        const int w = bounds.right() - margin - x;
        int y = bounds.center().y() - 172;
        const auto tags = record.value("tags").toObject();
        const auto &vocabulary = m_library.vocabulary();
        const auto family = vocabulary.labels(tags, "generalization").value(0);
        font(12, QFont::DemiBold);
        p->setPen(accent);
        oneLine({x, y, w, 20}, (family.isEmpty() ? tr("Technique") : family).toUpper());
        y += 30;
        font(w < 310 ? 23 : 27, QFont::Bold);
        p->setPen(ink);
        const int titleHeight = p->fontMetrics().lineSpacing() * 2 + 5;
        const auto balancedText = [&](const QString &text, int height) {
            const auto metrics = p->fontMetrics();
            int width = w;
            if (metrics.horizontalAdvance(text) > w) {
                const int target = qMax(w * 4 / 5, int(metrics.horizontalAdvance(text) * 0.6));
                if (target < w && metrics.boundingRect(QRect(0, 0, target, height),
                                                        Qt::TextWordWrap, text).height() <= height)
                    width = target;
            }
            p->drawText(QRect(x, y, width, height), Qt::TextWordWrap, text);
        };
        balancedText(title, titleHeight);
        y += titleHeight + 9;
        font(16, QFont::Normal);
        p->setPen(muted);
        balancedText(record.value("why").toString(), 65);
        y += 77;
        const auto chips = vocabulary.labels(tags, "datasetType") + vocabulary.labels(tags, "actionTarget");
        int left = x;
        font(13, QFont::Medium);
        for (const auto &tag : chips) {
            const int width = p->fontMetrics().horizontalAdvance(tag) + 20;
            if (left + width > x + w)
                break;
            p->setPen(Qt::NoPen);
            p->setBrush(QColor("#e7f4f1"));
            p->drawRoundedRect(QRect(left, y, width, 26), 6, 6);
            p->setPen(accent);
            p->drawText(QRect(left, y, width, 26), Qt::AlignCenter, tag);
            left += width + 6;
        }
        y += 52;
        font(14, QFont::Medium);
        p->setPen(ink);
        oneLine({x, y, w, 21}, paper.value("title").toString());
        p->setPen(muted);
        font(13, QFont::Normal);
        oneLine({x, y + 24, w, 21}, source);
        y += 74;
        p->setPen(Qt::NoPen);
        p->setBrush(accent);
        p->drawRoundedRect(QRect(x, y, 166, 39), 7, 7);
        p->setPen(Qt::white);
        font(14, QFont::DemiBold);
        p->drawText(QRect(x, y, 166, 39), Qt::AlignCenter, tr("View technique   →"));
        p->setPen(muted);
        font(13, QFont::Medium);
        oneLine({x + 184, y, w - 184, 39}, imageCount);
    } else {
        const int x = bounds.left() + 15;
        const int w = bounds.width() - 30;
        const int y = preview.bottom();
        p->drawLine(bounds.left(), y, bounds.right(), y);
        p->setPen(ink);
        font(15, QFont::DemiBold);
        p->drawText(QRect(x, y + 12, w, 45), Qt::TextWordWrap, title);
        p->setPen(muted);
        font(12, QFont::Normal);
        oneLine({x, y + 60, w - 70, 24}, source);
        p->drawText(QRect(x, y + 60, w, 24), Qt::AlignRight | Qt::AlignVCenter, imageCount);
    }
    p->restore();
}
