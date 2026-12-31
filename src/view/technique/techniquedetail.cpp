#include "techniquedetail.h"
#include "canvasview.h"
#include "model/library/authorindex.h"
#include "model/library/gallerylibrary.h"
#include "techniqueeditor.h"
#include "view/gallerystyle.h"
#include "view/papers/pdfviewer.h"

#include <QBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>

/*!
    \class TechniqueDetail
    \brief Keeps each illustration beside its explanation, source and classification.

    Changes to the cover and saved edits target the same underlying technique.
*/

TechniqueDetail::TechniqueDetail(GalleryLibrary &library, Mode mode, QWidget *parent)
    : QWidget(parent), m_library(library), m_mode(mode)
{
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *bar = new QFrame;
    bar->setObjectName("bar");
    auto *tools = new QHBoxLayout(bar);
    tools->setContentsMargins(24, 16, 28, 16);
    tools->setSpacing(14);
    const bool suggestion = mode == Mode::Suggestion;
    auto *gallery = GalleryStyle::button(suggestion ? tr("←  Back") : tr("←  Gallery"), "quiet");
    gallery->setToolTip(suggestion ? tr("Return to the previous view (Esc)") : tr("Back to gallery (Esc)"));
    tools->addWidget(gallery);
    if (suggestion)
        tools->addWidget(GalleryStyle::label(tr("CODEX SUGGESTION"), "section"));
    m_title = GalleryStyle::label({}, "title");
    tools->addWidget(m_title, 1);
    m_earlier = GalleryStyle::button("↑", "small");
    m_later = GalleryStyle::button("↓", "small");
    m_earlier->setToolTip(tr("Previous technique (Up)"));
    m_later->setToolTip(tr("Next technique (Down)"));
    tools->addWidget(m_earlier);
    tools->addWidget(m_later);
    auto *editButton = GalleryStyle::button(tr("Edit technique"), "primary");
    editButton->setVisible(!suggestion);
    tools->addWidget(editButton);
    column->addWidget(bar);

    auto *layout = new QHBoxLayout;
    layout->setContentsMargins(24, 22, 24, 24);
    layout->setSpacing(18);
    column->addLayout(layout, 1);
    auto *panel = new QFrame;
    panel->setObjectName("panel");
    layout->addWidget(panel, 3);
    auto *viewer = new QVBoxLayout(panel);
    viewer->setContentsMargins(18, 14, 18, 14);
    viewer->setSpacing(10);
    auto *controls = new QHBoxLayout;
    m_label = GalleryStyle::label({}, "muted");
    controls->addWidget(m_label, 1);
    m_source = GalleryStyle::button(tr("Go to paper"), "quiet");
    controls->addWidget(m_source);
    connect(m_source, &QPushButton::clicked, this, [this] {
        const int page = m_library.figures(m_row).at(m_index).value("page").toInt();
        PdfViewer::showPage(this, m_library.sourcePdf(m_row), page);
    });
    m_cover = GalleryStyle::button({}, "cover");
    m_cover->setVisible(!suggestion);
    controls->addWidget(m_cover);
    viewer->addLayout(controls);
    m_canvas = new CanvasView;
    viewer->addWidget(m_canvas, 1);
    auto *line = new QHBoxLayout;
    m_caption = GalleryStyle::label({}, "muted");
    line->addWidget(m_caption, 1);
    auto *out = GalleryStyle::button("−", "small");
    auto *fit = GalleryStyle::button(tr("Fit"), "small");
    auto *in = GalleryStyle::button("+", "small");
    out->setToolTip(tr("Zoom out"));
    in->setToolTip(tr("Zoom in and drag to pan"));
    line->addWidget(out);
    line->addWidget(fit);
    line->addWidget(in);
    viewer->addLayout(line);
    auto *navigation = new QHBoxLayout;
    m_previous = GalleryStyle::button("←", "small");
    m_next = GalleryStyle::button("→", "small");
    m_previous->setToolTip(tr("Previous figure (Left)"));
    m_next->setToolTip(tr("Next figure (Right)"));
    navigation->addWidget(m_previous);
    m_film = new QScrollArea;
    m_film->setFixedHeight(76);
    m_film->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_film->setWidgetResizable(true);
    auto *frames = new QWidget;
    frames->setStyleSheet("background-color: white;");
    m_strip = new QHBoxLayout(frames);
    m_strip->setContentsMargins(0, 0, 0, 0);
    m_strip->setAlignment(Qt::AlignCenter);
    m_film->setWidget(frames);
    navigation->addWidget(m_film, 1);
    m_position = GalleryStyle::label({}, "muted");
    navigation->addWidget(m_position);
    navigation->addWidget(m_next);
    viewer->addLayout(navigation);

    auto *side = new QFrame;
    side->setObjectName("panel");
    side->setMinimumWidth(320);
    side->setMaximumWidth(465);
    auto *wrap = new QVBoxLayout(side);
    wrap->setContentsMargins(9, 9, 9, 9);
    m_explanation = new QScrollArea;
    m_explanation->setWidgetResizable(true);
    m_explanation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    wrap->addWidget(m_explanation);
    layout->addWidget(side, 2);

    connect(gallery, &QPushButton::clicked, this, [this] { emit back(m_row); });
    connect(editButton, &QPushButton::clicked, this, [this] { edit(false); });
    connect(m_cover, &QPushButton::clicked, this, &TechniqueDetail::setCover);
    connect(m_previous, &QPushButton::clicked, this, [this] { showFigure(m_index - 1); });
    connect(m_next, &QPushButton::clicked, this, [this] { showFigure(m_index + 1); });
    connect(m_earlier, &QPushButton::clicked, this, [this] { moveTechnique(-1); });
    connect(m_later, &QPushButton::clicked, this, [this] { moveTechnique(1); });
    connect(out, &QPushButton::clicked, this, [this] { m_canvas->zoom(-1); });
    connect(fit, &QPushButton::clicked, this, [this] { m_canvas->zoom(0); });
    connect(in, &QPushButton::clicked, this, [this] { m_canvas->zoom(1); });
    gallery->setShortcut(Qt::Key_Escape);
    m_previous->setShortcut(Qt::Key_Left);
    m_next->setShortcut(Qt::Key_Right);
    m_earlier->setShortcut(Qt::Key_Up);
    m_later->setShortcut(Qt::Key_Down);
    editButton->setShortcut(QKeySequence("Ctrl+E"));
}

