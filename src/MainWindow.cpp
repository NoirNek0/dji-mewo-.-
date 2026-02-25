#include "MainWindow.h"
#include "widgets/VideoWidget.h"
#include "widgets/GpsMapWidget.h"
#include "widgets/TimelineWidget.h"
#include "widgets/CameraControlBar.h"
#include "widgets/WriteToCardDialog.h"
#include "widgets/AppearanceDialog.h"
#include "metadata/DjiMetadataParser.h"
#include "utils/TimestampSync.h"
#include <QSplitter>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QTimer>
#include <QDebug>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_frontPlayer(new VideoPlayer(this))
    , m_rearPlayer(new VideoPlayer(this))
    , m_syncCtrl(new SyncController(this))
{
    setWindowTitle("DJI Osmo Action Player");
    resize(1280, 800);
    setupUi();

    connect(m_syncCtrl, &SyncController::masterPositionChanged,
            this, &MainWindow::onMasterPositionChanged);
    connect(m_syncCtrl, &SyncController::masterDurationChanged,
            this, &MainWindow::onMasterDurationChanged);

    m_deviceWatcher = new DeviceWatcher(this);
    connect(m_deviceWatcher, &DeviceWatcher::djiDriveDetected,
            this, &MainWindow::onDjiDriveDetected);
    m_deviceWatcher->install();

    // Detect devices that were already connected before the app started
    QTimer::singleShot(0, m_deviceWatcher, &DeviceWatcher::scanExisting);
}

MainWindow::~MainWindow() = default;

void MainWindow::setupUi() {
    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_controlBar = new CameraControlBar(this);
    mainLayout->addWidget(m_controlBar);

    m_frontWidget = new VideoWidget("前摄 (Front)", this);
    m_rearWidget  = new VideoWidget("后摄 (Rear)",  this);

    auto* videoSplitter = new QSplitter(Qt::Horizontal, this);
    videoSplitter->addWidget(m_frontWidget);
    videoSplitter->addWidget(m_rearWidget);
    videoSplitter->setSizes({640, 640});

    m_mapWidget = new GpsMapWidget(this);
    m_mapWidget->setMinimumHeight(180);

    auto* vertSplitter = new QSplitter(Qt::Vertical, this);
    vertSplitter->addWidget(videoSplitter);
    vertSplitter->addWidget(m_mapWidget);
    vertSplitter->setSizes({500, 200});

    mainLayout->addWidget(vertSplitter, 1);

    m_timeline = new TimelineWidget(this);
    mainLayout->addWidget(m_timeline);

    connect(m_controlBar, &CameraControlBar::openFolderClicked,  this, &MainWindow::onOpenFolder);
    connect(m_controlBar, &CameraControlBar::importVideoClicked, this, &MainWindow::onImportVideo);
    connect(m_controlBar, &CameraControlBar::writeToCardClicked, this, &MainWindow::onWriteToCard);
    connect(m_controlBar, &CameraControlBar::appearanceClicked,  this, &MainWindow::onAppearance);
    connect(m_controlBar, &CameraControlBar::playPauseClicked,   this, &MainWindow::onPlayPause);
    connect(m_controlBar, &CameraControlBar::stopClicked,        this, &MainWindow::onStop);
    connect(m_controlBar, &CameraControlBar::stepBackClicked,    this, &MainWindow::onStepBack);
    connect(m_controlBar, &CameraControlBar::stepForwardClicked, this, &MainWindow::onStepForward);
    connect(m_controlBar, &CameraControlBar::speedChanged,       this, &MainWindow::onSpeedChanged);
    connect(m_controlBar, &CameraControlBar::volumeChanged,      this, &MainWindow::onVolumeChanged);
    connect(m_controlBar, &CameraControlBar::segmentSelected,    this, &MainWindow::onSegmentSelected);
    connect(m_timeline,   &TimelineWidget::seekRequested,        this, &MainWindow::onSeek);
}

