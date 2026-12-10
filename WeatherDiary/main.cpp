#include <QApplication>
#include <QCoreApplication>
#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("Justake206");
    QCoreApplication::setApplicationName("WeatherDiary");

    MainWindow window;
    window.show();
    return app.exec();
}