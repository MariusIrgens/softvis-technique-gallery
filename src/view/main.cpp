#include "mainwindow.h"

#include <QApplication>

/*! Opens the starter window and starts the Qt event loop. */
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Visualization Starter"));

    MainWindow window;
    window.setWindowTitle(app.applicationName());
    window.resize(720, 480);
    window.show();
    return app.exec();
}
