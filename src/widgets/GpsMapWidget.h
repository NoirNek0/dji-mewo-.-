#pragma once
#include <QWidget>
#include <QVector>
#include <QPointF>
#include <QPixmap>
#include <QNetworkAccessManager>
#include "../metadata/MetadataTypes.h"

// GPS track map widget using QPainter with Mercator projection.
// Supports mouse pan, scroll zoom, and optional OSM tile loading.
class GpsMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit GpsMapWidget(QWidget* parent = nullptr);

    void setGpsTrack(const QVector<GpsPoint>& track);
    void setCurrentPosition(qint64 videoOffsetMs);
    void clearTrack();
    void setPanelAlpha(int alpha);  // 0-255

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QVector<GpsPoint> m_track;
    int m_currentIdx = -1;
    double m_zoom = 14.0;
    QPointF m_center;       // center in tile coordinates
    QPoint m_dragStart;
    bool m_dragging = false;
    int  m_panelAlpha = 255;

    QPointF latLonToTile(double lat, double lon) const;
    QPointF tileToScreen(const QPointF& tile) const;
    void fitTrack();
    void drawGrid(QPainter& p);
    void drawTrack(QPainter& p);
    void drawCurrentPosition(QPainter& p);
    void drawScale(QPainter& p);
};
