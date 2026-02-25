#pragma once
#include "MetadataTypes.h"
#include <QString>

// Dispatches metadata parsing: tries SRT first, falls back to MP4 track.
class DjiMetadataParser {
public:
    static CameraMetadata parse(const QString& mp4FilePath);
};