void MainWindow::onOpenFolder() {
    QString dir = QFileDialog::getExistingDirectory(
        this, "选择视频文件夹", QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (dir.isEmpty()) return;
    loadFolder(dir);
}

void MainWindow::onImportVideo() {
    QStringList files = QFileDialog::getOpenFileNames(
        this, "导入视频文件", QString(),
        "视频文件 (*.mp4 *.MP4 *.mov *.MOV *.avi *.AVI *.mkv *.MKV);;所有文件 (*)");
    if (files.isEmpty()) return;

    m_syncCtrl->clear();
    m_segments.clear();
    m_frontMeta.clear();
    m_rearMeta.clear();

    QStringList segNames;
    for (int i = 0; i < files.size(); ++i) {
        MediaFilePair pair;
        pair.frontCamera = files[i];
        pair.segmentId   = QString::number(i + 1).rightJustified(4, '0');
        m_segments.append(pair);
        m_frontMeta.append(CameraMetadata{});
        m_rearMeta.append(CameraMetadata{});
        segNames << QFileInfo(files[i]).baseName();
    }

    m_controlBar->setSegments(segNames);
    loadSegment(0);
}

void MainWindow::onWriteToCard() {
    WriteToCardDialog dlg(this);
    dlg.exec();
}

void MainWindow::onAppearance() {
    AppearanceDialog dlg(this);
    dlg.setPanelAlpha(m_panelAlpha);
    dlg.setCurrentBackground(m_backgroundPath);
    connect(&dlg, &AppearanceDialog::panelAlphaChanged,  this, &MainWindow::onPanelAlphaChanged);
    connect(&dlg, &AppearanceDialog::backgroundChanged,  this, &MainWindow::onBackgroundChanged);
    dlg.exec();
}

void MainWindow::onPanelAlphaChanged(int alpha) {
    m_panelAlpha = alpha;
    m_controlBar->setPanelAlpha(alpha);
    m_frontWidget->setPanelAlpha(alpha);
    m_rearWidget->setPanelAlpha(alpha);
    m_mapWidget->setPanelAlpha(alpha);
    m_timeline->setPanelAlpha(alpha);
}

void MainWindow::onBackgroundChanged(const QString& imagePath) {
    m_backgroundPath = imagePath;
    if (imagePath.isEmpty()) {
        centralWidget()->setStyleSheet("background: #0d0d14;");
    } else {
        // Use QPalette so the background shows through transparent child widgets
        centralWidget()->setStyleSheet(
            QString("background-image: url(\"%1\"); background-position: center; "
                    "background-repeat: no-repeat; background-attachment: fixed;")
            .arg(imagePath));
    }
}

void MainWindow::onDjiDriveDetected(const DjiDriveInfo& info) {
    auto btn = QMessageBox::question(
        this,
        "检测到 DJI 设备",
        QString("检测到 %1（%2）\n是否自动加载视频文件夹？")
            .arg(info.modelName, info.drivePath),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (btn == QMessageBox::Yes)
        loadFolder(info.drivePath + "DCIM");
}

void MainWindow::loadFolder(const QString& dir) {
    MediaFileScanner scanner(dir);
    m_segments = scanner.scan();

    if (m_segments.isEmpty()) {
        setWindowTitle("DJI Osmo Action Player — 未找到视频文件");
        return;
    }

    m_frontMeta.clear();
    m_rearMeta.clear();
    QStringList segNames;
    for (const auto& seg : m_segments) {
        m_frontMeta.append(DjiMetadataParser::parse(seg.frontCamera));
        if (!seg.rearCamera.isEmpty())
            m_rearMeta.append(DjiMetadataParser::parse(seg.rearCamera));
        else
            m_rearMeta.append(CameraMetadata{});
        segNames << QString("片段 %1").arg(seg.segmentId);
    }

    m_controlBar->setSegments(segNames);
    loadSegment(0);
}

void MainWindow::loadSegment(int index) {
    if (index < 0 || index >= m_segments.size()) return;
    m_currentSegment = index;

    m_syncCtrl->clear();
    m_syncCtrl->addPlayer(m_frontPlayer, 0);

    const auto& seg = m_segments[index];
    m_frontPlayer->load(seg.frontCamera);
    m_frontPlayer->setVideoSink(m_frontWidget->videoWidget()->videoSink());

    qint64 rearOffset = 0;
    if (!seg.rearCamera.isEmpty()) {
        const auto& frontMeta = m_frontMeta[index];
        const auto& rearMeta  = m_rearMeta[index];
        if (frontMeta.recordingStart.isValid() && rearMeta.recordingStart.isValid())
            rearOffset = TimestampSync::offsetMs(frontMeta.recordingStart, rearMeta.recordingStart);

        m_rearPlayer->load(seg.rearCamera);
        m_rearPlayer->setVideoSink(m_rearWidget->videoWidget()->videoSink());
        m_syncCtrl->addPlayer(m_rearPlayer, rearOffset);
        m_rearWidget->setVisible(true);
    } else {
        m_rearWidget->setVisible(false);
    }

    const auto& frontMeta = m_frontMeta[index];
    if (frontMeta.hasGps())
        m_mapWidget->setGpsTrack(frontMeta.gpsTrack);
    else
        m_mapWidget->clearTrack();

    setWindowTitle(QString("DJI Osmo Action Player — %1").arg(seg.segmentId));
}

void MainWindow::onSegmentSelected(int index) {
    onStop();
    loadSegment(index);
}

void MainWindow::onPlayPause() {
    if (m_syncCtrl->masterPosition() == 0 && m_currentSegment < 0) return;
    bool playing = m_frontPlayer->isPlaying();
    if (playing) m_syncCtrl->pause();
    else         m_syncCtrl->play();
    m_controlBar->setPlaying(!playing);
}

void MainWindow::onStop() {
    m_syncCtrl->stop();
    m_controlBar->setPlaying(false);
}

void MainWindow::onStepBack() {
    m_syncCtrl->seekTo(qMax(0LL, m_syncCtrl->masterPosition() - 5000));
}

void MainWindow::onStepForward() {
    m_syncCtrl->seekTo(qMin(m_syncCtrl->masterDuration(), m_syncCtrl->masterPosition() + 5000));
}

void MainWindow::onSeek(qint64 ms)          { m_syncCtrl->seekTo(ms); }
void MainWindow::onSpeedChanged(float speed) { m_syncCtrl->setPlaybackRate(speed); }

void MainWindow::onVolumeChanged(float volume) {
    m_frontPlayer->setVolume(volume);
    m_rearPlayer->setVolume(0.0f);
}

void MainWindow::onMasterPositionChanged(qint64 ms) {
    m_timeline->setPosition(ms);
    if (m_currentSegment >= 0 && m_currentSegment < m_frontMeta.size()) {
        const auto& meta = m_frontMeta[m_currentSegment];
        if (meta.hasImu())
            m_frontWidget->updateImu(meta.imuAtOffset(ms));
    }
    m_mapWidget->setCurrentPosition(ms);
}

void MainWindow::onMasterDurationChanged(qint64 ms) {
    m_duration = ms;
    m_timeline->setDuration(ms);
}
