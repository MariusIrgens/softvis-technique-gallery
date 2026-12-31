#include "mainwindow.h"
#include "model/mcpserver.h"

#include <QApplication>

/*! Opens Technique Gallery and starts the Qt event loop. */
int main(int argc, char *argv[])
{
    if (argc == 2 && QByteArray(argv[1]) == "--mcp") {
        QCoreApplication app(argc, argv);
        McpServer server;
        return server.run();
    }
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Technique Gallery"));
    MainWindow window;
    window.show();
    return app.exec();
}
