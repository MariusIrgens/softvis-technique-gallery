#include "mainwindow.h"
#include "gallerystyle.h"
#include "model/library/paperstore.h"
#include "reviewbar.h"
#include "view/gallery/authordialog.h"
#include "view/gallery/galleryview.h"
#include "view/papers/codexdialog.h"
#include "view/papers/papersdialog.h"
#include "view/papers/pdfviewer.h"
#include "view/technique/techniquedetail.h"

#include <QApplication>
#include <QBoxLayout>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QUrl>

/*!
    \class MainWindow
    \brief Connects library actions, the gallery and the selected technique.

    A failed folder switch leaves the current library and selection available.
*/

MainWindow::MainWindow(const QString &settingsFolder, QWidget *parent)
    : QMainWindow(parent), m_library(settingsFolder), m_review(m_library, [this] { return reviewContext(); })
{
    setWindowTitle(tr("Technique Gallery"));
    setWindowIcon(GalleryStyle::icon("grid"));
    setMinimumSize(795, 545);
    resize(1100, 750);
    setStyleSheet(GalleryStyle::sheet());
    setAcceptDrops(true);
    auto *file = menuBar()->addMenu(tr("&File"));
    m_switches << file->addAction(tr("Create Library…"), QKeySequence::New, this, [this] { chooseLibrary(true); });
    m_switches << file->addAction(tr("Open Library…"), QKeySequence::Open, this, [this] { chooseLibrary(false); });
    m_reveal = file->addAction(tr("Show Library Folder"), this, [this] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_library.folder())))
            QMessageBox::warning(this, tr("Could not show folder"), m_library.folder());
    });

    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *reviewBar = new ReviewBar(m_review, m_library);
    connect(&m_review, &ReviewServer::previewRequested, this, &MainWindow::showSuggestion, Qt::DirectConnection);
    layout->addWidget(reviewBar);
    m_pages = new QStackedWidget;
    layout->addWidget(m_pages, 1);
    setCentralWidget(body);
    m_gallery = new GalleryView(m_library, file);
    file->addSeparator();
    m_imports << file->addAction(tr("Import PDFs…"), QKeySequence("Ctrl+I"), this, [this] { pickSources(false); });
    m_imports << file->addAction(tr("Import Folder…"), this, [this] { pickSources(true); });
    m_papers = file->addAction(tr("Papers and Processing…"), this, &MainWindow::showPapers);
    auto *codex = menuBar()->addMenu(tr("Codex"));
    codex->addAction(tr("Gallery commands…"), reviewBar, &ReviewBar::showSetup);
    codex->addAction(tr("Explore library tags…"), this, [this] {
        const auto error = m_review.startTags();
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Cannot share tags"), error);
    });
    codex->addAction(tr("Review with Codex…"), this, [this] {
        const auto *detail = qobject_cast<TechniqueDetail *>(m_pages->currentWidget());
        const int row = detail ? detail->currentRow() : m_gallery->currentRow();
        if (row >= 0)
            startReview(m_library.paperId(row));
        else
            showPapers();
    });
    codex->addSeparator();
    for (const bool probe : {false, true}) {
        auto *action = codex->addAction(probe ? tr("Test connection…") : tr("Settings…"));
        action->setMenuRole(QAction::NoRole);
        connect(action, &QAction::triggered, this, [this, probe] {
            CodexDialog dialog(m_library.settingsFolder(), probe, this);
            dialog.exec();
        });
    }
    m_progress = GalleryStyle::button({}, "quiet");
    m_progress->setAccessibleName(tr("Processing details"));
    statusBar()->addWidget(m_progress, 1);
    statusBar()->hide();
    connect(m_progress, &QPushButton::clicked, this, &MainWindow::showPapers);
    connect(m_gallery, &GalleryView::importRequested, this, &MainWindow::pickSources);
    connect(m_gallery, &GalleryView::papersRequested, this, &MainWindow::showPapers);
    connect(m_gallery, &GalleryView::authorsRequested, this, [this] { showAuthors(); });
    connect(&m_queue, &ImportQueue::progress, this, &MainWindow::setProgress);
    connect(&m_queue, &ImportQueue::published, this, [this](const QString &root, const QString &id) {
        if (root != m_library.folder())
            return;
        if (m_library.appendPublished(id))
            m_gallery->appendResults();
        else
            QMessageBox::warning(this, tr("Cannot index paper"), m_library.error());
    });
    connect(&m_queue, &ImportQueue::result, this, [this](bool, const QString &text) { setProgress(text); });
    connect(&m_queue, &QThread::finished, this, [this] {
        for (auto *action : m_switches + m_imports)
            action->setEnabled(true);
        m_gallery->setBusy(false);
    });
    m_detail = new TechniqueDetail(m_library);
    m_pages->addWidget(m_gallery);
    m_pages->addWidget(m_detail);
    connect(m_gallery, &GalleryView::requested, this, [this](int row) {
        m_detail->open(row, m_gallery->results());
        m_pages->setCurrentWidget(m_detail);
    });
    connect(m_gallery, &GalleryView::emptyAction, this, &MainWindow::handleEmpty);
    connect(m_detail, &TechniqueDetail::back, this, [this](int row) {
        m_pages->setCurrentWidget(m_gallery);
        m_gallery->refresh(row);
    });
    connect(m_detail, &TechniqueDetail::authorRequested, this, &MainWindow::showAuthors);
    connect(m_detail, &TechniqueDetail::tagRequested, this, [this](const QString &category, const QString &id) {
        m_pages->setCurrentWidget(m_gallery);
        m_gallery->filterTag(category, id);
    });
    m_library.restore();
    showLibrary();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_review.stop();
    QMainWindow::closeEvent(event);
}

