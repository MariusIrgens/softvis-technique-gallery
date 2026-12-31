#pragma once

#include <QObject>

class GalleryChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Exercises the gallery, cover selection and tag editor across a restart. */
    void browseSample();

    /*! Checks author search, opening a paper without cards and byline navigation. */
    void browseAuthors();

    /*! Exercises the sidebar, search, count selector, matrix drill-down and detail return. */
    void browseTags();

    /*! Checks popup colors for both editable and fixed selectors on a dark palette. */
    void lightDropdowns();

    /*! Checks PDF text extraction, vector rendering and navigation to a figure. */
    void pdfProcessingAndNavigation();
};
