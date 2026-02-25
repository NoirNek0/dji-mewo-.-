#include "WriteToCardDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QComboBox>
#include <QProcess>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDataStream>
#include <QSet>
#include <functional>

// ── MP4 box helpers (pure Qt, no external libs) ───────────────────────────────

struct Box {
    QByteArray name;
    qint64     start;      // absolute offset in file data
    qint64     headerSize;
    qint64     dataStart;
    qint64     size;
};

static QVector<Box> readBoxes(const QByteArray& data, qint64 offset = 0, qint64 end = -1) {
    if (end < 0) end = data.size();
    QVector<Box> result;
    qint64 pos = offset;
    while (pos + 8 <= end) {
        quint32 sz32 = qFromBigEndian<quint32>((const uchar*)data.constData() + pos);
        QByteArray nm = data.mid(pos + 4, 4);
        qint64 sz = sz32, hdr = 8;
        if (sz32 == 1) {
            if (pos + 16 > end) break;
            sz  = (qint64)qFromBigEndian<quint64>((const uchar*)data.constData() + pos + 8);
            hdr = 16;
        } else if (sz32 == 0) {
            sz = end - pos;
        }
        if (sz < hdr || pos + sz > end) break;
        result.push_back({nm, pos, hdr, pos + hdr, sz});
        pos += sz;
    }
    return result;
}

static Box findBox(const QByteArray& data, const QByteArray& name,
                   qint64 offset = 0, qint64 end = -1) {
    for (const Box& b : readBoxes(data, offset, end))
        if (b.name == name) return b;
    return {};
}

static QByteArray trakHandler(const QByteArray& data, const Box& trak) {
    Box mdia = findBox(data, "mdia", trak.dataStart, trak.start + trak.size);
    if (mdia.name.isEmpty()) return {};
    Box hdlr = findBox(data, "hdlr", mdia.dataStart, mdia.start + mdia.size);
    if (hdlr.name.isEmpty()) return {};
    qint64 off = hdlr.dataStart + 8;
    if (off + 4 > data.size()) return {};
    return data.mid(off, 4);
}

static QByteArray buildBox(const QByteArray& name, const QByteArray& payload) {
    quint32 sz = (quint32)(8 + payload.size());
    QByteArray out(8, 0);
    qToBigEndian(sz, (uchar*)out.data());
    out.replace(4, 4, name);
    out += payload;
    return out;
}

// Patch all stco/co64 offsets inside trak bytes by delta
static QByteArray patchStco(const QByteArray& trakData, qint64 delta) {
    QByteArray ba = trakData;

    static const QSet<QByteArray> containers = {"trak","mdia","minf","stbl","dinf","edts","udta"};

    std::function<void(qint64, qint64)> patch = [&](qint64 pos, qint64 end) {
        while (pos + 8 <= end) {
            quint32 sz32 = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos);
            QByteArray nm = ba.mid(pos + 4, 4);
            qint64 sz = sz32;
            if (sz < 8 || pos + sz > end) break;
            qint64 inner = pos + sz;

            if (nm == "stco") {
                quint32 count = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos + 12);
                for (quint32 i = 0; i < count; ++i) {
                    qint64 ep = pos + 16 + i * 4;
                    quint32 v = qFromBigEndian<quint32>((const uchar*)ba.constData() + ep);
                    qToBigEndian((quint32)(v + delta), (uchar*)ba.data() + ep);
                }
            } else if (nm == "co64") {
                quint32 count = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos + 12);
                for (quint32 i = 0; i < count; ++i) {
                    qint64 ep = pos + 16 + i * 8;
                    quint64 v = qFromBigEndian<quint64>((const uchar*)ba.constData() + ep);
                    qToBigEndian((quint64)(v + delta), (uchar*)ba.data() + ep);
                }
            } else if (containers.contains(nm)) {
                patch(pos + 8, inner);
            }
            pos = inner;
        }
    };

    // trakData starts with the trak box header (8 bytes), recurse into contents
    patch(8, ba.size());
    return ba;
}

