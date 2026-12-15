#include "MainWindow.h"
#include "steps/GamePage.h"
#include "steps/AssetsPage.h"
#include "steps/GeneratePage.h"
#include "steps/InspectPage.h"
#include <QCloseEvent>
#include <QSettings>
#include <QStandardPaths>
#include <QDir>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QListWidget>
#include <QStackedWidget>
#include <QPushButton>
#include <QLabel>

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

MainWindow::MainWindow() {
    setWindowTitle("Skyrim LOD Studio");
    resize(1120, 720);
    loadSettings();
    auto* central=new QWidget; setCentralWidget(central);
    auto* outer=new QVBoxLayout(central); outer->setContentsMargins(0,0,0,0); outer->setSpacing(0);
    auto* header=new QWidget; header->setObjectName("Header");
    auto* hl=new QHBoxLayout(header); hl->setContentsMargins(24,16,24,16);
    auto* brand=new QLabel("SKYRIM  /  LOD STUDIO"); brand->setObjectName("Brand");
    auto* version=new QLabel(QString("INDEPENDENT LOD WORKBENCH  •  v%1").arg(QString::fromLatin1(APP_VERSION)));
    version->setObjectName("Version");
    hl->addWidget(brand); hl->addStretch(); hl->addWidget(version);
    outer->addWidget(header);
    auto* body=new QHBoxLayout; body->setContentsMargins(0,0,0,0); body->setSpacing(0);
    auto* sidebar=new QWidget; sidebar->setObjectName("Sidebar"); sidebar->setFixedWidth(245);
    auto* sl=new QVBoxLayout(sidebar); sl->setContentsMargins(16,24,16,16);
    auto* label=new QLabel("WORKFLOW"); label->setObjectName("SideLabel"); sl->addWidget(label);
    steps_=new QListWidget;
    for(const auto& s: {"01   Game installation","02   Assets & output","03   File inspector","04   Generation pipeline"})
        steps_->addItem(s);
    steps_->setCurrentRow(0); sl->addWidget(steps_); sl->addStretch();
    auto* status=new QLabel("ENGINE STATUS\nReaders and inspector ready.\nLOD generation not yet implemented.");
    status->setObjectName("SideStatus"); status->setWordWrap(true); sl->addWidget(status);
    pages_=new QStackedWidget;
    pages_->addWidget(new GamePage(settings_));
    pages_->addWidget(new AssetsPage(settings_));
    pages_->addWidget(new InspectPage);
    generate_=new GeneratePage(settings_);
    pages_->addWidget(generate_);
    body->addWidget(sidebar); body->addWidget(pages_,1); outer->addLayout(body,1);
    auto* footer=new QWidget; footer->setObjectName("Footer");
    auto* fl=new QHBoxLayout(footer); fl->setContentsMargins(20,12,20,12);
    auto* footnote=new QLabel("No source files are modified. Output is isolated.");
    back_=new QPushButton("Back"); next_=new QPushButton("Continue");
    back_->setEnabled(false); fl->addWidget(footnote); fl->addStretch(); fl->addWidget(back_); fl->addWidget(next_);
    outer->addWidget(footer);
    connect(steps_,&QListWidget::currentRowChanged,this,&MainWindow::showStep);
    connect(back_,&QPushButton::clicked,this,[this]{showStep(steps_->currentRow()-1);});
    connect(next_,&QPushButton::clicked,this,[this]{
        if(steps_->currentRow()==pages_->count()-1) close();
        else showStep(steps_->currentRow()+1);
    });
    setStyleSheet(R"(
      QMainWindow,QWidget { background:#11151b; color:#e7eaf0; font-family:"Segoe UI"; font-size:10pt; }
      #Header { background:#171d26; border-bottom:1px solid #293342; }
      #Brand { font-size:17pt; font-weight:800; letter-spacing:2px; color:#e9edf5; }
      #Version,#SideLabel { color:#8d9bad; font-size:8pt; font-weight:700; letter-spacing:1px; }
      #Sidebar { background:#151b23; border-right:1px solid #293342; }
      QListWidget { background:transparent; border:0; outline:0; }
      QListWidget::item { padding:14px 10px; color:#aab5c4; border-radius:6px; }
      QListWidget::item:selected { background:#263b36; color:#8fe0b0; }
      #SideStatus,#Info { background:#1b2630; border:1px solid #30404e; border-radius:8px; padding:12px; color:#aebdca; }
      #PageTitle { font-size:23pt; font-weight:750; color:#f0f3f8; }
      #PageSubtitle { color:#a0adbd; font-size:10pt; }
      #Separator { color:#2b3745; }
      #Footer { background:#171d26; border-top:1px solid #293342; }
      QPushButton { background:#263b36; border:1px solid #3c6855; border-radius:6px; padding:9px 18px; color:#dff8e9; font-weight:650; }
      QPushButton:hover { background:#315044; }
      QPushButton:disabled { background:#202832; border-color:#303945; color:#697686; }
      QLineEdit { background:#0d1117; border:1px solid #344252; border-radius:6px; padding:10px; selection-background-color:#37634e; }
      QGroupBox { border:1px solid #344252; border-radius:8px; margin-top:12px; padding:14px; font-weight:700; }
      QGroupBox::title { subcontrol-origin:margin; left:12px; padding:0 6px; }
      QCheckBox { spacing:10px; padding:7px; color:#c6d0dc; }
      QPlainTextEdit { background:#0d1117; border:1px solid #344252; border-radius:6px; padding:8px; selection-background-color:#37634e; }
      QToolTip { background:#1b2630; color:#e7eaf0; border:1px solid #344252; }
    )");
}
void MainWindow::showStep(int index) {
    if(index<0 || index>=pages_->count()) return;
    steps_->setCurrentRow(index);
    pages_->setCurrentIndex(index);
    back_->setEnabled(index>0);
    next_->setText(index==pages_->count()-1 ? "Finish" : "Continue");
    if(index==pages_->count()-1 && generate_) generate_->refresh();
}

void MainWindow::loadSettings() {
    QSettings q;
    settings_.gamePath=q.value("gamePath").toString();
    settings_.outputPath=q.value("outputPath").toString();
    if(settings_.outputPath.isEmpty())
        settings_.outputPath=QDir::toNativeSeparators(
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+"/SkyrimLODStudio_Output");
    restoreGeometry(q.value("geometry").toByteArray());
}

void MainWindow::saveSettings() const {
    QSettings q;
    q.setValue("gamePath",settings_.gamePath);
    q.setValue("outputPath",settings_.outputPath);
    q.setValue("geometry",saveGeometry());
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveSettings();
    QMainWindow::closeEvent(event);
}
