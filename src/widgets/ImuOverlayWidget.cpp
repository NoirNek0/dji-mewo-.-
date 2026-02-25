#include "ImuOverlayWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <cmath>

ImuOverlayWidget::ImuOverlayWidget(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowFlags(Qt::FramelessWindowHint);
}

void ImuOverlayWidget::setImuFrame(const ImuFrame& frame) {
    m_frame = frame;
    m_hasData = true;
    update();
}

void ImuOverlayWidget::setVisible(bool visible) {
    QWidget::setVisible(visible);
}

void ImuOverlayWidget::paintEvent(QPaintEvent*) {
    if (!m_hasData) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    drawTextPanel(p);
    drawArtificialHorizon(p);
}

void ImuOverlayWidget::drawTextPanel(QPainter& p) {
    QFont font("Monospace", 9);
    font.setBold(true);
    p.setFont(font);

    QStringList lines = {
        QString("Yaw:   %1°").arg(m_frame.yaw,   7, 'f', 1),
        QString("Pitch: %1°").arg(m_frame.pitch,  7, 'f', 1),
        QString("Roll:  %1°").arg(m_frame.roll,   7, 'f', 1),
    };
    if (m_frame.accelX != 0 || m_frame.accelY != 0 || m_frame.accelZ != 0) {
        lines << QString("Ax:%1 Ay:%2 Az:%3")
                    .arg(m_frame.accelX, 5, 'f', 1)
                    .arg(m_frame.accelY, 5, 'f', 1)
                    .arg(m_frame.accelZ, 5, 'f', 1);
    }

    int lineH = 16;
    int panelW = 180;
    int panelH = lines.size() * lineH + 8;
    QRect bg(8, 8, panelW, panelH);

    p.fillRect(bg, QColor(0, 0, 0, 140));
    p.setPen(QColor(0, 255, 100));

    for (int i = 0; i < lines.size(); ++i)
        p.drawText(bg.left() + 6, bg.top() + 6 + (i + 1) * lineH - 2, lines[i]);
}

void ImuOverlayWidget::drawArtificialHorizon(QPainter& p) {
    // Draw in top-right corner
    int cx = width() - 60;
    int cy = 60;
    int r = 45;

    p.save();
    p.translate(cx, cy);

    // Background circle
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 140));
    p.drawEllipse(-r, -r, 2*r, 2*r);

    // Clip to circle
    QPainterPath clip;
    clip.addEllipse(-r, -r, 2*r, 2*r);
    p.setClipPath(clip);

    // Rotate by roll angle
    p.rotate(m_frame.roll);

    // Pitch offset: 1 degree = 1 pixel
    double pitchOffset = m_frame.pitch;

    // Sky (blue)
    p.setBrush(QColor(30, 100, 200, 200));
    p.drawRect(-r, -r, 2*r, r + (int)pitchOffset);

    // Ground (brown)
    p.setBrush(QColor(120, 80, 30, 200));
    p.drawRect(-r, (int)pitchOffset, 2*r, r);

    // Horizon line
    p.setClipping(false);
    p.setPen(QPen(Qt::white, 2));
    p.drawLine(-r, (int)pitchOffset, r, (int)pitchOffset);

    // Center crosshair
    p.setPen(QPen(Qt::yellow, 2));
    p.drawLine(-10, 0, 10, 0);
    p.drawLine(0, -5, 0, 5);

    p.restore();

    // Circle border
    p.setPen(QPen(Qt::white, 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(cx - r, cy - r, 2*r, 2*r);
}
