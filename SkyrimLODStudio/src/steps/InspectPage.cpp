#include "InspectPage.h"
#include "../engine/Inspect.h"
#include "../formats/DdsImage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QPlainTextEdit>
#include <QImage>
#include <QPixmap>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QFontDatabase>
#include <QDir>
#include <QFileInfo>
#include <exception>

InspectPage::InspectPage(QWidget* parent)
    : StepPage("File inspector",
               "Open or drag in a .nif mesh, .dds texture or .bsa archive to examine its structure. Files are only read.", parent) {
    setAcceptDrops(true);
    auto* row = new QHBoxLayout;
    path_ = new QLineEdit;
    path_->setPlaceholderText("Choose a .nif, .dds or .bsa file, or drop one here");
    path_->setAcceptDrops(false); // let file drops reach the page instead of pasting a path as text
    auto* browse = new QPushButton("Open…");
    row->addWidget(path_, 1); row->addWidget(browse);
    body()->addLayout(row);

    auto* split = new QHBoxLayout;
    report_ = new QPlainTextEdit;
    report_->setReadOnly(true);
    report_->setLineWrapMode(QPlainTextEdit::NoWrap);
    report_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    preview_ = new QLabel;
    preview_->setFixedWidth(280);
    preview_->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    preview_->setWordWrap(true);
    preview_->hide();
    split->addWidget(report_, 1);
    split->addWidget(preview_);
    body()->addLayout(split, 1);

    connect(browse, &QPushButton::clicked, this, [this] {
        const auto f = QFileDialog::getOpenFileName(this, "Open NIF, DDS or BSA", path_->text(),
                                                    "Skyrim assets (*.nif *.dds *.bsa);;All files (*)");
        if (!f.isEmpty()) openFile(f);
    });
    connect(path_, &QLineEdit::returnPressed, this, [this] { openFile(path_->text()); });
}

void InspectPage::openFile(const QString& path) {
    path_->setText(QDir::toNativeSeparators(path));
    preview_->hide();
    const auto result = lod::inspectFile(path.toStdString());
    report_->setPlainText(QString::fromStdString(result.text));
    if (!result.ok || result.kind != "DDS") return;
    try {
        const auto img = DdsImageDecoder::decodeFirstMip(path.toStdString());
        QImage qi(img.pixels.data(), static_cast<int>(img.width), static_cast<int>(img.height),
                  static_cast<int>(img.width) * 4, QImage::Format_RGBA8888);
        preview_->setPixmap(QPixmap::fromImage(qi.copy()).scaled(264, 264, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        preview_->show();
    } catch (const std::exception& e) {
        preview_->setText(QString("No preview: ") + e.what());
        preview_->show();
    }
}

void InspectPage::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void InspectPage::dropEvent(QDropEvent* e) {
    const auto urls = e->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile()) openFile(urls.first().toLocalFile());
}
