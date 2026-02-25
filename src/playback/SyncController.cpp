#include "SyncController.h"
#include <QDebug>

SyncController::SyncController(QObject* parent)
    : QObject(parent)
{
    m_syncTimer.setInterval(kSyncIntervalMs);
    connect(&m_syncTimer, &QTimer::timeout, this, &SyncController::onSyncTick);
}

void SyncController::addPlayer(VideoPlayer* player, qint64 startOffsetMs) {
    SyncedPlayer sp;
    sp.player = player;
    sp.startOffsetMs = startOffsetMs;
    m_players.append(sp);

    if (m_players.size() == 1) {
        // Primary player drives position/duration signals
        connect(player, &VideoPlayer::positionChanged,
                this, &SyncController::masterPositionChanged);
        connect(player, &VideoPlayer::durationChanged,
                this, &SyncController::masterDurationChanged);
    }
}

void SyncController::clear() {
    stop();
    m_players.clear();
}

void SyncController::play() {
    for (auto& sp : m_players)
        sp.player->play();
    m_syncTimer.start();
}

void SyncController::pause() {
    m_syncTimer.stop();
    for (auto& sp : m_players)
        sp.player->pause();
}

void SyncController::stop() {
    m_syncTimer.stop();
    for (auto& sp : m_players)
        sp.player->stop();
}

void SyncController::seekTo(qint64 masterPositionMs) {
    for (auto& sp : m_players) {
        qint64 target = masterPositionMs - sp.startOffsetMs;
        if (target < 0) target = 0;
        sp.player->setPosition(target);
    }
}

void SyncController::setPlaybackRate(float rate) {
    m_rate = rate;
    for (auto& sp : m_players)
        sp.player->setPlaybackRate(rate);
}

qint64 SyncController::masterPosition() const {
    if (m_players.isEmpty()) return 0;
    return m_players.first().player->position();
}

qint64 SyncController::masterDuration() const {
    if (m_players.isEmpty()) return 0;
    return m_players.first().player->duration();
}

void SyncController::onSyncTick() {
    if (m_players.size() < 2) return;

    qint64 masterPos = m_players.first().player->position();

    for (int i = 1; i < m_players.size(); ++i) {
        auto& sp = m_players[i];
        qint64 expectedPos = masterPos - sp.startOffsetMs;
        if (expectedPos < 0) expectedPos = 0;

        qint64 actualPos = sp.player->position();
        qint64 drift = qAbs(actualPos - expectedPos);

        if (drift > kDriftThresholdMs) {
            qDebug() << "SyncController: correcting drift" << drift << "ms on player" << i;
            sp.player->setPosition(expectedPos);
        }
    }
}