// ── Duration helpers ──────────────────────────────────────────────────────────

// Read mvhd duration in milliseconds from a parsed file
static qint64 readMvhdDurationMs(const QByteArray& data) {
    Box moov = findBox(data, "moov");
    if (moov.name.isEmpty()) return 0;
    Box mvhd = findBox(data, "mvhd", moov.dataStart, moov.start + moov.size);
    if (mvhd.name.isEmpty()) return 0;
    quint8 ver = (quint8)data[mvhd.dataStart];
    quint32 timescale;
    qint64  duration;
    if (ver == 0) {
        timescale = qFromBigEndian<quint32>((const uchar*)data.constData() + mvhd.dataStart + 12);
        duration  = qFromBigEndian<quint32>((const uchar*)data.constData() + mvhd.dataStart + 16);
    } else {
        timescale = qFromBigEndian<quint32>((const uchar*)data.constData() + mvhd.dataStart + 20);
        duration  = (qint64)qFromBigEndian<quint64>((const uchar*)data.constData() + mvhd.dataStart + 24);
    }
    if (timescale == 0) return 0;
    return duration * 1000 / timescale;
}

// Patch mvhd duration field inside moovBA (in-place)
static void patchMvhdDuration(QByteArray& moovBA, qint64 durationMs) {
    // moovBA starts with moov box header (8 bytes)
    Box mvhd = findBox(moovBA, "mvhd", 8, moovBA.size());
    if (mvhd.name.isEmpty()) return;
    quint8 ver = (quint8)moovBA[mvhd.dataStart];
    if (ver == 0) {
        quint32 ts  = qFromBigEndian<quint32>((const uchar*)moovBA.constData() + mvhd.dataStart + 12);
        quint32 dur = (quint32)(durationMs * ts / 1000);
        qToBigEndian(dur, (uchar*)moovBA.data() + mvhd.dataStart + 16);
    } else {
        quint32 ts  = qFromBigEndian<quint32>((const uchar*)moovBA.constData() + mvhd.dataStart + 20);
        quint64 dur = (quint64)(durationMs * ts / 1000);
        qToBigEndian(dur, (uchar*)moovBA.data() + mvhd.dataStart + 24);
    }
}

// Patch tkhd duration for all trak boxes inside moovBA (in-place)
static void patchTkhdDurations(QByteArray& moovBA, qint64 durationMs) {
    // tkhd duration uses the movie timescale from mvhd — read it first
    quint32 movieTs = 1000;
    Box mvhd = findBox(moovBA, "mvhd", 8, moovBA.size());
    if (!mvhd.name.isEmpty()) {
        quint8 v = (quint8)moovBA[mvhd.dataStart];
        movieTs = (v == 0)
            ? qFromBigEndian<quint32>((const uchar*)moovBA.constData() + mvhd.dataStart + 12)
            : qFromBigEndian<quint32>((const uchar*)moovBA.constData() + mvhd.dataStart + 20);
    }

    for (const Box& trak : readBoxes(moovBA, 8, moovBA.size())) {
        if (trak.name != "trak") continue;
        Box tkhd = findBox(moovBA, "tkhd", trak.dataStart, trak.start + trak.size);
        if (tkhd.name.isEmpty()) continue;
        quint8 ver = (quint8)moovBA[tkhd.dataStart];
        if (ver == 0) {
            quint32 dur = (quint32)(durationMs * movieTs / 1000);
            qToBigEndian(dur, (uchar*)moovBA.data() + tkhd.dataStart + 20);
        } else {
            quint64 dur = (quint64)(durationMs * movieTs / 1000);
            qToBigEndian(dur, (uchar*)moovBA.data() + tkhd.dataStart + 32);
        }
    }
}

