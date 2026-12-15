#pragma once
#include <QString>

struct ProjectSettings {
    QString gamePath;
    QString dataPath;
    QString outputPath;
    QString profileName = "Default";
    bool gameValidated = false;
};