void MainWindow::chooseLibrary(bool create)
{
    const auto message = create ? tr("Choose a new or empty library folder")
                                : tr("Choose the folder containing library.json");
    const auto folder = QFileDialog::getExistingDirectory(this, message);
    if (folder.isEmpty())
        return;
    if (m_library.open(folder, create))
        showLibrary();
    else
        QMessageBox::warning(this, tr("Could not open library"), m_library.error());
}

void MainWindow::showLibrary()
{
    m_review.stop();
    if (m_suggestion) {
        m_pages->removeWidget(m_suggestion);
        m_suggestion->deleteLater();
        m_suggestion = nullptr;
    }
    m_reveal->setEnabled(!m_library.folder().isEmpty());
    m_papers->setEnabled(m_reveal->isEnabled());
    for (auto *action : std::as_const(m_imports))
        action->setEnabled(m_reveal->isEnabled() && !m_queue.isRunning());
    setProgress({});
    for (const auto &record : PaperStore(m_library.folder()).records()) {
        if (record.value("pending").toBool()) {
            setProgress(tr("Unfinished imports · Open Papers to retry or resume"));
            break;
        }
    }
    m_pages->setCurrentWidget(m_gallery);
    m_gallery->reload();
    m_gallery->setBusy(m_queue.isRunning());
}

