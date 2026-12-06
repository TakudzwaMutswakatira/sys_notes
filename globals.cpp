#include "globals.h"
#include <QSettings>

QString currentDir = "C:\\Users\\mutsw\\OneDrive\\Obsidian\\Librarium\\01 Ephemeral Notes\\";// Default

// if a folder was saved on a previous run, use it instead of the default.
// QSettings needs the organization/application name that main.cpp sets.
void loadCurrentDir()
{
    QSettings settings;
    currentDir = settings.value("currentDir", currentDir).toString();
}

// called by the "setdir" command
void saveCurrentDir()
{
    QSettings settings;
    settings.setValue("currentDir", currentDir);
}
