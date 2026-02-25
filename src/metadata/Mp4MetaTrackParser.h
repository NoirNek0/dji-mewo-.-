#pragma once
#include "MetadataTypes.h"
#include <QString>

// Parses DJI metadata from MP4 binary tracks (GPMF format) using FFmpeg.
// Used as fallback when no SRT file is available.
class Mp4MetaTrackParser {
public:
    static CameraMetadata parse(const QString& mp4FilePath);
    static bool isAvailable(); // returns true if FFmpeg is linked
};
