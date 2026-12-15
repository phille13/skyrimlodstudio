#pragma once
#include <QMainWindow>
#include "ProjectSettings.h"
class QListWidget;
class QStackedWidget;
class QPushButton;
class GamePage;
class AssetsPage;
class GeneratePage;
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    ProjectSettings settings_;
    QListWidget* steps_;
    QStackedWidget* pages_;
    QPushButton* back_;
    QPushButton* next_;
    GeneratePage* generate_ = nullptr;
    void showStep(int index);
    void loadSettings();
    void saveSettings() const;
};
