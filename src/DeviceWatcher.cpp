#include "DeviceWatcher.h"
#include <QApplication>
#include <QDir>
#include <QRegularExpression>
#include <QTimer>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <dbt.h>
#endif

DeviceWatcher::DeviceWatcher(QObject* parent)
    : QObject(parent)
{}

DeviceWatcher::~DeviceWatcher()
{
    uninstall();
}

void DeviceWatcher::install()
{
    qApp->installNativeEventFilter(this);
}

void DeviceWatcher::uninstall()
{
    qApp->removeNativeEventFilter(this);
}

bool DeviceWatcher::nativeEventFilter(const QByteArray& eventType,
                                      void* message, qintptr* result)
{
    Q_UNUSED(result)
#ifdef Q_OS_WIN
    if (eventType != "windows_generic_MSG")
        return false;

    auto* msg = static_cast<MSG*>(message);
    if (msg->message != WM_DEVICECHANGE)
        return false;
    if (msg->wParam != DBT_DEVICEARRIVAL)
        return false;

    auto* hdr = reinterpret_cast<DEV_BROADCAST_HDR*>(msg->lParam);
    if (!hdr || hdr->dbch_devicetype != DBT_DEVTYP_VOLUME)
        return false;

    auto* vol = reinterpret_cast<DEV_BROADCAST_VOLUME*>(msg->lParam);
    QString drive = driveLetterFromMask(vol->dbcv_unitmask);
    if (drive.isEmpty())
        return false;

    // Delay 500 ms so the filesystem is ready before we probe it
    QTimer::singleShot(500, this, [this, drive]() {
        if (isDjiDrive(drive))
            emit djiDriveDetected(drive);
    });
#else
    Q_UNUSED(eventType)
    Q_UNUSED(message)
#endif
    return false; // never consume the message
}

// static
QString DeviceWatcher::driveLetterFromMask(quint32 unitMask)
{
    for (int i = 0; i < 26; ++i) {
        if (unitMask & (1u << i))
            return QString("%1:/").arg(QChar('A' + i));
    }
    return {};
}

// static
bool DeviceWatcher::isDjiDrive(const QString& rootPath)
{
    QDir dcim(rootPath + "DCIM");
    if (!dcim.exists())
        return false;

    static const QRegularExpression djiFile(
        R"(^(GX\d{6}|DJI_\d{14}_\d{4}_[A-Z])\.MP4$)",
        QRegularExpression::CaseInsensitiveOption);

    // Check DCIM root and one level of subdirectories
    QStringList dirsToCheck = { dcim.absolutePath() };
    for (const QString& sub : dcim.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirsToCheck << dcim.filePath(sub);

    for (const QString& path : dirsToCheck) {
        for (const QString& f : QDir(path).entryList(QDir::Files)) {
            if (djiFile.match(f).hasMatch())
                return true;
        }
    }
    return false;
}
