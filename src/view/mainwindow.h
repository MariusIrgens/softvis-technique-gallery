#pragma once

#include "model/library/gallerylibrary.h"
#include "model/imports/importqueue.h"
#include "model/sharing/reviewserver.h"

#include <QMainWindow>

class GalleryView;
class QStackedWidget;
class QPushButton;
class TechniqueDetail;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    /*! Opens the selected library using an optional isolated settings directory. */
    explicit MainWindow(const QString &settingsFolder = {}, QWidget *parent = nullptr);

protected:
    /*! Revokes the active review even if other windows remain open. */
    void closeEvent(QCloseEvent *event) override;

    /*! Accepts local PDF and folder drops while the library is idle. */
    void dragEnterEvent(QDragEnterEvent *event) override;

    /*! Confirms the scope of a drop before copying anything. */
    void dropEvent(QDropEvent *event) override;

private:
    /*! Opens the file or directory picker. */
    void pickSources(bool directory);

    /*! Explains the request and starts a single background batch. */
    void startImport(const QStringList &paths, const QStringList &jobs = {});

    /*! Browses all publications, optionally starting on one name from a byline. */
    void showAuthors(const QString &id = {});

    /*! Shows committed results and recovery options for unfinished jobs. */
    void showPapers();

    /*! Offers a single published paper and reports connection conflicts. */
    void startReview(const QString &paperId);

    /*! Describes the visible selection without search strings, drafts or paths. */
    QJsonObject reviewContext() const;

    /*! Shows a temporary recommendation without replacing the current card, filters or editor. */
    void showSuggestion(int row, int figure, const QString &reason, bool &displayed);

    /*! Updates the compact progress button and its full description. */
    void setProgress(const QString &message);

    /*! Asks for a new or existing library directory. */
    void chooseLibrary(bool create);

    /*! Displays the active library after a successful switch or first launch. */
    void showLibrary();

    /*! Retries opening the saved library. */
    void handleEmpty();

    GalleryLibrary m_library;
    ReviewServer m_review;
    ImportQueue m_queue;
    QPushButton *m_progress;
    QList<QAction *> m_switches;
    QList<QAction *> m_imports;
    QAction *m_papers;
    QStackedWidget *m_pages;
    GalleryView *m_gallery;
    TechniqueDetail *m_detail;
    TechniqueDetail *m_suggestion = nullptr;
    QWidget *m_previousPage = nullptr;
    QAction *m_reveal;
};
