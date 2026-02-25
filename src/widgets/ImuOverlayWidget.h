#pragma once
#include <QWidget>
#include "../metadata/MetadataTypes.h"

// Transparent overlay widget drawn on top of VideoWidget.
// Shows roll/pitch/yaw text panel and an artificial horizon.
class ImuOverlayWidget : public QWidget {
    Q_OBJECT
public:
    explicit ImuOverlayWidget(QWidget* parent = nullptr);

    void setImuFrame(const ImuFrame& frame);
    void setVisible(bool visible);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ImuFrame m_frame;
    bool m_hasData = false;

    void drawTextPanel(QPainter& p);
    void drawArtificialHorizon(QPainter& p);
};