void MainWindow::handleEmpty()
{
    m_library.restore();
    showLibrary();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (m_queue.isRunning() || m_library.folder().isEmpty())
        return;
    for (const auto &url : event->mimeData()->urls()) {
        const QFileInfo file(url.toLocalFile());
        if (url.isLocalFile() && (file.isDir() || !file.suffix().compare("pdf", Qt::CaseInsensitive))) {
            event->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const auto &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths << url.toLocalFile();
    }
    if (!paths.isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        startImport(paths);
    }
}

void MainWindow::pickSources(bool directory)
{
    QStringList paths;
    if (directory) {
        const auto path = QFileDialog::getExistingDirectory(this, tr("Import a folder of PDFs"));
        if (!path.isEmpty())
            paths << path;
    } else {
        paths = QFileDialog::getOpenFileNames(this, tr("Import papers"), {}, tr("PDF files (*.pdf *.PDF)"));
    }
    if (!paths.isEmpty())
        startImport(paths);
}

void MainWindow::startImport(const QStringList &paths, const QStringList &jobs)
{
    if (m_queue.isRunning() || m_library.folder().isEmpty())
        return;
    const auto root = m_library.folder();
    const auto settings = CodexSettings::load(m_library.settingsFolder());
    const auto requests = m_queue.requestsForRetry(root, jobs);
    if (!paths.isEmpty() || !requests.isEmpty()) {
        QMessageBox consent(this);
        consent.setWindowTitle(tr("Import papers"));
        consent.setTextFormat(Qt::PlainText);
        QString details;
        if (paths.isEmpty()) {
            consent.setText(requests.size() == 1 ? tr("Send 1 paper to Codex for extraction?")
                                                 : tr("Send %1 papers to Codex for extraction?").arg(requests.size()));
            const auto local = jobs.size() - requests.size();
            if (local > 0)
                details = local == 1 ? tr("The gallery will also retry 1 saved analysis locally. ")
                                     : tr("The gallery will also retry %1 saved analyses locally. ").arg(local);
        } else {
            consent.setText(tr("Import %1 into %2?").arg(paths.size() > 1 ? tr("%1 selected items").arg(paths.size())
                            : QFileInfo(paths.first()).fileName(), QFileInfo(root).fileName()));
            details = tr("The app saves a local copy of each new PDF. Selected folders include all subfolders. ");
        }
        consent.setInformativeText(details + tr("For extraction, the app sends page text and images, "
                                               "the active vocabulary and extraction rules to Codex using your signed-in CLI. "
                                               "Your notes and other library records stay local."));
        consent.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
        consent.setDefaultButton(QMessageBox::Cancel);
        consent.button(QMessageBox::Ok)->setText(tr("Continue"));
        if (consent.exec() != QMessageBox::Ok)
            return;
    }
    for (auto *action : m_switches + m_imports)
        action->setEnabled(false);
    m_gallery->setBusy(true);
    setProgress(tr("Preparing import…"));
    m_queue.startImport(root, settings, paths, jobs, requests);
}

void MainWindow::showAuthors(const QString &id)
{
    AuthorDialog dialog(m_library, id, this);
    connect(&m_queue, &ImportQueue::published, &dialog, &AuthorDialog::reload);
    if (dialog.exec() == QDialog::Accepted) {
        m_pages->setCurrentWidget(m_gallery);
        m_gallery->showAuthor(dialog.selectedAuthor());
    }
}

void MainWindow::showPapers()
{
    PapersDialog dialog(m_library.folder(), m_queue, m_progress->toolTip(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!dialog.reviewPaperId().isEmpty())
        startReview(dialog.reviewPaperId());
    else if (!dialog.retryIds().isEmpty())
        startImport({}, dialog.retryIds());
}

void MainWindow::startReview(const QString &paperId)
{
    const auto error = m_review.start(paperId);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Cannot start review"), error);
}

void MainWindow::showSuggestion(int row, int figure, const QString &reason, bool &displayed)
{
    if (!isVisible() || QApplication::activeModalWidget() || QApplication::activePopupWidget())
        return;
    if (!m_suggestion) {
        m_suggestion = new TechniqueDetail(m_library, TechniqueDetail::Mode::Suggestion);
        m_suggestion->setObjectName("codexSuggestion");
        m_pages->addWidget(m_suggestion);
        connect(m_suggestion, &TechniqueDetail::back, this, [this] {
            m_pages->setCurrentWidget(m_previousPage);
            m_pages->removeWidget(m_suggestion);
            m_suggestion->deleteLater();
            m_suggestion = nullptr;
        });
    }
    if (m_pages->currentWidget() != m_suggestion)
        m_previousPage = m_pages->currentWidget();
    m_suggestion->open(row, {row}, figure, reason);
    m_pages->setCurrentWidget(m_suggestion);
    if (isMinimized())
        showNormal();
    raise();
    displayed = true;
}

QJsonObject MainWindow::reviewContext() const
{
    const auto id = m_review.paperId();
    const auto *detail = qobject_cast<TechniqueDetail *>(m_pages->currentWidget());
    const int row = detail ? detail->currentRow() : m_gallery->currentRow();
    const auto selected = m_library.paperId(row);
    auto filters = m_gallery->filterState();
    QJsonObject context{{"view", detail ? "technique" : filters.contains("rowCategory") ? "matrix" : "gallery"}};
    if (m_review.libraryTags()) {
        context.insert("filter", filters);
        if (!selected.isEmpty() && (detail || !filters.contains("rowCategory"))) {
            context.insert("paperId", selected);
            context.insert("techniqueId", m_library.technique(row).value("id").toString());
        }
        return context;
    }
    context.insert("paperId", selected);
    for (const QString side : {"include", "exclude"}) {
        auto terms = filters.value(side).toObject();
        terms.remove("year");
        terms.remove("venue");
        terms.remove("author");
        filters.insert(side, terms);
    }
    context.insert("filter", filters);
    if (!selected.isEmpty() && selected == id) {
        context.insert("techniqueId", m_library.technique(row).value("id"));
        if (detail) {
            const auto figure = m_library.figures(row).value(detail->figureIndex());
            context.insert("figureId", figure.value("id"));
            context.insert("figurePage", figure.value("page"));
        }
    }
    for (auto *papers : findChildren<PapersDialog *>()) {
        if (papers->isVisible())
            context = {{"view", "papers"}, {"paperId", papers->selectedPaperId()}};
    }
    PdfViewer *viewer = nullptr;
    for (auto *pdf : findChildren<PdfViewer *>()) {
        if (pdf->isVisible() && (!viewer || !viewer->isActiveWindow()))
            viewer = pdf;
    }
    if (viewer) {
        const int page = viewer->pageFor(m_library.folder() + "/papers/" + id + "/paper.pdf");
        if (viewer->isActiveWindow() && !page)
            return {{"outsideScope", true}};
        if (page) {
            if (viewer->isActiveWindow() && context.value("paperId") != id)
                context = {{"paperId", id}};
            if (viewer->isActiveWindow())
                context.insert("view", "pdf");
            context.insert("pdfPage", page);
        }
    }
    return context;
}

void MainWindow::setProgress(const QString &message)
{
    m_progress->setToolTip(message);
    const auto text = fontMetrics().elidedText(message.section('\n', 0, 0), Qt::ElideMiddle, width() - 180);
    m_progress->setText(QString(text).replace("&", "&&") + tr("    ·    View papers →"));
    statusBar()->setVisible(!message.isEmpty());
}