// ── Core LRF injection ────────────────────────────────────────────────────────

// Patch mjpeg trak's stco + stsz to point at a new JPEG blob, return patched trak bytes
static QByteArray patchMjpegTrak(const QByteArray& trakData, qint64 newJpegOffset, qint64 newJpegSize) {
    QByteArray ba = trakData;

    std::function<void(qint64, qint64)> patch = [&](qint64 pos, qint64 end) {
        while (pos + 8 <= end) {
            quint32 sz32 = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos);
            QByteArray nm = ba.mid(pos + 4, 4);
            qint64 sz = sz32;
            if (sz < 8 || pos + sz > end) break;
            qint64 inner = pos + sz;

            if (nm == "stco") {
                // rewrite all chunk offsets to newJpegOffset
                quint32 count = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos + 12);
                for (quint32 i = 0; i < count; ++i) {
                    qint64 ep = pos + 16 + i * 4;
                    qToBigEndian((quint32)newJpegOffset, (uchar*)ba.data() + ep);
                }
            } else if (nm == "co64") {
                quint32 count = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos + 12);
                for (quint32 i = 0; i < count; ++i) {
                    qint64 ep = pos + 16 + i * 8;
                    qToBigEndian((quint64)newJpegOffset, (uchar*)ba.data() + ep);
                }
            } else if (nm == "stsz") {
                // stsz: version(1)+flags(3)+sample_size(4)+count(4)+entries...
                // if sample_size != 0, all samples have that size — set it
                qint64 sampleSizeOff = pos + 12;
                quint32 sampleSize = qFromBigEndian<quint32>((const uchar*)ba.constData() + sampleSizeOff);
                if (sampleSize != 0) {
                    qToBigEndian((quint32)newJpegSize, (uchar*)ba.data() + sampleSizeOff);
                } else {
                    // per-sample sizes: patch first entry
                    quint32 count = qFromBigEndian<quint32>((const uchar*)ba.constData() + pos + 16);
                    if (count > 0)
                        qToBigEndian((quint32)newJpegSize, (uchar*)ba.data() + pos + 20);
                }
            } else {
                static const QSet<QByteArray> containers = {"trak","mdia","minf","stbl","dinf","edts","udta"};
                if (containers.contains(nm))
                    patch(pos + 8, inner);
            }
            pos = inner;
        }
    };

    patch(8, ba.size());
    return ba;
}

