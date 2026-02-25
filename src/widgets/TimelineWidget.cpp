#include "TimelineWidget.h"
#include <QPainter>
#include <QMouseEvent>

TimelineWidget::TimelineWidget(QWidget* parent)
    : QWidget(parent)
{
    setFixedHeight(28);
    setAttribute(Qt::WA_TranslucentBackground);
    setCursor(Qt::PointingHandCursor);
}

void TimelineWidget::setPosition(qint64 ms) {
    if (m_seeking) return;   // ignore player updates while user is dragging
    if (m_position == ms) return;
    m_position = ms;
    update();
}

void TimelineWidget::setDuration(qint64 ms) {
    if (m_duration == ms) return;
    m_duration = ms;
    update();
}

qint64 TimelineWidget::xToMs(int x) const {
    if (m_duration <= 0 || width() <= 0) return 0;
    return qBound(0LL, (qint64)x * m_duration / width(), m_duration);
}

QString TimelineWidget::formatTime(qint64 ms) {
    int s = (int)(ms / 1000);
    int m = s / 60; s %= 60;
    int h = m / 60; m %= 60;
    if (h > 0)
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QString("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

void TimelineWidget::setPanelAlpha(int alpha) {
    m_panelAlpha = alpha;
    update();
}

void TimelineWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);

    // Widget background with adjustable alpha
    p.fillRect(rect(), QColor(17, 17, 17, m_panelAlpha));

    // Track background
    QRect track(0, 10, width(), 8);
    p.fillRect(track, QColor(50, 50, 60));

    // Filled portion
    if (m_duration > 0) {
        int filled = (int)((double)m_position / m_duration * width());
        p.fillRect(QRect(0, 10, filled, 8), QColor(0, 180, 255));

        // Thumb
        p.setBrush(Qt::white);
        p.setPen(Qt::NoPen);
        p.drawEllipse(filled - 6, 7, 12, 14);
    }

    // Time labels
    p.setPen(QColor(200, 200, 200));
    p.setFont(QFont("Sans", 8));
    p.drawText(4, height() - 4, formatTime(m_position));
    if (m_duration > 0) {
        QString total = formatTime(m_duration);
        p.drawText(width() - p.fontMetrics().horizontalAdvance(total) - 4,
                   height() - 4, total);
    }
}

void TimelineWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_seeking = true;
        m_position = xToMs(event->pos().x());
        update();
        emit seekRequested(m_position);
    }
}

void TimelineWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_seeking && (event->buttons() & Qt::LeftButton)) {
        m_position = xToMs(event->pos().x());
        update();
        emit seekRequested(m_position);
    }
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton)
        m_seeking = false;
}
