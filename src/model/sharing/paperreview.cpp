#include "paperreview.h"
#include "model/schema/extractioncontract.h"
#include "model/schema/vocabulary.h"
#include "reviewtools.h"

#include <QBuffer>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QPdfDocument>
#include <QPdfSelection>

/*!
    \class PaperReview
    \brief Projects the shareable fields of one saved paper into review results.

    A review holds a snapshot by value. Image paths come only from indexed
    figures and must still resolve within that same publication.
*/

PaperReview::PaperReview(const QString &root, const QJsonObject &record)
    : m_root(root), m_record(record)
{
}

QJsonObject PaperReview::fields(const QJsonObject &source, const QStringList &keys)
{
    QJsonObject result;
    for (const auto &key : keys) {
        const auto value = source.value(key);
        if (value.isArray()) {
            QJsonArray items;
            for (const auto &item : value.toArray()) {
                if (item.isString() || item.isDouble())
                    items.append(item);
            }
            result.insert(key, items);
        } else if (!value.isObject()) {
            result.insert(key, value);
        }
    }
    return result;
}

QJsonObject PaperReview::summary(const QString &revision) const
{
    QJsonObject result{{"paper", fields(m_record.value("paper").toObject(), {"title", "authors", "venue", "year"})}};
    if (m_record.value("noTechniqueReason").isString())
        result.insert("noTechniqueReason", m_record.value("noTechniqueReason"));
    QJsonArray cards;
    for (const auto &value : m_record.value("techniques").toArray()) {
        const auto card = value.toObject();
        if (!card.value("removed").toBool())
            cards.append(fields(card, {"id", "name", "kind", "coverId", "componentIds", "figureIds"}));
    }
    result.insert("techniques", cards);
    QJsonObject counts{{"techniques", cards.size()}};
    for (const QString key : {"reviewIssues", "proposals", "vocabularyDecisions"}) {
        if (key == "vocabularyDecisions" && !m_record.contains(key))
            continue;
        QJsonArray entries;
        for (const auto &value : m_record.value(key).toArray()) {
            auto item = fields(value.toObject(), {"page", "reason", "techniqueId", "category", "label"});
            if (key == "vocabularyDecisions") {
                item.insert("termId", value.toObject().value("termId").toString());
                item.insert("outcome", value.toObject().value("outcome").toString());
            }
            item.insert("handle", QString("%1-%2-%3").arg(revision, key).arg(entries.size() + 1));
            entries.append(item);
        }
        result.insert(key, entries);
        counts.insert(key, entries.size());
    }
    result.insert("counts", counts);
    return result;
}

QJsonObject PaperReview::figure(const QString &id) const
{
    for (const auto &value : m_record.value("figures").toArray()) {
        if (value.toObject().value("id") == id)
            return fields(value.toObject(), {"id", "label", "caption", "page", "region"});
    }
    return {};
}

QJsonObject PaperReview::technique(const QString &id, const Vocabulary &vocabulary) const
{
    for (const auto &value : m_record.value("techniques").toArray()) {
        const auto card = value.toObject();
        if (card.value("id") != id || card.value("removed").toBool())
            continue;
        auto result = fields(card, {"id", "name", "kind", "componentIds", "coverId", "what", "why", "how"});
        QJsonArray figures;
        for (const auto &ref : card.value("figureIds").toArray())
            figures.append(figure(ref.toString()));
        result.insert("figures", figures);
        QJsonArray evidence;
        for (const auto &ref : card.value("evidence").toArray())
            evidence.append(fields(ref.toObject(), {"page", "section"}));
        result.insert("evidence", evidence);
        QJsonObject tags;
        for (const auto &key : Vocabulary::keys()) {
            QJsonArray terms;
            const auto labels = vocabulary.terms(key);
            for (const auto &term : card.value("tags").toObject().value(key).toArray())
                terms.append(QJsonObject{{"id", term}, {"label", labels.value(term.toString())}});
            tags.insert(key, QJsonObject{{"label", vocabulary.label(key)}, {"terms", terms}});
        }
        result.insert("tags", tags);
        return result;
    }
    return ReviewTools::error("unknown_technique", "Choose a technique ID from get_paper.");
}