bool WriteToCardDialog::injectLrf(const QString& transcodedMp4,
                                  const QString& templateLrf,
                                  const QString& outputLrf,
                                  const QString& sourceVideo,
                                  const QString& ffmpeg)
{
    QFile ft(templateLrf), fn(transcodedMp4);
    if (!ft.open(QIODevice::ReadOnly) || !fn.open(QIODevice::ReadOnly))
        return false;
    QByteArray tmpl = ft.readAll();
    QByteArray newv = fn.readAll();
    ft.close(); fn.close();

    // Get real duration from transcoded file
    qint64 durationMs = readMvhdDurationMs(newv);

    // mdat from transcoded file
    Box newMdat = findBox(newv, "mdat");
    if (newMdat.name.isEmpty()) return false;
    QByteArray mdatBytes = newv.mid(newMdat.start, newMdat.size);
    qint64 newMdatStart  = newMdat.start;

    // extract vide/soun trak bytes from transcoded file
    Box newMoov = findBox(newv, "moov");
    QByteArray newVide, newSoun;
    for (const Box& b : readBoxes(newv, newMoov.dataStart, newMoov.start + newMoov.size)) {
        if (b.name != "trak") continue;
        QByteArray h = trakHandler(newv, b);
        if (h == "vide") newVide = newv.mid(b.start, b.size);
        else if (h == "soun") newSoun = newv.mid(b.start, b.size);
    }
    if (newVide.isEmpty() || newSoun.isEmpty()) return false;

    // ftyp from template
    Box ftypBox = findBox(tmpl, "ftyp");
    QByteArray ftypBytes = ftypBox.name.isEmpty() ? QByteArray() : tmpl.mid(ftypBox.start, ftypBox.size);

    // rebuild moov: swap vide/soun trak, keep all DJI tracks
    Box tmplMoov = findBox(tmpl, "moov");
    QByteArray moovChildren;
    for (const Box& b : readBoxes(tmpl, tmplMoov.dataStart, tmplMoov.start + tmplMoov.size)) {
        QByteArray raw = tmpl.mid(b.start, b.size);
        if (b.name == "trak") {
            QByteArray h = trakHandler(tmpl, b);
            if (h == "vide") raw = newVide;
            else if (h == "soun") raw = newSoun;
        }
        moovChildren += raw;
    }
    QByteArray moovBytes = buildBox("moov", moovChildren);

    // patch stco offsets
    qint64 outMdatStart = ftypBytes.size() + moovBytes.size();
    qint64 delta        = outMdatStart - newMdatStart;

    QByteArray moovBA = moovBytes;
    for (const Box& b : readBoxes(moovBA, 8, moovBA.size())) {
        if (b.name != "trak") continue;
        QByteArray h = trakHandler(moovBA, b);
        if (h != "vide" && h != "soun") continue;
        QByteArray patched = patchStco(moovBA.mid(b.start, b.size), delta);
        moovBA.replace(b.start, b.size, patched);
    }

    // patch mvhd + tkhd durations to match actual video length
    if (durationMs > 0) {
        patchMvhdDuration(moovBA, durationMs);
        patchTkhdDurations(moovBA, durationMs);
    }

    // ── Extract cover thumbnail from source video ──────────────────────────
    QByteArray coverJpeg;
    if (!ffmpeg.isEmpty() && !sourceVideo.isEmpty()) {
        QString tmpJpeg = QDir::tempPath() + "/dji_cover_tmp.jpg";
        QProcess proc;
        proc.start(ffmpeg, {
            "-y", "-i", sourceVideo,
            "-vframes", "1", "-q:v", "3",
            "-vf", "scale=1280:720:force_original_aspect_ratio=decrease,"
                   "pad=1280:720:(ow-iw)/2:(oh-ih)/2",
            tmpJpeg
        });
        proc.waitForFinished(15000);
        QFile jf(tmpJpeg);
        if (jf.open(QIODevice::ReadOnly)) {
            coverJpeg = jf.readAll();
            jf.close();
            QFile::remove(tmpJpeg);
        }
    }

    // If we got a cover, patch the mjpeg trak's stco/stsz to point at a new mdat
    QByteArray coverMdat;
    if (!coverJpeg.isEmpty()) {
        // Build a separate mdat box for the cover JPEG
        coverMdat = buildBox("mdat", coverJpeg);

        // The cover mdat will be appended after the video mdat
        qint64 coverMdatStart  = ftypBytes.size() + moovBA.size() + mdatBytes.size();
        qint64 coverJpegOffset = coverMdatStart + 8; // skip mdat box header

        // Find and patch the mjpeg trak inside moovBA
        for (const Box& b : readBoxes(moovBA, 8, moovBA.size())) {
            if (b.name != "trak") continue;
            QByteArray h = trakHandler(moovBA, b);
            if (h != "mjpg" && h != "jpeg") continue;
            QByteArray patched = patchMjpegTrak(moovBA.mid(b.start, b.size),
                                                coverJpegOffset, coverJpeg.size());
            moovBA.replace(b.start, b.size, patched);
            break;
        }
    }

    QFile out(outputLrf);
    if (!out.open(QIODevice::WriteOnly)) return false;
    out.write(ftypBytes);
    out.write(moovBA);
    out.write(mdatBytes);
    if (!coverMdat.isEmpty())
        out.write(coverMdat);
    out.close();
    return true;
}

