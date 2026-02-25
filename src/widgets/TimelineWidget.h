#pragma once
#include <QWidget>

// Playback timeline / progress bar with click-to-seek support.
class TimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget* parent = nullptr);

    void setPosition(qint64 ms);
    void setDuration(qint64 ms);

signals:
    void seekRequested(qint64 ms);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    qint64 m_position = 0;
    qint64 m_duration = 0;
    bool m_seeking = false;

    qint64 xToMs(int x) const;
    static QString formatTime(qint64 ms);
};
