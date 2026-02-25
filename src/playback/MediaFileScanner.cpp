#include "MediaFileScanner.h"
#include <QDir>
#include <QRegularExpression>
#include <QMap>
#include <QDebug>

MediaFileScanner::MediaFileScanner(const QString& directory)
    : m_dir(directory) {}

QVector<MediaFilePair> MediaFileScanner::scan() {
    QDir dir(m_dir);
    if (!dir.exists()) {
        qWarning() << "MediaFileScanner: directory does not exist:" << m_dir;
        return {};
    }

    // Format 1: GX010001.MP4 (Osmo Action 3, front=01 rear=02)
    static QRegularExpression reGX(R"(GX(\d{2})(\d{4})\.MP4)", QRegularExpression::CaseInsensitiveOption);
    // Format 2: DJI_20260225212524_0021_D.MP4 (Osmo Action 4)
    static QRegularExpression reDJI(R"(DJI_(\d{14})_(\d{4})_[A-Z]\.MP4)", QRegularExpression::CaseInsensitiveOption);

    QMap<QString, MediaFilePair> pairs;

    QStringList dirsToScan = { m_dir };
    const QStringList subDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& sub : subDirs)
        dirsToScan << dir.filePath(sub);

    for (const QString& scanPath : dirsToScan) {
        QDir d(scanPath);
        QStringList files = d.entryList({"*.MP4", "*.mp4"}, QDir::Files, QDir::Name);
        for (const QString& fname : files) {
            QString segId, camNum;

            auto mGX = reGX.match(fname);
            if (mGX.hasMatch()) {
                camNum = mGX.captured(1); // "01" or "02"
                segId  = mGX.captured(2);
            } else {
                auto mDJI = reDJI.match(fname);
                if (!mDJI.hasMatch()) continue;
                // timestamp_index as key, treat all as front camera (single lens)
                segId  = mDJI.captured(2);
                camNum = "01";
            }

            QString fullPath = d.filePath(fname);
            auto& pair = pairs[segId];
            pair.segmentId = segId;

            if (camNum == "01")
                pair.frontCamera = fullPath;
            else if (camNum == "02")
                pair.rearCamera = fullPath;
        }
    }

    QVector<MediaFilePair> result;
    for (auto& p : pairs) {
        if (!p.frontCamera.isEmpty())
            result.append(p);
    }

    qDebug() << "MediaFileScanner: found" << result.size() << "segment(s) in" << m_dir;
    return result;
}
