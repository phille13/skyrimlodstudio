#pragma once
#include "StepPage.h"
#include "../ProjectSettings.h"

class QLabel;
class QPushButton;
class QPlainTextEdit;
class QCheckBox;

class GeneratePage : public StepPage {
    Q_OBJECT
public:
    explicit GeneratePage(const ProjectSettings& settings, QWidget* parent = nullptr);
    void refresh();

private:
    void startGeneration();

    const ProjectSettings& settings_;
    QLabel* readiness_ = nullptr;
    QPushButton* generateBtn_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;
    QCheckBox* objLodCheck_ = nullptr;
    QCheckBox* billboardCheck_ = nullptr;
    bool running_ = false;
};
