#include "AssetsPage.h"
#include "../engine/DataScan.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QFileDialog>
#include <QLabel>
#include <QGroupBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QDir>
#include <QMetaObject>
#include <thread>

AssetsPage::AssetsPage(ProjectSettings& settings, QWidget* parent)
    : StepPage("Assets & output",
               "Choose where generated files are written, then survey your Data folder. "
               "Output is always written to its own folder; source mods and archives are never touched.", parent),
      settings_(settings), cancel_(std::make_shared<std::atomic<bool>>(false)) {
    auto* label = new QLabel("Generated output folder");
    auto* row = new QHBoxLayout;
    path_ = new QLineEdit(settings_.outputPath);
    path_->setPlaceholderText("D:/Modding/SkyrimLOD_Output");
    auto* browse = new QPushButton("Browse…");
    row->addWidget(path_, 1); row->addWidget(browse);
    body()->addWidget(label);
    body()->addLayout(row);

    auto* group = new QGroupBox("Data folder survey");
    auto* gl = new QVBoxLayout(group);
    scan_ = new QPushButton("Scan Data folder");
    summary_ = new QLabel("Select your game folder in step 1, then scan.");
    summary_->setWordWrap(true);
    plugins_ = new QPlainTextEdit;
    plugins_->setReadOnly(true);
    plugins_->setPlaceholderText("Plugins found in Data will be listed here (alphabetical; this is not your load order).");
    gl->addWidget(scan_, 0, Qt::AlignLeft);
    gl->addWidget(summary_);
    gl->addWidget(plugins_, 1);
    body()->addWidget(group, 1);

    connect(path_, &QLineEdit::textChanged, this, [this](const QString& v) { settings_.outputPath = v; });
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto p = QFileDialog::getExistingDirectory(this, "Choose output folder", path_->text());
        if (!p.isEmpty()) path_->setText(QDir::toNativeSeparators(p));
    });
    connect(scan_, &QPushButton::clicked, this, [this] { startScan(); });
}

AssetsPage::~AssetsPage() { cancel_->store(true); }

void AssetsPage::setOutputPath(const QString& path) { path_->setText(path); }

void AssetsPage::startScan() {
    if (settings_.dataPath.isEmpty() || !settings_.gameValidated) {
        summary_->setText("Select a valid Skyrim folder in step 1 first.");
        return;
    }
    scan_->setEnabled(false);
    summary_->setText("Scanning… large installs can take a minute.");
    plugins_->clear();
    cancel_->store(false);
    const std::string data = settings_.dataPath.toStdString();
    QPointer<AssetsPage> self(this);
    auto cancel = cancel_;
    std::thread([self, data, cancel] {
        auto result = lod::scanDataFolder(data, cancel.get());
        if (cancel->load() || self.isNull()) return;
        QMetaObject::invokeMethod(self.data(), [self, result] {
            if (self) self->showScan(result);
        }, Qt::QueuedConnection);
    }).detach();
}

void AssetsPage::showScan(const lod::DataScanResult& r) {
    scan_->setEnabled(true);
    if (!r.error.empty()) { summary_->setText(QString::fromStdString(r.error)); return; }
    summary_->setText(QString("%1 plugins   •   %2 BSA archives   •   %3 loose meshes (.nif)   •   %4 loose textures (.dds)%5")
        .arg(r.plugins).arg(r.archives).arg(r.looseMeshes).arg(r.looseTextures)
        .arg(r.cancelled ? "   (scan cancelled)" : ""));
    QStringList names;
    for (const auto& n : r.pluginNames) names << QString::fromStdString(n);
    plugins_->setPlainText(names.join('\n'));
}
