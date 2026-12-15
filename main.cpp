#include <QApplication>
#include "MainWindow.h"

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Skyrim LOD Studio");
    QApplication::setApplicationVersion(QString::fromLatin1(APP_VERSION));
    QApplication::setOrganizationName("SkyrimLODStudio");
    QApplication::setStyle("Fusion");
    MainWindow window;
    window.show();
    return app.exec();
}