void TechniqueDetail::open(int row, const QList<int> &results, int figure, const QString &reason)
{
    m_row = row;
    m_reason = reason;
    m_source->setVisible(!m_library.sourcePdf(row).isEmpty());
    m_results = results;
    m_earlier->setVisible(results.size() > 1);
    m_later->setVisible(results.size() > 1);
    m_earlier->setEnabled(row != results.first());
    m_later->setEnabled(row != results.last());
    showExplanation();
    qDeleteAll(m_thumbnails);
    m_thumbnails.clear();
    const auto figures = m_library.figures(row);
    for (int i = 0; i < figures.size(); ++i) {
        const auto figure = figures.at(i);
        auto *button = GalleryStyle::button({}, "thumb");
        button->setCheckable(true);
        button->setFixedSize(78, 58);
        button->setIcon(QIcon(figure.value("imagePath").toString()));
        button->setIconSize(QSize(66, 48));
        button->setToolTip(figure.value("caption").toString());
        button->setAccessibleName(figure.value("label").toString());
        m_strip->addWidget(button);
        m_thumbnails << button;
        connect(button, &QPushButton::clicked, this, [this, i] { showFigure(i); });
    }
    showFigure(figure < 0 ? m_library.coverIndex(row) : figure);
}

int TechniqueDetail::currentRow() const
{
    return m_row;
}

int TechniqueDetail::figureIndex() const
{
    return m_index;
}

void TechniqueDetail::moveTechnique(int offset)
{
    const int index = m_results.indexOf(m_row) + offset;
    if (index >= 0 && index < m_results.size())
        open(m_results.at(index), m_results);
}

void TechniqueDetail::showFigure(int index)
{
    const auto images = m_library.figures(m_row);
    if (index < 0 || index >= images.size())
        return;
    m_index = index;
    const auto image = images.at(index);
    m_canvas->setImage(image.value("imagePath").toString());
    m_label->setText(tr("%1    ·    Page %2").arg(image.value("label").toString())
                             .arg(image.value("page").toInt()));
    m_caption->setText(image.value("caption").toString());
    m_position->setText(tr("%1 / %2").arg(index + 1).arg(images.size()));
    m_previous->setEnabled(index > 0);
    m_next->setEnabled(index + 1 < images.size());
    const bool cover = index == m_library.coverIndex(m_row);
    m_cover->setText(cover ? tr("★  Gallery cover") : tr("☆  Set as cover"));
    m_cover->setEnabled(!cover);
    for (int i = 0; i < m_thumbnails.size(); ++i)
        m_thumbnails.at(i)->setChecked(i == index);
    m_film->ensureWidgetVisible(m_thumbnails.at(index));
}

void TechniqueDetail::setCover()
{
    const auto figure = m_library.figures(m_row).at(m_index);
    if (m_library.update(m_row, {{"coverId", figure.value("id")}}))
        showFigure(m_index);
    else
        QMessageBox::warning(this, tr("Could not save cover"), m_library.error());
}