// ── Dialog UI ─────────────────────────────────────────────────────────────────

WriteToCardDialog::WriteToCardDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("写入视频到相机存储卡");
    setMinimumWidth(520);

    m_srcEdit     = new QLineEdit(this);
    m_cardCombo   = new QComboBox(this);
    m_writeBtn    = new QPushButton("写入", this);
    m_progress    = new QProgressBar(this);
    m_statusLabel = new QLabel("请选择视频文件，然后点击写入", this);

    m_srcEdit->setPlaceholderText("选择要写入的视频文件...");
    m_progress->setVisible(false);
    m_progress->setRange(0, 0);
    m_statusLabel->setWordWrap(true);

    auto* browseBtn  = new QPushButton("浏览...", this);
    auto* refreshBtn = new QPushButton("刷新", this);

    auto* srcRow  = new QHBoxLayout;
    srcRow->addWidget(m_srcEdit);
    srcRow->addWidget(browseBtn);

    auto* cardRow = new QHBoxLayout;
    cardRow->addWidget(m_cardCombo, 1);
    cardRow->addWidget(refreshBtn);

    auto* form = new QFormLayout;
    form->addRow("源视频文件:", srcRow);
    form->addRow("DJI 存储卡:", cardRow);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_writeBtn);
    layout->addWidget(m_progress);
    layout->addWidget(m_statusLabel);

    connect(browseBtn,  &QPushButton::clicked, this, &WriteToCardDialog::onBrowseSource);
    connect(refreshBtn, &QPushButton::clicked, this, &WriteToCardDialog::onRefreshCards);
    connect(m_writeBtn, &QPushButton::clicked, this, &WriteToCardDialog::onWrite);

    onRefreshCards();
}

void WriteToCardDialog::onBrowseSource() {
    QString f = QFileDialog::getOpenFileName(
        this, "选择视频文件", QString(),
        "视频文件 (*.mp4 *.MP4 *.mov *.MOV *.avi *.AVI *.mkv *.MKV);;所有文件 (*)");
    if (!f.isEmpty()) m_srcEdit->setText(f);
}

void WriteToCardDialog::onRefreshCards() {
    m_cardCombo->clear();
    QStringList cards = detectDjiCards();
    if (cards.isEmpty()) {
        m_cardCombo->addItem("未检测到 DJI 存储卡，请插入后点刷新");
        m_writeBtn->setEnabled(false);
    } else {
        for (const QString& c : cards) m_cardCombo->addItem(c);
        m_writeBtn->setEnabled(true);
    }
}

QStringList WriteToCardDialog::detectDjiCards() {
    QStringList result;
    for (char c = 'C'; c <= 'Z'; ++c) {
        QString root = QString("%1:/").arg(c);
        if (QDir(root + "DCIM").exists()) result << root;
    }
    return result;
}

