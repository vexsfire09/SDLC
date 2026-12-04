#include <QApplication>
#include "ui/MainWindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Dvoinik");
    app.setApplicationDisplayName("Двойник");

    MainWindow window;
    window.show();
    return app.exec();
}
