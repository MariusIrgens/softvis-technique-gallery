#include "mainwindow.h"
#include "model/sharing/gallerycommand.h"
#include "model/sharing/mcpserver.h"

#include <QApplication>

/*! Opens Technique Gallery and starts the Qt event loop. */
int main(int argc, char *argv[])
{
    const QByteArray mode = argc > 1 ? QByteArray(argv[1]) : QByteArray();
    if (mode == "gallery" || mode == "--help" || mode == "-h") {
        QCoreApplication app(argc, argv);
        GalleryCommand command;
        return command.run(app.arguments());
    }
    if (argc == 2 && mode == "--mcp") {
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
