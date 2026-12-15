#include "GeneratePage.h"
#include "../engine/LodGenerator.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QGroupBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <QDir>
#include <QStringList>
#include <QThread>
#include <QMetaObject>

GeneratePage::GeneratePage(const ProjectSettings& settings, QWidget* parent)
    : StepPage("Generation pipeline",
               "Build isolated Object & Billboard LOD meshes and texture atlases into your output folder.", parent),
      settings_(settings) {
    readiness_ = new QLabel;
    readiness_->setWordWrap(true);
    readiness_->setObjectName("Info");
    body()->addWidget(readiness_);

    auto* group = new QGroupBox("LOD Modules");
    auto* v = new QVBoxLayout(group);
    objLodCheck_ = new QCheckBox("Object LOD meshes & texture atlas (.bto + .dds)");
    objLodCheck_->setChecked(true);
    billboardCheck_ = new QCheckBox("Tree / distant object billboards");
    billboardCheck_->setChecked(true);
    v->addWidget(objLodCheck_);
    v->addWidget(billboardCheck_);
    body()->addWidget(group);

    auto* row = new QHBoxLayout;
    generateBtn_ = new QPushButton("Generate LOD");
    generateBtn_->setEnabled(false);
    row->addWidget(generateBtn_, 0, Qt::AlignLeft);
    row->addStretch();
    body()->addLayout(row);

    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setPlaceholderText("Generation log will appear here...");
    body()->addWidget(logView_, 1);

    connect(generateBtn_, &QPushButton::clicked, this, &GeneratePage::startGeneration);
    refresh();
}

void GeneratePage::refresh() {
    QStringList lines;
    if (settings_.gameValidated)
        lines << QString("✓ Game folder: ") + QDir::toNativeSeparators(settings_.gamePath);
    else
        lines << QString("• Game folder: not set (step 1)");

    if (!settings_.outputPath.isEmpty())
        lines << QString("✓ Output folder: ") + QDir::toNativeSeparators(settings_.outputPath);
    else
        lines << QString("• Output folder: not set (step 2)");

    readiness_->setText(lines.join('\n'));
    generateBtn_->setEnabled(!running_ && settings_.gameValidated && !settings_.outputPath.isEmpty());
}

void GeneratePage::startGeneration() {
    if (running_ || !settings_.gameValidated || settings_.outputPath.isEmpty()) return;
    running_ = true;
    generateBtn_->setEnabled(false);
    logView_->clear();
    logView_->appendPlainText("Starting Skyrim LOD Studio generation...");

    lod::LodGenOptions opts;
    opts.gamePath = settings_.gamePath.toStdString();
    opts.dataPath = settings_.dataPath.toStdString();
    opts.outputPath = settings_.outputPath.toStdString();
    opts.generateObjectLod = objLodCheck_->isChecked();
    opts.generateBillboards = billboardCheck_->isChecked();

    auto* worker = QThread::create([this, opts]() {
        const auto result = lod::runLodGeneration(opts, [this](const std::string& msg) {
            const QString line = QString::fromStdString(msg);
            QMetaObject::invokeMethod(this, [this, line]() {
                logView_->appendPlainText(line);
            }, Qt::QueuedConnection);
        });

        QMetaObject::invokeMethod(this, [this, result]() {
            running_ = false;
            refresh();
            if (result.ok) {
                logView_->appendPlainText("\nOutput ready to zip/install in your mod manager.");
            }
        }, Qt::QueuedConnection);
    });

    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}
