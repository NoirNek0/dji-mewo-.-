#include "TimestampSync.h"

namespace TimestampSync {

qint64 offsetMs(const QDateTime& a, const QDateTime& b) {
    if (!a.isValid() || !b.isValid()) return 0;
    return a.msecsTo(b);
}

qint64 clampPosition(qint64 posMs, qint64 durationMs) {
    if (posMs < 0) return 0;
    if (durationMs > 0 && posMs > durationMs) return durationMs;
    return posMs;
}

} // namespace TimestampSync
