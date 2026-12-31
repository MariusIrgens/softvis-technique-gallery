#pragma once

#include <QDialog>

class QPdfView;

class PdfViewer final : public QDialog
{
    Q_OBJECT

public:
    /*! Opens the stored document at a one-based PDF page in a separate window. */
    static void showPage(QWidget *parent, const QString &path, int page);

    /*! Returns the one-based page only when this viewer shows the approved PDF. */
    int pageFor(const QString &path) const;

private:
    /*! Creates a disposable viewer for the selected source. */
    explicit PdfViewer(QWidget *parent);

    QString m_path;
    QPdfView *m_view = nullptr;
};
