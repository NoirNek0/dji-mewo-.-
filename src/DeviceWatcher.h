#pragma once
#include <QObject>
#include <QAbstractNativeEventFilter>
#include <QString>

class DeviceWatcher : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit DeviceWatcher(QObject* parent = nullptr);
    ~DeviceWatcher() override;

    void install();
    void uninstall();

    bool nativeEventFilter(const QByteArray& eventType,
                           void* message, qintptr* result) override;

signals:
    void djiDriveDetected(const QString& drivePath);

private:
    static QString driveLetterFromMask(quint32 unitMask);
    static bool isDjiDrive(const QString& rootPath);
};
