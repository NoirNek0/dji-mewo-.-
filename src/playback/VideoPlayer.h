#pragma once
#include <QObject>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoSink>
#include <QString>

// Wraps QMediaPlayer + QAudioOutput for a single camera stream.
class VideoPlayer : public QObject {
    Q_OBJECT
public:
    explicit VideoPlayer(QObject* parent = nullptr);
    ~VideoPlayer() override;

    void load(const QString& filePath);
    void setVideoSink(QVideoSink* sink);

    void play();
    void pause();
    void stop();
    void setPosition(qint64 ms);
    void setPlaybackRate(float rate);
    void setVolume(float volume); // 0.0 - 1.0

    qint64 position() const;
    qint64 duration() const;
    bool isPlaying() const;
    QString filePath() const { return m_filePath; }

    QMediaPlayer* mediaPlayer() { return m_player; }

signals:
    void positionChanged(qint64 ms);
    void durationChanged(qint64 ms);
    void playbackStateChanged(QMediaPlayer::PlaybackState state);
    void errorOccurred(const QString& message);

private:
    QMediaPlayer* m_player;
    QAudioOutput* m_audio;
    QString m_filePath;
};
