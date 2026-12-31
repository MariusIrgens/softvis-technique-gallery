#pragma once

#include <QObject>

class StarterChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Exercises the gallery, cover selection and tag editor across a restart. */
    void browseSample();

    /*! Checks term validation and that invalid edits leave the paper intact. */
    void validateTags();

    /*! Reopens a moved library and checks locking and failed switches. */
    void portableLibrary();

    /*! Exercises isolated page requests, two vector crops, recovery and source navigation. */
    void extractPaper();

    /*! Rejects partial responses, invalid references and out-of-bounds crops. */
    void checkContract();

    /*! Checks PDF text extraction, vector rendering and navigation to a figure. */
    void pdfProcessingAndNavigation();
};
