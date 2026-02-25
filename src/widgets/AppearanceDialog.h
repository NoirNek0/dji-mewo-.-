#pragma once
#include <QDialog>
#include <QString>

class QSlider;
class QLabel;
class QWidget;

class AppearanceDialog : public QDialog {
    Q_OBJECT
public:
    explicit AppearanceDialog(QWidget* parent = nullptr);

    // Call before exec() to restore current values
    void setPanelAlpha(int alpha);   // 0-255
    void setCurrentBackground(const QString& path);

signals:
    void panelAlphaChanged(int alpha);   // 0-255
    void backgroundChanged(const QString& imagePath); // empty = clear

private slots:
    void onAlphaChanged(int value);
    void onPresetClicked(const QString& path);
    void onBrowseBackground();
    void onClearBackground();

private:
    QSlider* m_alphaSlider;
    QLabel*  m_alphaLabel;
};
