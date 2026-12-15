#include "GeneratePage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QGroupBox>
#include <QPushButton>
#include <QDir>
#include <QStringList>

GeneratePage::GeneratePage(const ProjectSettings& settings, QWidget* parent)
    : StepPage("Generation pipeline",
               "Status of each LOD generation stage. Stages are enabled only once they can produce game-valid output.", parent),
      settings_(settings) {
    readiness_ = new QLabel;
    readiness_->setWordWrap(true);
    readiness_->setObjectName("Info");
    body()->addWidget(readiness_);

    auto* group = new QGroupBox("Stages");
    auto* v = new QVBoxLayout(group);
    struct Stage { const char* name; const char* state; };
    for (const auto& s : {
        Stage{"NIF / DDS structural readers",           "Available — see File inspector"},
        Stage{"Texture atlas packing",                   "Engine core done — image output not yet wired"},
        Stage{"Mesh reduction (clustering)",             "Engine core done — needs NIF geometry import"},
        Stage{"Terrain LOD meshes and textures",         "Not implemented"},
        Stage{"Object LOD (references, rules, records)", "Not implemented — needs plugin and archive readers"},
        Stage{"Tree LOD and billboards",                 "Not implemented"},
        Stage{"Package output for a mod manager",        "Not implemented"} }) {
        auto* row = new QHBoxLayout;
        auto* name = new QLabel(s.name);
        auto* state = new QLabel(s.state);
        state->setObjectName("SideLabel");
        row->addWidget(name, 1); row->addWidget(state);
        v->addLayout(row);
    }
    body()->addWidget(group);

    auto* generate = new QPushButton("Generate LOD");
    generate->setEnabled(false);
    generate->setToolTip("Disabled: the generation stages above are not implemented yet, so this cannot produce valid LOD files.");
    body()->addWidget(generate, 0, Qt::AlignLeft);
    auto* info = new QLabel("Generation stays disabled on purpose, so the app never writes empty or invalid LOD files into your load order.");
    info->setWordWrap(true);
    info->setObjectName("Info");
    body()->addWidget(info);
    body()->addStretch();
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
}
