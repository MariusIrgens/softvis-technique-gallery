#include "pdfviewer.h"
#include "view/gallerystyle.h"

#include <QBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <QPushButton>
#include <QSpinBox>

/*!
    \class PdfViewer
    \brief Opens a library copy at the page associated with the displayed crop.

    This window can stay open alongside the technique for direct comparisons.
*/

PdfViewer::PdfViewer(QWidget *parent)
    : QDialog(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("sourceViewer");
    resize(815, 870);
}

int PdfViewer::pageFor(const QString &path) const
{
    return m_view && m_path == path ? m_view->pageNavigator()->currentPage() + 1 : 0;
}

void PdfViewer::showPage(QWidget *parent, const QString &path, int page)
{
    auto *window = new PdfViewer(parent);
    auto *doc = new QPdfDocument(window);
    if (doc->load(path) != QPdfDocument::Error::None || !doc->pageCount()) {
        window->deleteLater();
        QMessageBox::warning(parent, tr("Source unavailable"),
                             tr("Check the local copy of the PDF. The selected figure is on page %1.").arg(page));
        return;
    }
    window->setWindowTitle(doc->metaData(QPdfDocument::MetaDataField::Title).toString().isEmpty()
                           ? tr("Source paper") : doc->metaData(QPdfDocument::MetaDataField::Title).toString());
    auto *layout = new QVBoxLayout(window);
    auto *bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto *number = new QSpinBox;
    number->setRange(1, doc->pageCount());
    number->setValue(qBound(1, page, doc->pageCount()));
    bar->addWidget(GalleryStyle::label(tr("Page"), "muted"));
    bar->addWidget(number);
    bar->addWidget(GalleryStyle::label(tr("of %1").arg(doc->pageCount()), "muted"));
    bar->addStretch();
    auto *width = GalleryStyle::button(tr("Fit width"));
    auto *fit = GalleryStyle::button(tr("Fit page"));
    bar->addWidget(width);
    bar->addWidget(fit);
    auto *view = new QPdfView;
    window->m_path = path;
    window->m_view = view;
    layout->addWidget(view);
    view->setPageMode(QPdfView::PageMode::SinglePage);
    view->setDocument(doc);
    view->setZoomMode(QPdfView::ZoomMode::FitInView);
    connect(width, &QPushButton::clicked, view, [view] { view->setZoomMode(QPdfView::ZoomMode::FitToWidth); });
    connect(fit, &QPushButton::clicked, view, [view] { view->setZoomMode(QPdfView::ZoomMode::FitInView); });
    const auto jump = [view](int value) { view->pageNavigator()->jump(value - 1, QPointF()); };
    connect(number, &QSpinBox::valueChanged, view, jump);
    window->show();
    jump(number->value());
    if (number->value() != page || view->pageNavigator()->currentPage() != page - 1)
        QMessageBox::information(window, tr("Source page"), tr("The selected figure is on page %1.").arg(page));
}
