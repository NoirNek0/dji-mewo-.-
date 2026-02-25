#include "AppearanceDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QFileDialog>
#include <QPixmap>
#include <QGroupBox>

AppearanceDialog::AppearanceDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("外观设置");
    setMinimumWidth(480);
    setStyleSheet("background:#1e1e2e; color:white;");

    QString groupStyle = "QGroupBox{color:white;border:1px solid #444;border-radius:4px;"
                         "margin-top:8px;padding-top:8px;}"
                         "QGroupBox::title{subcontrol-origin:margin;left:8px;}";
    QString actionBtnStyle = "QPushButton{background:#333;color:white;border:none;"
                             "padding:6px 12px;border-radius:3px;}"
                             "QPushButton:hover{background:#555;}";
    QString sliderStyle = "QSlider::groove:horizontal{height:6px;background:#333;border-radius:3px;}"
                          "QSlider::handle:horizontal{width:14px;height:14px;margin:-4px 0;"
                          "background:#00b4ff;border-radius:7px;}"
                          "QSlider::sub-page:horizontal{background:#00b4ff;border-radius:3px;}";

    // ── Panel transparency ────────────────────────────────────────────────────
    auto* alphaGroup = new QGroupBox("面板透明度", this);
    alphaGroup->setStyleSheet(groupStyle);
    auto* alphaRow = new QHBoxLayout(alphaGroup);

    m_alphaSlider = new QSlider(Qt::Horizontal, this);
    m_alphaSlider->setRange(0, 220);
    m_alphaSlider->setValue(220);   // default: nearly opaque
    m_alphaSlider->setStyleSheet(sliderStyle);

    m_alphaLabel = new QLabel("不透明", this);
    m_alphaLabel->setFixedWidth(52);
    m_alphaLabel->setAlignment(Qt::AlignCenter);

    alphaRow->addWidget(new QLabel("全透明", this));
    alphaRow->addWidget(m_alphaSlider, 1);
    alphaRow->addWidget(new QLabel("不透明", this));
    alphaRow->addWidget(m_alphaLabel);

    // ── Background presets ───────────────────────────────────────────────────
    auto* bgGroup = new QGroupBox("背景图片", this);
    bgGroup->setStyleSheet(groupStyle);
    auto* bgLayout = new QVBoxLayout(bgGroup);

    auto* presetRow = new QHBoxLayout;
    QString presetBtnStyle = "QPushButton{background:#2a2a3e;border:2px solid #444;"
                             "border-radius:4px;padding:2px;}"
                             "QPushButton:hover{border-color:#00b4ff;}";

    struct { const char* res; const char* label; } presets[] = {
        {":/preset1.png", "预设 1"},
        {":/preset2.png", "预设 2"},
        {":/preset3.png", "预设 3"},
    };
    for (auto& p : presets) {
        auto* btn = new QPushButton(this);
        QPixmap px(p.res);
        if (!px.isNull())
            btn->setIcon(QIcon(px.scaled(80, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        btn->setIconSize({80, 50});
        btn->setText(px.isNull() ? p.label : "");
        btn->setFixedSize(90, 60);
        btn->setStyleSheet(presetBtnStyle);
        QString path = p.res;
        connect(btn, &QPushButton::clicked, this, [this, path]{ onPresetClicked(path); });
        presetRow->addWidget(btn);
    }
    presetRow->addStretch();

    auto* browseBtn = new QPushButton("📁 导入图片...", this);
    auto* clearBtn  = new QPushButton("✕ 清除背景", this);
    browseBtn->setStyleSheet(actionBtnStyle);
    clearBtn->setStyleSheet(actionBtnStyle);

    auto* actionRow = new QHBoxLayout;
    actionRow->addWidget(browseBtn);
    actionRow->addWidget(clearBtn);
    actionRow->addStretch();

    bgLayout->addLayout(presetRow);
    bgLayout->addLayout(actionRow);

    // ── Close ─────────────────────────────────────────────────────────────────
    auto* closeBtn = new QPushButton("关闭", this);
    closeBtn->setStyleSheet(actionBtnStyle);
    closeBtn->setFixedWidth(80);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->addWidget(alphaGroup);
    mainLayout->addWidget(bgGroup);
    mainLayout->addWidget(closeBtn, 0, Qt::AlignRight);

    connect(m_alphaSlider, &QSlider::valueChanged, this, &AppearanceDialog::onAlphaChanged);
    connect(browseBtn, &QPushButton::clicked, this, &AppearanceDialog::onBrowseBackground);
    connect(clearBtn,  &QPushButton::clicked, this, &AppearanceDialog::onClearBackground);
    connect(closeBtn,  &QPushButton::clicked, this, &QDialog::accept);
}

void AppearanceDialog::setPanelAlpha(int alpha) {
    m_alphaSlider->setValue(alpha);
}

void AppearanceDialog::setCurrentBackground(const QString& /*path*/) {}

void AppearanceDialog::onAlphaChanged(int value) {
    int pct = (int)(value / 220.0 * 100 + 0.5);
    m_alphaLabel->setText(value == 0 ? "全透明" : value >= 220 ? "不透明" : QString("%1%").arg(pct));
    emit panelAlphaChanged(value);
}

void AppearanceDialog::onPresetClicked(const QString& path) {
    emit backgroundChanged(path);
}

void AppearanceDialog::onBrowseBackground() {
    QString f = QFileDialog::getOpenFileName(
        this, "选择背景图片", QString(),
        "图片文件 (*.png *.jpg *.jpeg *.bmp *.webp);;所有文件 (*)");
    if (!f.isEmpty())
        emit backgroundChanged(f);
}

void AppearanceDialog::onClearBackground() {
    emit backgroundChanged(QString());
}
