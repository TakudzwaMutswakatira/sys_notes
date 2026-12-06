#pragma once
#include <QString>


// The selected folder, shared across the project
extern QString currentDir;

enum OutputKind { OutNormal, OutSuccess, OutError };

void loadCurrentDir();
void saveCurrentDir();
