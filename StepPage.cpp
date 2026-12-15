#include "StepPage.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>

StepPage::StepPage(const QString& title, const QString& subtitle, QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(12);
    auto* heading = new QLabel(title);
    heading->setObjectName("PageTitle");
    auto* sub = new QLabel(subtitle);
    sub->setObjectName("PageSubtitle");
    sub->setWordWrap(true);
    layout->addWidget(heading);
    layout->addWidget(sub);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setObjectName("Separator");
    layout->addWidget(line);
    body_ = new QVBoxLayout;
    body_->setSpacing(12);
    body_->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(body_, 1);
}
