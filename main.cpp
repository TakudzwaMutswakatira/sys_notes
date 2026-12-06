#include "mainwindow.h"
#include "globals.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    // QSettings uses these two names to know where to store the saved folder
    a.setOrganizationName("sys_notes");
    a.setApplicationName("sys_notes");
    loadCurrentDir();   // use the folder from the last run (if any)
    MainWindow w;
    w.show();
    return a.exec();
}
