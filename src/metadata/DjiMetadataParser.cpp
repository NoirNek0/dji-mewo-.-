#include "DjiMetadataParser.h"
#include "SrtParser.h"
#include "Mp4MetaTrackParser.h"
#include <QFileInfo>
#include <QDir>
#include <QDebug>

CameraMetadata DjiMetadataParser::parse(const QString& mp4FilePath) {
    QFileInfo fi(mp4FilePath);
    // Look for matching SRT: same base name, .SRT extension
    QString srtPath = fi.dir().filePath(fi.completeBaseName() + ".SRT");
    if (!QFileInfo::exists(srtPath))
        srtPath = fi.dir().filePath(fi.completeBaseName() + ".srt");

    if (QFileInfo::exists(srtPath) && SrtParser::canParse(srtPath)) {
        qDebug() << "DjiMetadataParser: using SRT" << srtPath;
        CameraMetadata meta = SrtParser::parse(srtPath);
        meta.cameraId = fi.completeBaseName();
        return meta;
    }

    if (Mp4MetaTrackParser::isAvailable()) {
        qDebug() << "DjiMetadataParser: using MP4 track for" << mp4FilePath;
        CameraMetadata meta = Mp4MetaTrackParser::parse(mp4FilePath);
        meta.cameraId = fi.completeBaseName();
        return meta;
    }

    qWarning() << "DjiMetadataParser: no metadata source for" << mp4FilePath;
    CameraMetadata meta;
    meta.cameraId = fi.completeBaseName();
    return meta;
}