void TechniqueDetail::showExplanation()
{
    const auto record = m_library.technique(m_row);
    const auto source = m_library.paper(m_row);
    m_title->setText(record.value("name").toString());
    auto *body = new QWidget;
    body->setStyleSheet("QWidget#explanation {background: white;}");
    body->setObjectName("explanation");
    auto *text = new QVBoxLayout(body);
    text->setContentsMargins(16, 13, 16, 14);
    text->setSpacing(7);
    if (m_mode == Mode::Suggestion && !m_reason.isEmpty()) {
        text->addWidget(GalleryStyle::label(tr("WHY THIS MIGHT FIT"), "section"));
        text->addWidget(GalleryStyle::label(m_reason, "summary"));
        text->addSpacing(10);
    }
    for (const QString &key : {QString("what"), QString("why"), QString("how")}) {
        text->addWidget(GalleryStyle::label(key.toUpper(), "section"));
        text->addWidget(GalleryStyle::label(record.value(key).toString(), "summary"));
        text->addSpacing(10);
    }
    text->addWidget(GalleryStyle::label(tr("SOURCE PAPER"), "section"));
    text->addWidget(GalleryStyle::label(source.value("title").toString(), "summary"));
    const auto authors = AuthorIndex::names(source);
    QStringList credits;
    for (const auto &name : authors) {
        credits << (m_mode == Mode::Suggestion ? name.toHtmlEscaped()
                    : QStringLiteral("<a style='color:#086f69;' href='%1'>%2</a>")
                          .arg(credits.size()).arg(name.toHtmlEscaped()));
    }
    if (!source.value("venue").toString().isEmpty())
        credits << source.value("venue").toString().toHtmlEscaped();
    if (source.value("year").isDouble())
        credits << QString::number(source.value("year").toInt());
    auto *byline = GalleryStyle::label({}, "muted");
    byline->setTextFormat(Qt::RichText);
    byline->setTextInteractionFlags(Qt::TextBrowserInteraction);
    byline->setText(credits.join(" &nbsp;·&nbsp; "));
    connect(byline, &QLabel::linkActivated, this, [this, authors](const QString &index) {
        emit authorRequested(AuthorIndex::id(authors.value(index.toInt())));
    });
    text->addWidget(byline);
    text->addSpacing(8);
    auto *heading = new QHBoxLayout;
    heading->addWidget(GalleryStyle::label(tr("TAGS"), "section"), 1);
    if (m_mode == Mode::Browse) {
        auto *change = GalleryStyle::button(tr("Edit tags"), "quiet");
        connect(change, &QPushButton::clicked, this, [this] { edit(true); });
        heading->addWidget(change);
    }
    text->addLayout(heading);
    const auto &vocabulary = m_library.vocabulary();
    const auto tags = record.value("tags").toObject();
    QStringList lines;
    QList<QPair<QString, QString>> terms;
    for (const auto &key : Vocabulary::keys()) {
        QStringList links;
        for (const auto &id : tags.value(key).toArray()) {
            const auto term = vocabulary.terms(key).value(id.toString()).toString();
            links << (m_mode == Mode::Suggestion ? term.toHtmlEscaped()
                      : QStringLiteral("<a style='color:#086f69;' href='%1'>%2</a>")
                            .arg(terms.size()).arg(term.toHtmlEscaped()));
            terms.append({key, id.toString()});
        }
        lines << QStringLiteral("<b>%1</b> &nbsp;%2").arg(vocabulary.label(key).toHtmlEscaped(),
                           links.isEmpty() ? tr("Unknown") : links.join(", "));
    }
    auto *values = GalleryStyle::label({}, "muted");
    values->setTextFormat(Qt::RichText);
    values->setTextInteractionFlags(Qt::TextBrowserInteraction);
    values->setText("<div style='line-height:150%'>" + lines.join("<br>") + "</div>");
    connect(values, &QLabel::linkActivated, this, [this, terms](const QString &key) {
        const auto term = terms.value(key.toInt());
        emit tagRequested(term.first, term.second);
    });
    text->addWidget(values);
    if (m_mode == Mode::Browse && !record.value("notes").toString().isEmpty()) {
        text->addSpacing(12);
        text->addWidget(GalleryStyle::label(tr("PERSONAL NOTES"), "section"));
        text->addWidget(GalleryStyle::label(record.value("notes").toString(), "summary"));
    }
    text->addStretch();
    m_explanation->setWidget(body);
}

void TechniqueDetail::edit(bool tagsFirst)
{
    TechniqueEditor editor(m_library, m_row, tagsFirst, this);
    if (editor.exec() == QDialog::Accepted)
        showExplanation();
}
