#pragma once

#include <QDialog>

class PdfViewer final : public QDialog
{
public:
    /*! Opens the stored document at a one-based PDF page in a separate window. */
    static void showPage(QWidget *parent, const QString &path, int page);

private:
    /*! Creates a disposable viewer for the selected source. */
    explicit PdfViewer(QWidget *parent);
};
