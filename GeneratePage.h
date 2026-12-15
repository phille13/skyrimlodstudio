#pragma once
#include "StepPage.h"
#include "../ProjectSettings.h"
class QLabel;
class GeneratePage : public StepPage {
    Q_OBJECT
public:
    explicit GeneratePage(const ProjectSettings& settings, QWidget* parent=nullptr);
    void refresh();
private:
    const ProjectSettings& settings_;
    QLabel* readiness_;
};