QJsonObject PaperReview::withImage(QJsonObject result, QImage image)
{
    if (image.isNull())
        return ReviewTools::error("image_unavailable", "Cannot read this image from the saved paper.");
    if (qMax(image.width(), image.height()) > 1600)
        image = image.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    while (!image.isNull()) {
        buffer.seek(0);
        bytes.clear();
        if (!image.save(&buffer, "PNG"))
            break;
        if (bytes.size() <= 2500000) {
            result.insert("width", image.width());
            result.insert("height", image.height());
            result.insert("_image", QJsonObject{{"type", "image"}, {"mimeType", "image/png"},
                                                 {"data", QString::fromLatin1(bytes.toBase64())}});
            return result;
        }
        image = image.scaled(image.size() * 0.75, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return ReviewTools::error("image_unavailable", "Cannot encode this image. Try a smaller page region.");
}

QJsonObject PaperReview::evidence(const QJsonObject &args) const
{
    const auto dir = m_root + "/papers/" + m_record.value("paperId").toString();
    const auto format = args.value("format").toString("both");
    if (args.contains("figureId")) {
        const auto id = args.value("figureId").toString();
        auto result = figure(id);
        if (result.isEmpty())
            return ReviewTools::error("unknown_figure", "Choose a figure ID from get_technique.");
        result.insert("source", "saved_figure");
        if (format == "text")
            return result;
        if (format == "image")
            result.remove("caption");
        for (const auto &value : m_record.value("figures").toArray()) {
            const auto item = value.toObject();
            if (item.value("id") != id)
                continue;
            const auto file = QFileInfo(m_root + "/" + item.value("imagePath").toString()).canonicalFilePath();
            if (!file.startsWith(dir + "/images/"))
                break;
            QImageReader reader(file, "png");
            reader.setAutoDetectImageFormat(false);
            const auto size = reader.size();
            if (size.isEmpty() || qint64(size.width()) * size.height() > 32000000)
                break;
            if (qMax(size.width(), size.height()) > 1600)
                reader.setScaledSize(size.scaled(1600, 1600, Qt::KeepAspectRatio));
            return withImage(result, reader.read());
        }
        return ReviewTools::error("image_unavailable", "The saved figure is unavailable.");
    }

    const auto path = dir + "/paper.pdf";
    QPdfDocument pdf;
    if (QFileInfo(path).canonicalFilePath() != path || pdf.load(path) != QPdfDocument::Error::None)
        return ReviewTools::error("pdf_unavailable", "This paper has no readable local PDF.");
    const int page = args.value("page").toInt();
    const int index = page - 1;
    if (page < 1 || page > pdf.pageCount())
        return ReviewTools::error("invalid_page", QString("Choose a PDF page from 1 to %1.").arg(pdf.pageCount()));
    const auto size = pdf.pagePointSize(index);
    const auto region = ExtractionContract::region(args.value("region"));
    const auto rect = [&region](QSizeF extent) {
        return QRectF(region.x() * extent.width(), region.y() * extent.height(),
                      region.width() * extent.width(), region.height() * extent.height());
    };
    QJsonArray ids;
    for (const auto &item : m_record.value("figures").toArray()) {
        if (item.toObject().value("page") == page)
            ids.append(item.toObject().value("id"));
    }
    QJsonObject result{{"source", "paper_pdf"}, {"page", page}, {"pageCount", pdf.pageCount()},
                       {"figureIds", ids}, {"region", args.value("region")}};
    if (format != "image") {
        const auto area = rect(size);
        const auto text = region.isEmpty() ? pdf.getAllText(index).text()
                                          : pdf.getSelection(index, area.topLeft(), area.bottomRight()).text();
        result.insert("text", text.left(24000));
        result.insert("textTruncated", text.size() > 24000);
        if (!region.isEmpty())
            result.insert("textSelection", "Approximate PDF reading order between the region corners.");
    }
    if (format == "text")
        return result;
    const int edge = region.isEmpty() ? 1600 : 3200;
    const auto pixels = size.scaled(edge, edge, Qt::KeepAspectRatio).toSize();
    if (pixels.isEmpty())
        return ReviewTools::error("invalid_page", "This PDF page has no drawable area.");
    auto image = pdf.render(index, pixels, {}, QImage::Format_ARGB32, Qt::white);
    if (!region.isEmpty() && !image.isNull())
        image = image.copy(rect(image.size()).toAlignedRect().intersected(image.rect()));
    return withImage(result, image);
}
