#pragma once
#include <QWidget>
#include <QComboBox>
#include <QSlider>
#include <QPushButton>
#include <QLabel>

// Playback control bar: play/pause, speed, volume, segment selector.
class CameraControlBar : public QWidget {
    Q_OBJECT
public:
    explicit CameraControlBar(QWidget* parent = nullptr);

    void setSegments(const QStringList& segments);
    void setPlaying(bool playing);
    void setDuration(qint64 ms);
    void setPosition(qint64 ms);

signals:
    void playPauseClicked();
    void stopClicked();
    void stepBackClicked();
    void stepForwardClicked();
    void speedChanged(float speed);
    void volumeChanged(float volume);
    void segmentSelected(int index);
    void openFolderClicked();

private:
    QPushButton* m_openBtn;
    QComboBox*   m_segmentCombo;
    QPushButton* m_stopBtn;
    QPushButton* m_stepBackBtn;
    QPushButton* m_playBtn;
    QPushButton* m_stepFwdBtn;
    QComboBox*   m_speedCombo;
    QSlider*     m_volumeSlider;
    QLabel*      m_timeLabel;
};
