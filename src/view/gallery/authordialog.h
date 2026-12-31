#pragma once

#include "model/library/authorindex.h"

#include <QDialog>

class GalleryLibrary;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;

class AuthorDialog final : public QDialog
{
    Q_OBJECT

public:
    /*! Opens a searchable directory of the whole library at an optional byline name. */
    AuthorDialog(const GalleryLibrary &library, const QString &id, QWidget *parent);

    /*! Updates publication counts when another import finishes. */
    void reload();

    /*! Returns the selected author filter ID or an empty string for no match. */
    QString selectedAuthor() const;

private:
    /*! Lists matching names and retains the preferred author when possible. */
    void showNames(const QString &preferred);

    /*! Shows the selected author's papers and counts, including zero-card publications. */
    void showPapers();

    /*! Resolves the selected paper's local PDF through the open library. */
    QString selectedPdf() const;

    const GalleryLibrary &m_library;
    AuthorIndex m_index;
    QLineEdit *m_search;
    QTableWidget *m_names;
    QLabel *m_heading;
    QLabel *m_counts;
    QListWidget *m_papers;
    QPushButton *m_open;
    QPushButton *m_show;
};
