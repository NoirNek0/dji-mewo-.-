#include "CameraControlBar.h"
#include <QHBoxLayout>
#include <QLabel>

static QString formatTime(qint64 ms) {
    int s = (int)(ms / 1000);
    int m = s / 60; s %= 60;
    int h = m / 60; m %= 60;
    if (h > 0)
        return QString("%1:%2:%3").arg(h).arg(m,2,10,QChar('0')).arg(s,2,10,QChar('0'));
    return QString("%1:%2").arg(m,2,10,QChar('0')).arg(s,2,10,QChar('0'));
}

CameraControlBar::CameraControlBar(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setStyleSheet("background: rgba(30,30,46,220); color: white;");
    setFixedHeight(40);

    m_openBtn       = new QPushButton("📂 打开", this);
    m_importBtn     = new QPushButton("🎬 导入视频", this);
    m_writeBtn      = new QPushButton("💾 写入相机", this);
    m_appearanceBtn = new QPushButton("⚙ 杂项", this);
    m_segmentCombo = new QComboBox(this);
    m_stopBtn      = new QPushButton("⏹", this);
    m_stepBackBtn  = new QPushButton("⏮", this);
    m_playBtn      = new QPushButton("▶", this);
    m_stepFwdBtn   = new QPushButton("⏭", this);
    m_speedCombo   = new QComboBox(this);
    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_timeLabel    = new QLabel("00:00 / 00:00", this);

    m_speedCombo->addItems({"0.25x","0.5x","1x","1.5x","2x"});
    m_speedCombo->setCurrentIndex(2);
    m_speedCombo->setFixedWidth(60);

    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(80);
    m_volumeSlider->setFixedWidth(80);

    m_segmentCombo->setMinimumWidth(120);
    m_timeLabel->setStyleSheet("color: #aaa; font-size: 11px;");

    QString btnStyle = "QPushButton { background: #333; color: white; border: none; "
                       "padding: 4px 8px; border-radius: 3px; }"
                       "QPushButton:hover { background: #555; }";
    for (auto* btn : {m_openBtn, m_importBtn, m_writeBtn, m_appearanceBtn, m_stopBtn, m_stepBackBtn, m_playBtn, m_stepFwdBtn})
        btn->setStyleSheet(btnStyle);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 2, 6, 2);
    layout->setSpacing(4);
    layout->addWidget(m_openBtn);
    layout->addWidget(m_importBtn);
    layout->addWidget(m_writeBtn);
    layout->addWidget(m_appearanceBtn);
    layout->addWidget(m_segmentCombo);
    layout->addStretch();
    layout->addWidget(m_stopBtn);
    layout->addWidget(m_stepBackBtn);
    layout->addWidget(m_playBtn);
    layout->addWidget(m_stepFwdBtn);
    layout->addStretch();
    layout->addWidget(new QLabel("速度:", this));
    layout->addWidget(m_speedCombo);
    layout->addWidget(new QLabel("音量:", this));
    layout->addWidget(m_volumeSlider);
    layout->addWidget(m_timeLabel);

    connect(m_openBtn,       &QPushButton::clicked, this, &CameraControlBar::openFolderClicked);
    connect(m_importBtn,     &QPushButton::clicked, this, &CameraControlBar::importVideoClicked);
    connect(m_writeBtn,      &QPushButton::clicked, this, &CameraControlBar::writeToCardClicked);
    connect(m_appearanceBtn, &QPushButton::clicked, this, &CameraControlBar::appearanceClicked);
    connect(m_playBtn,      &QPushButton::clicked, this, &CameraControlBar::playPauseClicked);
    connect(m_stopBtn,      &QPushButton::clicked, this, &CameraControlBar::stopClicked);
    connect(m_stepBackBtn,  &QPushButton::clicked, this, &CameraControlBar::stepBackClicked);
    connect(m_stepFwdBtn,   &QPushButton::clicked, this, &CameraControlBar::stepForwardClicked);

    connect(m_segmentCombo, static_cast<void(QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &CameraControlBar::segmentSelected);

    connect(m_speedCombo, static_cast<void(QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
                static const float speeds[] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f};
                emit speedChanged(speeds[idx]);
            });

    connect(m_volumeSlider, &QSlider::valueChanged,
            this, [this](int v) { emit volumeChanged(v / 100.0f); });
}

void CameraControlBar::setSegments(const QStringList& segments) {
    m_segmentCombo->blockSignals(true);
    m_segmentCombo->clear();
    m_segmentCombo->addItems(segments);
    m_segmentCombo->blockSignals(false);
}

void CameraControlBar::setPlaying(bool playing) {
    m_playBtn->setText(playing ? "⏸" : "▶");
}

void CameraControlBar::setPanelAlpha(int alpha) {
    setStyleSheet(QString("background: rgba(30,30,46,%1); color: white;").arg(alpha));
}

void CameraControlBar::setDuration(qint64 ms) {
    Q_UNUSED(ms)
}

void CameraControlBar::setPosition(qint64 posMs) {
    Q_UNUSED(posMs)
}
