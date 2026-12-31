#include "mainwindow.h"

#include <QApplication>

/*! Opens Technique Gallery and starts the Qt event loop. */
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Technique Gallery"));
    MainWindow window;
    window.show();
    return app.exec();
}
