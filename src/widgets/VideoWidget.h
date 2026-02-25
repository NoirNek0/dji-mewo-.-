#pragma once
#include <QWidget>
#include <QVideoWidget>
#include "../metadata/MetadataTypes.h"

class ImuOverlayWidget;

// Video display widget with an IMU overlay layer on top.
class VideoWidget : public QWidget {
    Q_OBJECT
public:
    explicit VideoWidget(const QString& label, QWidget* parent = nullptr);

    QVideoWidget* videoWidget() { return m_videoWidget; }
    ImuOverlayWidget* overlay() { return m_overlay; }

    void setLabel(const QString& label);
    void updateImu(const ImuFrame& frame);
    void setOverlayVisible(bool visible);
    void setPanelAlpha(int alpha);  // 0-255

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QVideoWidget* m_videoWidget;
    ImuOverlayWidget* m_overlay;
    QWidget* m_labelWidget;
};
