#include "DeviceWatcher.h"
#include <QApplication>
#include <QDir>
#include <QRegularExpression>
#include <QTimer>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <dbt.h>
#endif

DeviceWatcher::DeviceWatcher(QObject* parent) : QObject(parent) {}

DeviceWatcher::~DeviceWatcher() { uninstall(); }

void DeviceWatcher::install()   { qApp->installNativeEventFilter(this); }
void DeviceWatcher::uninstall() { qApp->removeNativeEventFilter(this); }

void DeviceWatcher::scanExisting()
{
    for (char c = 'C'; c <= 'Z'; ++c) {
        QString root = QString("%1:/").arg(c);
        DjiDriveInfo info = probeDrive(root);
        if (!info.modelName.isEmpty())
            emit djiDriveDetected(info);
    }
}

bool DeviceWatcher::nativeEventFilter(const QByteArray& eventType,
                                      void* message, qintptr* result)
{
    Q_UNUSED(result)
#ifdef Q_OS_WIN
    if (eventType != "windows_generic_MSG") return false;
    auto* msg = static_cast<MSG*>(message);
    if (msg->message != WM_DEVICECHANGE)    return false;
    if (msg->wParam  != DBT_DEVICEARRIVAL)  return false;

    auto* hdr = reinterpret_cast<DEV_BROADCAST_HDR*>(msg->lParam);
    if (!hdr || hdr->dbch_devicetype != DBT_DEVTYP_VOLUME) return false;

    auto* vol = reinterpret_cast<DEV_BROADCAST_VOLUME*>(msg->lParam);
    QString drive = driveLetterFromMask(vol->dbcv_unitmask);
    if (drive.isEmpty()) return false;

    // Wait 800 ms for filesystem to be ready
    QTimer::singleShot(800, this, [this, drive]() {
        DjiDriveInfo info = probeDrive(drive);
        if (!info.modelName.isEmpty())
            emit djiDriveDetected(info);
    });
#else
    Q_UNUSED(eventType) Q_UNUSED(message)
#endif
    return false;
}

// static
QString DeviceWatcher::driveLetterFromMask(quint32 unitMask)
{
    for (int i = 0; i < 26; ++i)
        if (unitMask & (1u << i))
            return QString("%1:/").arg(QChar('A' + i));
    return {};
}

// static
DjiDriveInfo DeviceWatcher::probeDrive(const QString& rootPath)
{
    DjiDriveInfo info;
    info.drivePath = rootPath;

    QDir dcim(rootPath + "DCIM");
    if (!dcim.exists()) return info;  // not a camera card

    static const QRegularExpression reGX(
        R"(^GX\d{6}\.MP4$)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reDJI(
        R"(^DJI_\d{14}_\d{4}_[A-Z]\.MP4$)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reA5S(
        R"(^DJI_\d{14}_\d{4}_S\.MP4$)", QRegularExpression::CaseInsensitiveOption);

    QStringList dirs = { dcim.absolutePath() };
    for (const QString& sub : dcim.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirs << dcim.filePath(sub);

    bool foundGX = false, foundDJI = false, foundSlowMo = false;
    for (const QString& path : dirs) {
        for (const QString& f : QDir(path).entryList(QDir::Files)) {
            if (reGX.match(f).hasMatch())  foundGX = true;
            if (reDJI.match(f).hasMatch()) foundDJI = true;
            if (reA5S.match(f).hasMatch()) foundSlowMo = true;
        }
    }

    if (foundGX)
        info.modelName = "Osmo Action 3";
    else if (foundDJI)
        info.modelName = foundSlowMo ? "Osmo Action 5 Pro" : "Osmo Action 4";
    else
        info.modelName = "DJI 存储卡";  // DCIM exists but no files yet

    return info;
}
