#pragma once

#include <QObject>

class LibraryChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Checks term validation and that invalid edits leave the paper intact. */
    void validateTags();

    /*! Reopens a moved library and checks locking and failed switches. */
    void portableLibrary();

    /*! Checks automatic assignments, protected edits, backups and repeat opens. */
    void automaticVocabulary();

    /*! Checks first use and upgrading a library that contained the retired example. */
    void emptyAndLegacyLibraries();

    /*! Checks full bylines, spelling variants, missing names and papers without cards. */
    void authorPublications();

    /*! Checks combinations, publication filters, unknowns and counts against existing records. */
    void exploreTags();
};
