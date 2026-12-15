#include "GamePage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>

GamePage::GamePage(ProjectSettings& settings, QWidget* parent)
    : StepPage("Game installation",
               "Select the Skyrim Special Edition / Anniversary Edition folder (the one containing SkyrimSE.exe and Data). "
               "The folder is only read; nothing in it is modified.", parent),
      settings_(settings) {
    auto* row = new QHBoxLayout;
    path_ = new QLineEdit;
    path_->setPlaceholderText("…/Steam/steamapps/common/Skyrim Special Edition");
    auto* browse = new QPushButton("Browse…");
    auto* detect = new QPushButton("Auto-detect");
    row->addWidget(path_, 1); row->addWidget(browse); row->addWidget(detect);
    status_ = new QLabel("Not checked");
    body()->addLayout(row);
    body()->addWidget(status_);
    body()->addStretch();
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto p = QFileDialog::getExistingDirectory(this, "Select Skyrim folder", path_->text());
        if (!p.isEmpty()) path_->setText(p);
    });
    connect(detect, &QPushButton::clicked, this, [this] { autoDetect(); });
    connect(path_, &QLineEdit::textChanged, this, [this] { validatePath(); });
    if (!settings_.gamePath.isEmpty()) path_->setText(settings_.gamePath);
}

void GamePage::setPath(const QString& path) { path_->setText(path); }

void GamePage::autoDetect() {
    QStringList candidates;
#ifdef Q_OS_WIN
    for (const char* key : {"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Bethesda Softworks\\Skyrim Special Edition",
                            "HKEY_LOCAL_MACHINE\\SOFTWARE\\Bethesda Softworks\\Skyrim Special Edition"}) {
        QSettings reg(QString::fromLatin1(key), QSettings::NativeFormat);
        candidates << reg.value("installed path").toString();
    }
    QSettings steam("HKEY_CURRENT_USER\\Software\\Valve\\Steam", QSettings::NativeFormat);
    const auto steamPath = steam.value("SteamPath").toString();
    if (!steamPath.isEmpty()) candidates << steamPath + "/steamapps/common/Skyrim Special Edition";
#endif
    for (const auto& drive : QDir::drives()) {
        const auto root = drive.absoluteFilePath();
        candidates << root + "Program Files (x86)/Steam/steamapps/common/Skyrim Special Edition"
                   << root + "SteamLibrary/steamapps/common/Skyrim Special Edition"
                   << root + "Steam/steamapps/common/Skyrim Special Edition"
                   << root + "Games/Skyrim Special Edition"
                   << root + "GOG Games/Skyrim Anniversary Edition"
                   << root + "Program Files (x86)/GOG Galaxy/Games/Skyrim Anniversary Edition";
    }
    for (const auto& c : candidates) {
        if (c.isEmpty()) continue;
        const QDir d(c);
        if (QFileInfo(d.filePath("SkyrimSE.exe")).isFile() && QFileInfo(d.filePath("Data")).isDir()) {
            path_->setText(QDir::toNativeSeparators(d.absolutePath()));
            return;
        }
    }
    status_->setStyleSheet("color:#e8b86a;");
    status_->setText("Could not find Skyrim automatically. Use Browse… to select the folder.");
}

void GamePage::validatePath() {
    const QString text = path_->text().trimmed();
    if (text.isEmpty()) {
        settings_.gamePath.clear(); settings_.dataPath.clear(); settings_.gameValidated = false;
        status_->setStyleSheet(""); status_->setText("Not checked");
        emit validationChanged(false);
        return;
    }
    const QDir d(text);
    const bool exe = QFileInfo(d.filePath("SkyrimSE.exe")).isFile();
    const bool data = QFileInfo(d.filePath("Data")).isDir();
    settings_.gamePath = d.absolutePath();
    settings_.dataPath = d.filePath("Data");
    settings_.gameValidated = exe && data;
    if (settings_.gameValidated) {
        status_->setStyleSheet("color:#8fe0b0;");
        status_->setText("✓ SkyrimSE.exe and Data directory found");
    } else {
        status_->setStyleSheet("color:#e8b86a;");
        status_->setText(!data ? "No Data folder found here. Select the folder containing SkyrimSE.exe and Data."
                               : "Data folder found, but SkyrimSE.exe is missing from this folder.");
    }
    emit validationChanged(settings_.gameValidated);
}
