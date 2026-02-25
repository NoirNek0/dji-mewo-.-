#include "SrtParser.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QDebug>

// Converts SRT timestamp "HH:MM:SS,mmm" to milliseconds
qint64 SrtParser::timestampToMs(const QString& ts) {
    // Format: 00:00:00,000
    static QRegularExpression re(R"((\d+):(\d+):(\d+)[,.](\d+))");
    auto m = re.match(ts);
    if (!m.hasMatch()) return 0;
    qint64 h = m.captured(1).toLongLong();
    qint64 min = m.captured(2).toLongLong();
    qint64 s = m.captured(3).toLongLong();
    qint64 ms = m.captured(4).toLongLong();
    return h * 3600000 + min * 60000 + s * 1000 + ms;
}

bool SrtParser::canParse(const QString& srtFilePath) {
    QFile f(srtFilePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&f);
    // Read first few lines and check for DJI markers
    for (int i = 0; i < 10; ++i) {
        QString line = in.readLine();
        if (line.contains("latitude", Qt::CaseInsensitive) ||
            line.contains("FrameCnt", Qt::CaseInsensitive) ||
            line.contains("gb_yaw", Qt::CaseInsensitive))
            return true;
    }
    return false;
}

CameraMetadata SrtParser::parse(const QString& srtFilePath) {
    CameraMetadata meta;
    QFile f(srtFilePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "SrtParser: cannot open" << srtFilePath;
        return meta;
    }

    // Regex patterns for DJI SRT fields
    static QRegularExpression reLat(R"(\[latitude\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression reLon(R"(\[longitude\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression reAlt(R"(\[altitude\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression reYaw(R"(\[gb_yaw\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression rePitch(R"(\[gb_pitch\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression reRoll(R"(\[gb_roll\s*:\s*([+-]?\d+\.?\d*)\])");
    static QRegularExpression reTimestamp(R"((\d+:\d+:\d+[,.]\d+)\s*-->\s*(\d+:\d+:\d+[,.]\d+))");
    static QRegularExpression reDatetime(R"((\d{4}-\d{2}-\d{2}\s+\d{2}:\d{2}:\d{2}))");

    QTextStream in(&f);
    QString blockText;
    qint64 blockStartMs = 0;
    bool firstDatetime = true;

    auto processBlock = [&](const QString& text, qint64 offsetMs) {
        // Extract datetime for recordingStart
        if (firstDatetime) {
            auto dm = reDatetime.match(text);
            if (dm.hasMatch()) {
                meta.recordingStart = QDateTime::fromString(
                    dm.captured(1), "yyyy-MM-dd HH:mm:ss");
                firstDatetime = false;
            }
        }

        GpsPoint gps;
        gps.videoOffsetMs = offsetMs;
        bool hasGps = false;

        auto latM = reLat.match(text);
        auto lonM = reLon.match(text);
        if (latM.hasMatch() && lonM.hasMatch()) {
            gps.lat = latM.captured(1).toDouble();
            gps.lon = lonM.captured(1).toDouble();
            hasGps = true;
        }
        auto altM = reAlt.match(text);
        if (altM.hasMatch()) gps.alt = altM.captured(1).toDouble();

        if (hasGps) meta.gpsTrack.append(gps);

        ImuFrame imu;
        imu.videoOffsetMs = offsetMs;
        bool hasImu = false;

        auto yawM = reYaw.match(text);
        auto pitchM = rePitch.match(text);
        auto rollM = reRoll.match(text);
        if (yawM.hasMatch()) { imu.yaw = yawM.captured(1).toDouble(); hasImu = true; }
        if (pitchM.hasMatch()) { imu.pitch = pitchM.captured(1).toDouble(); hasImu = true; }
        if (rollM.hasMatch()) { imu.roll = rollM.captured(1).toDouble(); hasImu = true; }

        if (hasImu) meta.imuFrames.append(imu);
    };

    while (!in.atEnd()) {
        QString line = in.readLine();

        auto tsMatch = reTimestamp.match(line);
        if (tsMatch.hasMatch()) {
            if (!blockText.isEmpty())
                processBlock(blockText, blockStartMs);
            blockStartMs = timestampToMs(tsMatch.captured(1));
            blockText.clear();
        } else {
            blockText += line + "\n";
        }
    }
    if (!blockText.isEmpty())
        processBlock(blockText, blockStartMs);

    return meta;
}
