#pragma once
#include <QString>
#include <QVector>
#include <QDateTime>

struct GpsPoint {
    double lat = 0.0;
    double lon = 0.0;
    double alt = 0.0;
    double speed = 0.0;
    qint64 videoOffsetMs = 0;
};

struct ImuFrame {
    double roll = 0.0;
    double pitch = 0.0;
    double yaw = 0.0;
    double accelX = 0.0;
    double accelY = 0.0;
    double accelZ = 0.0;
    double gyroX = 0.0;
    double gyroY = 0.0;
    double gyroZ = 0.0;
    qint64 videoOffsetMs = 0;
};

struct CameraMetadata {
    QString cameraId;
    QVector<GpsPoint> gpsTrack;
    QVector<ImuFrame> imuFrames;
    QDateTime recordingStart;

    bool hasGps() const { return !gpsTrack.isEmpty(); }
    bool hasImu() const { return !imuFrames.isEmpty(); }

    GpsPoint gpsAtOffset(qint64 ms) const {
        if (gpsTrack.isEmpty()) return {};
        for (int i = gpsTrack.size() - 1; i >= 0; --i) {
            if (gpsTrack[i].videoOffsetMs <= ms)
                return gpsTrack[i];
        }
        return gpsTrack.first();
    }

    ImuFrame imuAtOffset(qint64 ms) const {
        if (imuFrames.isEmpty()) return {};
        for (int i = imuFrames.size() - 1; i >= 0; --i) {
            if (imuFrames[i].videoOffsetMs <= ms)
                return imuFrames[i];
        }
        return imuFrames.first();
    }
};
