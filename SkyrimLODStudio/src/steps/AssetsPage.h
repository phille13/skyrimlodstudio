#pragma once
#include "StepPage.h"
#include "../ProjectSettings.h"
#include <atomic>
#include <memory>
class QLineEdit;
class QLabel;
class QPushButton;
class QPlainTextEdit;
namespace lod { struct DataScanResult; }
class AssetsPage : public StepPage {
    Q_OBJECT
public:
    explicit AssetsPage(ProjectSettings& settings, QWidget* parent=nullptr);
    ~AssetsPage() override;
    void setOutputPath(const QString& path);
private:
    ProjectSettings& settings_;
    QLineEdit* path_;
    QLabel* summary_;
    QPushButton* scan_;
    QPlainTextEdit* plugins_;
    std::shared_ptr<std::atomic<bool>> cancel_;
    void startScan();
    void showScan(const lod::DataScanResult& result);
};
