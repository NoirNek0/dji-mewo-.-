#pragma once
#include <QObject>
#include <QAbstractNativeEventFilter>
#include <QString>

struct DjiDriveInfo {
    QString drivePath;   // e.g. "E:/"
    QString modelName;   // e.g. "Osmo Action 4"
};

class DeviceWatcher : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit DeviceWatcher(QObject* parent = nullptr);
    ~DeviceWatcher() override;

    void install();
    void uninstall();

    // Call once after install() to detect already-connected devices
    void scanExisting();

    bool nativeEventFilter(const QByteArray& eventType,
                           void* message, qintptr* result) override;

signals:
    void djiDriveDetected(const DjiDriveInfo& info);

private:
    static QString      driveLetterFromMask(quint32 unitMask);
    static DjiDriveInfo probeDrive(const QString& rootPath);
};
