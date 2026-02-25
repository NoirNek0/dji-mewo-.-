#pragma once
#include <QMainWindow>
#include <QVector>
#include "playback/MediaFileScanner.h"
#include "playback/VideoPlayer.h"
#include "playback/SyncController.h"
#include "metadata/MetadataTypes.h"
#include "DeviceWatcher.h"

class VideoWidget;
class GpsMapWidget;
class TimelineWidget;
class CameraControlBar;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onOpenFolder();
    void onImportVideo();
    void onWriteToCard();
    void onAppearance();
    void onPanelAlphaChanged(int alpha);
    void onBackgroundChanged(const QString& imagePath);
    void onSegmentSelected(int index);
    void onPlayPause();
    void onStop();
    void onStepBack();
    void onStepForward();
    void onSeek(qint64 ms);
    void onSpeedChanged(float speed);
    void onVolumeChanged(float volume);
    void onMasterPositionChanged(qint64 ms);
    void onMasterDurationChanged(qint64 ms);
    void onDjiDriveDetected(const DjiDriveInfo& info);

private:
    void setupUi();
    void loadFolder(const QString& dir);
    void loadSegment(int index);

    VideoWidget*      m_frontWidget;
    VideoWidget*      m_rearWidget;
    GpsMapWidget*     m_mapWidget;
    TimelineWidget*   m_timeline;
    CameraControlBar* m_controlBar;

    VideoPlayer*    m_frontPlayer;
    VideoPlayer*    m_rearPlayer;
    SyncController* m_syncCtrl;

    DeviceWatcher* m_deviceWatcher = nullptr;

    QVector<MediaFilePair>   m_segments;
    QVector<CameraMetadata>  m_frontMeta;
    QVector<CameraMetadata>  m_rearMeta;
    int    m_currentSegment = -1;
    qint64 m_duration = 0;
    int    m_panelAlpha = 220;
    QString m_backgroundPath;
};