int WriteToCardDialog::nextIndex(const QString& cardRoot) {
    static const QRegularExpression re(
        R"(DJI_\d{14}_(\d{4})_[A-Z]\.(?:MP4|LRF))",
        QRegularExpression::CaseInsensitiveOption);
    int maxIdx = 0;
    QDir dcim(cardRoot + "DCIM");
    QStringList dirs = { dcim.absolutePath() };
    for (const QString& sub : dcim.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirs << dcim.filePath(sub);
    for (const QString& path : dirs)
        for (const QString& f : QDir(path).entryList(QDir::Files)) {
            auto m = re.match(f);
            if (m.hasMatch()) maxIdx = qMax(maxIdx, m.captured(1).toInt());
        }
    return maxIdx + 1;
}

QString WriteToCardDialog::buildDjiName(const QString& cardRoot) const {
    QString ts  = QDateTime::currentDateTime().toString("yyyyMMddHHmmss");
    int     idx = nextIndex(cardRoot);
    return QString("DJI_%1_%2_D").arg(ts).arg(idx, 4, 10, QChar('0'));
}

QString WriteToCardDialog::findFfmpeg() {
    QString local = QCoreApplication::applicationDirPath() + "/ffmpeg.exe";
    if (QFile::exists(local)) return local;
    for (const QString& p : {
            QString("C:/Users/ASUS/AppData/Local/oopz/ffmpeg.exe"),
            QString("C:/ffmpeg/bin/ffmpeg.exe"),
            QString("C:/Program Files/ffmpeg/bin/ffmpeg.exe") })
        if (QFile::exists(p)) return p;
    return "ffmpeg";
}

// Find any existing real LRF on the card to use as DJI metadata template
QString WriteToCardDialog::findTemplateLrf(const QString& cardRoot) {
    static const QRegularExpression re(
        R"(DJI_\d{14}_\d{4}_[A-Z]\.LRF$)",
        QRegularExpression::CaseInsensitiveOption);
    QDir dcim(cardRoot + "DCIM");
    QStringList dirs = { dcim.absolutePath() };
    for (const QString& sub : dcim.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirs << dcim.filePath(sub);
    for (const QString& path : dirs)
        for (const QString& f : QDir(path).entryList(QDir::Files))
            if (re.match(f).hasMatch() && QFileInfo(QDir(path).filePath(f)).size() > 1024)
                return QDir(path).filePath(f);
    return {};
}

void WriteToCardDialog::onWrite() {
    m_srcPath = m_srcEdit->text().trimmed();
    QString card = m_cardCombo->currentText().trimmed();

    if (m_srcPath.isEmpty() || !QFile::exists(m_srcPath)) {
        QMessageBox::warning(this, "错误", "请选择有效的源视频文件。"); return;
    }
    if (!QDir(card).exists()) {
        QMessageBox::warning(this, "错误", "存储卡路径无效，请点刷新重新检测。"); return;
    }
    if (!QDir(card).mkpath("DCIM/DJI_001")) {
        QMessageBox::critical(this, "错误", "无法创建 DCIM/DJI_001，请检查写入权限。"); return;
    }

    QString baseName = buildDjiName(card);
    m_targetMp4 = card + "DCIM/DJI_001/" + baseName + ".MP4";
    m_targetLrf = card + "DCIM/DJI_001/" + baseName + ".LRF";
    m_tmpMp4    = QDir::tempPath() + "/dji_inject_tmp.mp4";

    m_writeBtn->setEnabled(false);
    m_progress->setVisible(true);

    QString ffmpeg = findFfmpeg();

    // Step 1: transcode source → 1280x720 H.264 temp file (for LRF)
    m_statusLabel->setText("[1/3] 正在转码为相机格式，请稍候...");
    QStringList args = {
        "-y", "-i", m_srcPath,
        "-vf", "scale=1280:720:force_original_aspect_ratio=decrease,"
               "pad=1280:720:(ow-iw)/2:(oh-ih)/2",
        "-c:v", "libx264", "-profile:v", "high", "-level", "4.1",
        "-pix_fmt", "yuv420p",
        "-color_range", "tv", "-colorspace", "bt709",
        "-color_trc", "bt709", "-color_primaries", "bt709",
        "-r", "23.98",
        "-c:a", "aac", "-b:a", "317k",
        "-movflags", "+faststart", "-f", "mp4", m_tmpMp4
    };

    m_proc = new QProcess(this);
    connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &WriteToCardDialog::onTranscodeFinished);
    m_proc->start(ffmpeg, args);

    if (!m_proc->waitForStarted(3000)) {
        m_proc->deleteLater(); m_proc = nullptr;
        QMessageBox::critical(this, "错误", "未找到 ffmpeg.exe。\n请确认 ffmpeg.exe 与程序在同一目录。");
        m_progress->setVisible(false);
        m_writeBtn->setEnabled(true);
        m_statusLabel->setText("写入失败：缺少 ffmpeg。");
    }
}

void WriteToCardDialog::onTranscodeFinished(int exitCode) {
    m_proc->deleteLater(); m_proc = nullptr;

    if (exitCode != 0) {
        QFile::remove(m_tmpMp4);
        m_progress->setVisible(false);
        m_writeBtn->setEnabled(true);
        QMessageBox::critical(this, "转码失败", "ffmpeg 转码失败，请确认源视频格式正确。");
        m_statusLabel->setText("写入失败。");
        return;
    }

    // Step 2: copy source as main MP4
    m_statusLabel->setText("[2/3] 正在复制主视频文件...");
    m_proc = new QProcess(this);
    connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &WriteToCardDialog::onCopyFinished);

    // Use xcopy for large file copy with progress (async)
    m_proc->start("cmd", {"/c", "copy", "/y",
                          QDir::toNativeSeparators(m_srcPath),
                          QDir::toNativeSeparators(m_targetMp4)});
    if (!m_proc->waitForStarted(3000)) {
        // fallback: direct copy
        m_proc->deleteLater(); m_proc = nullptr;
        if (!QFile::copy(m_srcPath, m_targetMp4)) {
            QFile::remove(m_tmpMp4);
            m_progress->setVisible(false);
            m_writeBtn->setEnabled(true);
            QMessageBox::critical(this, "复制失败", "复制 MP4 失败，请确认存储卡有足够空间。");
            m_statusLabel->setText("写入失败。");
            return;
        }
        onCopyFinished(0);
    }
}

