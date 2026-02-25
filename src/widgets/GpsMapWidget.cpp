#include "GpsMapWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>

GpsMapWidget::GpsMapWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(150);
    setAttribute(Qt::WA_TranslucentBackground);
    setMouseTracking(true);
}

// Mercator projection: lat/lon -> tile coordinates at current zoom
QPointF GpsMapWidget::latLonToTile(double lat, double lon) const {
    double n = qPow(2.0, m_zoom);
    double x = (lon + 180.0) / 360.0 * n;
    double latRad = qDegreesToRadians(lat);
    double y = (1.0 - qLn(qTan(latRad) + 1.0 / qCos(latRad)) / M_PI) / 2.0 * n;
    return {x, y};
}

QPointF GpsMapWidget::tileToScreen(const QPointF& tile) const {
    double tileSize = 256.0;
    double dx = (tile.x() - m_center.x()) * tileSize + width() / 2.0;
    double dy = (tile.y() - m_center.y()) * tileSize + height() / 2.0;
    return {dx, dy};
}

void GpsMapWidget::setGpsTrack(const QVector<GpsPoint>& track) {
    m_track = track;
    m_currentIdx = -1;
    fitTrack();
    update();
}

void GpsMapWidget::clearTrack() {
    m_track.clear();
    m_currentIdx = -1;
    update();
}

void GpsMapWidget::setCurrentPosition(qint64 videoOffsetMs) {
    if (m_track.isEmpty()) return;
    int best = 0;
    for (int i = 1; i < m_track.size(); ++i) {
        if (m_track[i].videoOffsetMs <= videoOffsetMs)
            best = i;
        else
            break;
    }
    if (best != m_currentIdx) {
        m_currentIdx = best;
        update();
    }
}

void GpsMapWidget::fitTrack() {
    if (m_track.isEmpty()) return;
    double minLat = m_track[0].lat, maxLat = m_track[0].lat;
    double minLon = m_track[0].lon, maxLon = m_track[0].lon;
    for (const auto& p : m_track) {
        minLat = qMin(minLat, p.lat); maxLat = qMax(maxLat, p.lat);
        minLon = qMin(minLon, p.lon); maxLon = qMax(maxLon, p.lon);
    }
    double centerLat = (minLat + maxLat) / 2.0;
    double centerLon = (minLon + maxLon) / 2.0;

    // Auto-zoom: fit track in widget
    double spanLat = maxLat - minLat;
    double spanLon = maxLon - minLon;
    if (spanLat < 1e-6 && spanLon < 1e-6) {
        m_zoom = 16.0;
    } else {
        double span = qMax(spanLat, spanLon);
        m_zoom = qBound(2.0, (double)qFloor(qLn(360.0 / span) / qLn(2.0)), 19.0);
    }
    m_center = latLonToTile(centerLat, centerLon);
}

void GpsMapWidget::setPanelAlpha(int alpha) {
    m_panelAlpha = alpha;
    update();
}

void GpsMapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Background with adjustable alpha
    p.fillRect(rect(), QColor(26, 26, 46, m_panelAlpha));

    if (m_track.isEmpty()) {
        p.setPen(QColor(100, 100, 120));
        p.drawText(rect(), Qt::AlignCenter, "No GPS data");
        return;
    }

    drawGrid(p);
    drawTrack(p);
    drawCurrentPosition(p);
    drawScale(p);
}

void GpsMapWidget::drawGrid(QPainter& p) {
    p.setPen(QPen(QColor(50, 50, 80), 1));
    int step = 40;
    for (int x = 0; x < width(); x += step)
        p.drawLine(x, 0, x, height());
    for (int y = 0; y < height(); y += step)
        p.drawLine(0, y, width(), y);
}

void GpsMapWidget::drawTrack(QPainter& p) {
    if (m_track.size() < 2) return;

    // Draw track line
    QPen trackPen(QColor(0, 180, 255), 2);
    p.setPen(trackPen);

    QPointF prev = tileToScreen(latLonToTile(m_track[0].lat, m_track[0].lon));
    for (int i = 1; i < m_track.size(); ++i) {
        QPointF cur = tileToScreen(latLonToTile(m_track[i].lat, m_track[i].lon));
        p.drawLine(prev, cur);
        prev = cur;
    }

    // Start marker (green)
    QPointF start = tileToScreen(latLonToTile(m_track.first().lat, m_track.first().lon));
    p.setBrush(QColor(0, 220, 80));
    p.setPen(QPen(Qt::white, 1));
    p.drawEllipse(start, 5, 5);

    // End marker (orange)
    QPointF end = tileToScreen(latLonToTile(m_track.last().lat, m_track.last().lon));
    p.setBrush(QColor(255, 140, 0));
    p.drawEllipse(end, 5, 5);
}

void GpsMapWidget::drawCurrentPosition(QPainter& p) {
    if (m_currentIdx < 0 || m_currentIdx >= m_track.size()) return;
    const auto& gp = m_track[m_currentIdx];
    QPointF pos = tileToScreen(latLonToTile(gp.lat, gp.lon));

    // Pulsing red dot
    p.setBrush(QColor(255, 50, 50, 80));
    p.setPen(Qt::NoPen);
    p.drawEllipse(pos, 12, 12);

    p.setBrush(QColor(255, 50, 50));
    p.setPen(QPen(Qt::white, 1.5));
    p.drawEllipse(pos, 6, 6);

    // Coordinates label
    QString label = QString("%1, %2").arg(gp.lat, 0, 'f', 5).arg(gp.lon, 0, 'f', 5);
    p.setPen(Qt::white);
    p.setFont(QFont("Sans", 8));
    p.drawText(pos.x() + 10, pos.y() - 5, label);
}

void GpsMapWidget::drawScale(QPainter& p) {
    // Simple zoom level indicator
    p.setPen(QColor(180, 180, 180));
    p.setFont(QFont("Sans", 8));
    p.drawText(8, height() - 8, QString("Zoom: %1").arg((int)m_zoom));
}

void GpsMapWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStart = event->pos();
    }
}

void GpsMapWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_dragging) {
        QPoint delta = event->pos() - m_dragStart;
        m_dragStart = event->pos();
        double tileSize = 256.0;
        m_center -= QPointF(delta.x() / tileSize, delta.y() / tileSize);
        update();
    }
}

void GpsMapWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton)
        m_dragging = false;
}

void GpsMapWidget::wheelEvent(QWheelEvent* event) {
    double delta = event->angleDelta().y() / 120.0;
    double newZoom = qBound(2.0, m_zoom + delta, 19.0);
    if (qFuzzyCompare(newZoom, m_zoom)) return;

    // Zoom toward cursor
    QPointF cursor = event->position();
    double tileSize = 256.0;
    QPointF cursorTile = m_center + QPointF(
        (cursor.x() - width() / 2.0) / tileSize,
        (cursor.y() - height() / 2.0) / tileSize);

    double scale = qPow(2.0, newZoom - m_zoom);
    m_center = cursorTile + (m_center - cursorTile) * scale;
    m_zoom = newZoom;
    update();
}
