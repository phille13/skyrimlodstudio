#pragma once
#include "StepPage.h"
#include "../ProjectSettings.h"
class QLineEdit;
class QLabel;
class GamePage : public StepPage {
    Q_OBJECT
public:
    explicit GamePage(ProjectSettings& settings, QWidget* parent=nullptr);
    void setPath(const QString& path);
signals:
    void validationChanged(bool valid);
private:
    ProjectSettings& settings_;
    QLineEdit* path_;
    QLabel* status_;
    void validatePath();
    void autoDetect();
};