void WriteToCardDialog::onCopyFinished(int exitCode) {
    if (m_proc) { m_proc->deleteLater(); m_proc = nullptr; }

    if (exitCode != 0 || !QFile::exists(m_targetMp4)) {
        QFile::remove(m_tmpMp4);
        m_progress->setVisible(false);
        m_writeBtn->setEnabled(true);
        QMessageBox::critical(this, "复制失败", "复制 MP4 失败，请确认存储卡有足够空间且未被写保护。");
        m_statusLabel->setText("写入失败。");
        return;
    }

    // Step 3: inject DJI metadata tracks into transcoded LRF
    m_statusLabel->setText("[3/3] 正在生成相机预览文件 (LRF)...");

    QString card = QFileInfo(m_targetMp4).absolutePath();
    // card root is two levels up from DJI_001
    QString cardRoot = QFileInfo(card).absolutePath();
    cardRoot = QFileInfo(cardRoot).absolutePath() + "/";

    QString templateLrf = findTemplateLrf(cardRoot);
    bool lrfOk = false;

    if (!templateLrf.isEmpty()) {
        lrfOk = injectLrf(m_tmpMp4, templateLrf, m_targetLrf, m_srcPath, findFfmpeg());
    }

    if (!lrfOk) {
        // Fallback: empty LRF (camera may not play but won't crash)
        QFile lrf(m_targetLrf);
        lrf.open(QIODevice::WriteOnly);
        lrf.close();
    }

    QFile::remove(m_tmpMp4);

    m_progress->setRange(0, 1);
    m_progress->setValue(1);
    m_writeBtn->setEnabled(true);

    QString msg = lrfOk
        ? QString("写入成功：%1").arg(QFileInfo(m_targetMp4).fileName())
        : QString("写入完成（LRF 生成失败，相机可能无法播放）：%1").arg(QFileInfo(m_targetMp4).fileName());
    m_statusLabel->setText(msg);

    if (lrfOk)
        QMessageBox::information(this, "完成",
            QString("视频已写入存储卡：\n%1\n\n将存储卡插回相机后即可在相册中看到该视频。")
            .arg(m_targetMp4));
    else
        QMessageBox::warning(this, "部分完成",
            "MP4 已写入，但 LRF 生成失败。\n"
            "建议先用相机录制一段视频再重试，以便程序获取 LRF 模板。");
}
