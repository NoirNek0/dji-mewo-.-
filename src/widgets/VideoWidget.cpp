#include "VideoWidget.h"
#include "ImuOverlayWidget.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QResizeEvent>

VideoWidget::VideoWidget(const QString& label, QWidget* parent)
    : QWidget(parent)
    , m_videoWidget(new QVideoWidget(this))
    , m_overlay(new ImuOverlayWidget(this))
    , m_labelWidget(new QLabel(label, this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* lbl = qobject_cast<QLabel*>(m_labelWidget);
    lbl->setAlignment(Qt::AlignCenter);
    lbl->setStyleSheet("background: rgba(0,0,0,160); color: white; font-size: 11px; padding: 2px;");
    lbl->setFixedHeight(20);

    layout->addWidget(m_labelWidget);
    layout->addWidget(m_videoWidget, 1);

    m_videoWidget->setStyleSheet("background: black;");
    m_overlay->raise();
}

void VideoWidget::setLabel(const QString& label) {
    if (auto* lbl = qobject_cast<QLabel*>(m_labelWidget))
        lbl->setText(label);
}

void VideoWidget::updateImu(const ImuFrame& frame) {
    m_overlay->setImuFrame(frame);
}

void VideoWidget::setOverlayVisible(bool visible) {
    m_overlay->setVisible(visible);
}

void VideoWidget::setPanelAlpha(int alpha) {
    if (auto* lbl = qobject_cast<QLabel*>(m_labelWidget))
        lbl->setStyleSheet(QString("background: rgba(0,0,0,%1); color: white; font-size: 11px; padding: 2px;").arg(alpha));
}

void VideoWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    // Overlay covers the video area (below the label)
    int labelH = m_labelWidget->height();
    m_overlay->setGeometry(0, labelH, width(), height() - labelH);
}
