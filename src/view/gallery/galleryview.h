#pragma once

#include <QJsonObject>
#include <QWidget>

class GalleryLibrary;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QSlider;
class QScrollArea;
class TagExplorer;
class TagMatrix;
class TagSidebar;

class GalleryView final : public QWidget
{
    Q_OBJECT
public:
    /*! Creates the searchable card grid and library controls. */
    GalleryView(const GalleryLibrary &library, QMenu *fileMenu, QWidget *parent = nullptr);

    /*! Shows a newly opened folder or the reason a folder could not be opened. */
    void reload();

    /*! Reapplies the query after an edit and restores the selected card. */
    void refresh(int row);

    /*! Returns the library rows in the visible result set. */
    QList<int> results() const;

    /*! Returns the selected library row or minus one for no selection. */
    int currentRow() const;

    /*! Shares active tag IDs and whether a query is present, excluding its text. */
    QJsonObject filterState() const;

    /*! Restricts results to techniques carrying the chosen term. */
    void filterTag(const QString &category, const QString &id);

    /*! Starts an unfiltered gallery search for all cards by one exact author. */
    void showAuthor(const QString &id);

    /*! Refreshes new cards while keeping the visible result and scroll position. */
    void appendResults();

    /*! Shows the import control only when the library can receive new files. */
    void setBusy(bool busy);

signals:
    /*! Requests the detail page for a library row. */
    void requested(int row);

    /*! Requests a retry after a failed open. */
    void emptyAction();

    /*! Requests the PDF or directory picker. */
    void importRequested(bool directory);

    /*! Opens the list of papers and active jobs. */
    void papersRequested();

    /*! Opens the library-wide author directory. */
    void authorsRequested();

protected:
    /*! Fits whole cards across the window as its size changes. */
    void resizeEvent(QResizeEvent *event) override;

private:
    /*! Updates counts, the sidebar and matrix from the same row selection. */
    void showTags(const TagExplorer &explorer);

    /*! Presents removable filters without expanding the minimum window width. */
    void showFilters(const TagExplorer &explorer);

    /*! Computes the column count and thumbnail geometry. */
    void layoutCards();

    const GalleryLibrary &m_library;
    QPushButton *m_location;
    QPushButton *m_import;
    QPushButton *m_papers;
    QPushButton *m_authors;
    QJsonObject m_filters;
    TagSidebar *m_sidebar;
    TagMatrix *m_matrix;
    QPushButton *m_tags;
    QPushButton *m_compare;
    QComboBox *m_unit;
    QScrollArea *m_chips;
    QPushButton *m_clear;
    QLineEdit *m_query;
    QLabel *m_count;
    QLabel *m_sizeLabel;
    QSlider *m_size;
    QListWidget *m_cards;
    QWidget *m_empty;
    QLabel *m_message;
    QPushButton *m_action;
    QList<int> m_results;
};
