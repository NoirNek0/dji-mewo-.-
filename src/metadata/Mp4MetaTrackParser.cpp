#include "Mp4MetaTrackParser.h"
#include <QDebug>

bool Mp4MetaTrackParser::isAvailable() {
#ifdef HAVE_FFMPEG
    return true;
#else
    return false;
#endif
}

CameraMetadata Mp4MetaTrackParser::parse(const QString& mp4FilePath) {
    CameraMetadata meta;

#ifdef HAVE_FFMPEG
    // FFmpeg-based GPMF parsing
    extern "C" {
    #include <libavformat/avformat.h>
    #include <libavcodec/avcodec.h>
    #include <libavutil/avutil.h>
    }

    AVFormatContext* fmtCtx = nullptr;
    QByteArray path = mp4FilePath.toUtf8();

    if (avformat_open_input(&fmtCtx, path.constData(), nullptr, nullptr) < 0) {
        qWarning() << "Mp4MetaTrackParser: cannot open" << mp4FilePath;
        return meta;
    }

    if (avformat_find_stream_info(fmtCtx, nullptr) < 0) {
        avformat_close_input(&fmtCtx);
        return meta;
    }

    // Find metadata/subtitle stream
    int metaStreamIdx = -1;
    for (unsigned i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream* st = fmtCtx->streams[i];
        if (st->codecpar->codec_type == AVMEDIA_TYPE_DATA ||
            st->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            metaStreamIdx = (int)i;
            break;
        }
    }

    if (metaStreamIdx < 0) {
        qWarning() << "Mp4MetaTrackParser: no metadata stream found";
        avformat_close_input(&fmtCtx);
        return meta;
    }

    // Extract creation_time from format metadata
    AVDictionaryEntry* tag = av_dict_get(fmtCtx->metadata, "creation_time", nullptr, 0);
    if (tag) {
        meta.recordingStart = QDateTime::fromString(
            QString::fromUtf8(tag->value), Qt::ISODate);
    }

    // Read packets from metadata stream
    AVPacket* pkt = av_packet_alloc();
    while (av_read_frame(fmtCtx, pkt) >= 0) {
        if (pkt->stream_index == metaStreamIdx) {
            // Basic GPMF KLV parsing
            const uint8_t* data = pkt->data;
            int size = pkt->size;
            qint64 offsetMs = pkt->pts * 1000 *
                fmtCtx->streams[metaStreamIdx]->time_base.num /
                fmtCtx->streams[metaStreamIdx]->time_base.den;

            // Parse GPMF FourCC blocks
            int pos = 0;
            while (pos + 8 <= size) {
                char fourcc[5] = {};
                memcpy(fourcc, data + pos, 4);
                uint8_t typeChar = data[pos + 4];
                uint8_t structSize = data[pos + 5];
                uint16_t repeat = (data[pos + 6] << 8) | data[pos + 7];
                pos += 8;

                int dataLen = structSize * repeat;
                if (pos + dataLen > size) break;

                if (strcmp(fourcc, "GPS5") == 0 && typeChar == 'l' && structSize == 20) {
                    for (int r = 0; r < repeat; ++r) {
                        const int32_t* vals = reinterpret_cast<const int32_t*>(data + pos + r * 20);
                        GpsPoint gps;
                        gps.lat = (double)__builtin_bswap32(vals[0]) / 1e7;
                        gps.lon = (double)__builtin_bswap32(vals[1]) / 1e7;
                        gps.alt = (double)__builtin_bswap32(vals[2]) / 1e3;
                        gps.speed = (double)__builtin_bswap32(vals[3]) / 1e3;
                        gps.videoOffsetMs = offsetMs;
                        meta.gpsTrack.append(gps);
                    }
                }
                pos += dataLen;
                // Align to 4 bytes
                if (pos % 4) pos += 4 - (pos % 4);
            }
        }
        av_packet_unref(pkt);
    }
    av_packet_free(&pkt);
    avformat_close_input(&fmtCtx);
#else
    Q_UNUSED(mp4FilePath)
    qWarning() << "Mp4MetaTrackParser: FFmpeg not available";
#endif

    return meta;
}
