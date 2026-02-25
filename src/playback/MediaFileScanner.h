#pragma once
#include <QString>
#include <QVector>
#include <QPair>

struct MediaFilePair {
    QString frontCamera;  // GX01xxxx.MP4
    QString rearCamera;   // GX02xxxx.MP4 (may be empty)
    QString segmentId;    // e.g. "0001"
};

// Scans a directory for DJI Osmo Action MP4 files and pairs front/rear cameras.
class MediaFileScanner {
public:
    explicit MediaFileScanner(const QString& directory);
    QVector<MediaFilePair> scan();

private:
    QString m_dir;
};
