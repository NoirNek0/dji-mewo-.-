#pragma once
#include <QDateTime>

// Utilities for aligning timestamps between two video streams.
namespace TimestampSync {

// Returns the offset in milliseconds between two recording start times.
// Positive result means b started later than a.
qint64 offsetMs(const QDateTime& a, const QDateTime& b);

// Clamps a seek position to [0, durationMs].
qint64 clampPosition(qint64 posMs, qint64 durationMs);

} // namespace TimestampSync
