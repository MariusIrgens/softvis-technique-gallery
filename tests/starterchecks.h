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

    /*! Checks automatic assignments, protected edits, backups and repeat opens. */
    void automaticVocabulary();

    /*! Checks popup colors for both editable and fixed selectors on a dark palette. */
    void lightDropdowns();

    /*! Reopens a moved library and checks locking and failed switches. */
    void portableLibrary();

    /*! Exercises isolated page requests, two vector crops, recovery and source navigation. */
    void extractPaper();

    /*! Retries a mix of failed imports with one confirmation, leaving unrelated jobs untouched. */
    void retryFailedImports();

    /*! Rejects partial responses, invalid references and out-of-bounds crops. */
    void checkContract();

    /*! Checks combinations, sample handling, unknowns and counts against existing records. */
    void exploreTags();

    /*! Exercises the sidebar, search, count selector, matrix drill-down and detail return. */
    void browseTags();

    /*! Verifies review projections, evidence bounds and rejection of private fields. */
    void reviewPaper();

    /*! Runs a real STDIO helper against a disposable gallery window when supplied. */
    void reviewConnection();

    /*! Calls the executable from separate local processes with no registered MCP server. */
    void galleryCommands();

    /*! Holds a render across revocation and verifies isolation of a new connection. */
    void reviewRevocation();

    /*! Checks PDF text extraction, vector rendering and navigation to a figure. */
    void pdfProcessingAndNavigation();

private:
    /*! Installs a temporary CLI that records the request and emits the given extraction result. */
    static bool simulateCli(const QString &path, const QJsonObject &reply, const QByteArray &end);
};
