#pragma once
#include "StepPage.h"
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class InspectPage : public StepPage {
    Q_OBJECT
public:
    explicit InspectPage(QWidget* parent=nullptr);
    void openFile(const QString& path);
protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
private:
    QLineEdit* path_;
    QLabel* preview_;
    QPlainTextEdit* report_;
};
