#include "VideoPlayer.h"
#include <QUrl>
#include <QDebug>

VideoPlayer::VideoPlayer(QObject* parent)
    : QObject(parent)
    , m_player(new QMediaPlayer(this))
    , m_audio(new QAudioOutput(this))
{
    m_player->setAudioOutput(m_audio);

    connect(m_player, &QMediaPlayer::positionChanged,
            this, &VideoPlayer::positionChanged);
    connect(m_player, &QMediaPlayer::durationChanged,
            this, &VideoPlayer::durationChanged);
    connect(m_player, &QMediaPlayer::playbackStateChanged,
            this, &VideoPlayer::playbackStateChanged);
    connect(m_player, &QMediaPlayer::errorOccurred,
            this, [this](QMediaPlayer::Error, const QString& msg) {
                emit errorOccurred(msg);
            });
}

VideoPlayer::~VideoPlayer() = default;

void VideoPlayer::load(const QString& filePath) {
    m_filePath = filePath;
    m_player->setSource(QUrl::fromLocalFile(filePath));
}

void VideoPlayer::setVideoSink(QVideoSink* sink) {
    m_player->setVideoSink(sink);
}

void VideoPlayer::play() {
    m_player->play();
}

void VideoPlayer::pause() {
    m_player->pause();
}

void VideoPlayer::stop() {
    m_player->stop();
}

void VideoPlayer::setPosition(qint64 ms) {
    m_player->setPosition(ms);
}

void VideoPlayer::setPlaybackRate(float rate) {
    m_player->setPlaybackRate(rate);
}

void VideoPlayer::setVolume(float volume) {
    m_audio->setVolume(volume);
}

qint64 VideoPlayer::position() const {
    return m_player->position();
}

qint64 VideoPlayer::duration() const {
    return m_player->duration();
}

bool VideoPlayer::isPlaying() const {
    return m_player->playbackState() == QMediaPlayer::PlayingState;
}
