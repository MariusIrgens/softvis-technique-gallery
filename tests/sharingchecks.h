#pragma once

#include <QObject>

class SharingChecks final : public QObject
{
    Q_OBJECT

private slots:
    /*! Verifies review projections, evidence bounds and rejection of private fields. */
    void reviewPaper();

    /*! Runs a real STDIO helper against a disposable gallery window when supplied. */
    void reviewConnection();

    /*! Calls the executable from separate local processes with no registered MCP server. */
    void galleryCommands();

    /*! Holds a render across revocation and verifies isolation of a new connection. */
    void reviewRevocation();
};
