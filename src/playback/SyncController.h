#pragma once
#include <QObject>
#include <QTimer>
#include <QVector>
#include "VideoPlayer.h"

struct SyncedPlayer {
    VideoPlayer* player = nullptr;
    qint64 startOffsetMs = 0; // offset relative to primary player's timeline
};

// Manages synchronized playback of multiple VideoPlayers.
// The first player is the primary (master); others are slaves.
// A periodic timer checks for drift and corrects it.
class SyncController : public QObject {
    Q_OBJECT
public:
    explicit SyncController(QObject* parent = nullptr);

    void addPlayer(VideoPlayer* player, qint64 startOffsetMs = 0);
    void clear();

    void play();
    void pause();
    void stop();
    void seekTo(qint64 masterPositionMs);
    void setPlaybackRate(float rate);

    qint64 masterPosition() const;
    qint64 masterDuration() const;

    static constexpr qint64 kDriftThresholdMs = 50;
    static constexpr int kSyncIntervalMs = 200;

signals:
    void masterPositionChanged(qint64 ms);
    void masterDurationChanged(qint64 ms);

private slots:
    void onSyncTick();

private:
    QVector<SyncedPlayer> m_players;
    QTimer m_syncTimer;
    float m_rate = 1.0f;
};
