"""
inject_lrf.py  —  Replace video+audio in a DJI LRF while keeping all DJI tracks.

Usage:
  py inject_lrf.py <source_video> <template_lrf> <output_lrf> <ffmpeg_path>
"""

import sys, os, struct, subprocess, tempfile

FFMPEG = sys.argv[4] if len(sys.argv) > 4 else "ffmpeg"

# ── MP4 box helpers ────────────────────────────────────────────────────────────

def read_boxes(data, offset=0, end=None):
    if end is None:
        end = len(data)
    boxes = []
    pos = offset
    while pos + 8 <= end:
        size = struct.unpack_from(">I", data, pos)[0]
        name = data[pos+4:pos+8].decode("latin1")
        hdr = 8
        if size == 1:
            if pos + 16 > end: break
            size = struct.unpack_from(">Q", data, pos+8)[0]
            hdr = 16
        elif size == 0:
            size = end - pos
        if size < hdr or pos + size > end:
            break
        boxes.append((name, pos, hdr, pos+hdr, size))
        pos += size
    return boxes

def find_box(data, name, offset=0, end=None):
    for b in read_boxes(data, offset, end):
        if b[0] == name:
            return b
    return None

def find_nested(data, *path):
    offset, end = 0, len(data)
    box = None
    for step in path:
        box = find_box(data, step, offset, end)
        if box is None:
            return None
        offset = box[3]
        end    = box[1] + box[4]
    return box

def trak_handler(data, trak):
    mdia = find_box(data, "mdia", trak[3], trak[1]+trak[4])
    if not mdia: return ""
    hdlr = find_box(data, "hdlr", mdia[3], mdia[1]+mdia[4])
    if not hdlr: return ""
    off = hdlr[3] + 8
    return data[off:off+4].decode("latin1") if off+4 <= len(data) else ""

def build_box(name, payload):
    return struct.pack(">I4s", 8+len(payload), name.encode()) + payload

# ── stco/co64 patching ─────────────────────────────────────────────────────────

def patch_stco_in_bytes(trak_bytes, delta):
    """Return new trak_bytes with all stco/co64 offsets shifted by delta."""
    ba = bytearray(trak_bytes)

    CONTAINER_BOXES = {b"trak", b"mdia", b"minf", b"stbl", b"dinf", b"edts", b"udta"}

    def _patch(pos, end):
        while pos + 8 <= end:
            sz = struct.unpack_from(">I", ba, pos)[0]
            nm = bytes(ba[pos+4:pos+8])
            if sz < 8 or pos + sz > end:
                break
            inner_end = pos + sz
            if nm == b"stco":
                count = struct.unpack_from(">I", ba, pos+12)[0]
                for i in range(count):
                    ep = pos + 16 + i*4
                    v  = struct.unpack_from(">I", ba, ep)[0]
                    struct.pack_into(">I", ba, ep, v + delta)
            elif nm == b"co64":
                count = struct.unpack_from(">I", ba, pos+12)[0]
                for i in range(count):
                    ep = pos + 16 + i*8
                    v  = struct.unpack_from(">Q", ba, ep)[0]
                    struct.pack_into(">Q", ba, ep, v + delta)
            elif nm in CONTAINER_BOXES:
                _patch(pos + 8, inner_end)
            pos = inner_end

    # trak_bytes starts with the trak box itself; recurse into its contents
    _patch(8, len(ba))
    return bytes(ba)

# ── main ───────────────────────────────────────────────────────────────────────

def main():
    if len(sys.argv) < 4:
        print("Usage: inject_lrf.py <source> <template_lrf> <output_lrf> [ffmpeg]")
        sys.exit(1)

    src, template_lrf, output_lrf = sys.argv[1], sys.argv[2], sys.argv[3]

    # Step 1: transcode source → 1280x720 H.264 temp file
    tmp = tempfile.mktemp(suffix=".mp4")
    print(f"[1/3] Transcoding {os.path.basename(src)} → 1280x720 H.264...")
    ret = subprocess.run([
        FFMPEG, "-y", "-i", src,
        "-vf", "scale=1280:720:force_original_aspect_ratio=decrease,"
               "pad=1280:720:(ow-iw)/2:(oh-ih)/2",
        "-c:v", "libx264", "-profile:v", "high", "-level", "4.1",
        "-pix_fmt", "yuv420p",
        "-color_range", "tv", "-colorspace", "bt709",
        "-color_trc", "bt709", "-color_primaries", "bt709",
        "-r", "23.98",
        "-c:a", "aac", "-b:a", "317k",
        "-movflags", "+faststart", "-f", "mp4", tmp
    ], capture_output=True)
    if ret.returncode != 0:
        print("ffmpeg error:", ret.stderr.decode(errors="replace")[-800:])
        sys.exit(1)
    print(f"    OK: {os.path.getsize(tmp)//1024} KB")

    # Step 2: parse files
    print("[2/3] Parsing MP4 boxes...")
    with open(template_lrf, "rb") as f: tmpl = f.read()
    with open(tmp,          "rb") as f: newv = f.read()
    os.unlink(tmp)

    # mdat from new video
    new_mdat_box = find_box(newv, "mdat")
    if not new_mdat_box:
        print("ERROR: no mdat in transcoded file"); sys.exit(1)
    new_mdat_bytes = newv[new_mdat_box[1] : new_mdat_box[1]+new_mdat_box[4]]
    new_mdat_start_in_newv = new_mdat_box[1]

    # read duration from transcoded file's mvhd
    new_moov_box = find_box(newv, "moov")
    new_mvhd_box = find_box(newv, "mvhd", new_moov_box[3], new_moov_box[1]+new_moov_box[4])
    new_ver = newv[new_mvhd_box[3]]
    if new_ver == 0:
        new_ts  = struct.unpack_from(">I", newv, new_mvhd_box[3]+12)[0]
        new_dur = struct.unpack_from(">I", newv, new_mvhd_box[3]+16)[0]
    else:
        new_ts  = struct.unpack_from(">I", newv, new_mvhd_box[3]+20)[0]
        new_dur = struct.unpack_from(">Q", newv, new_mvhd_box[3]+24)[0]
    print(f"    Source duration: {new_dur/new_ts:.2f}s (ts={new_ts})")

    # extract vide/soun trak bytes from new video (raw bytes, offsets still relative to newv)
    new_moov = find_box(newv, "moov")
    new_vide_trak = new_soun_trak = None
    for box in read_boxes(newv, new_moov[3], new_moov[1]+new_moov[4]):
        if box[0] == "trak":
            h = trak_handler(newv, box)
            raw = newv[box[1]:box[1]+box[4]]
            if h == "vide": new_vide_trak = raw
            elif h == "soun": new_soun_trak = raw
    if not new_vide_trak or not new_soun_trak:
        print("ERROR: missing vide/soun trak"); sys.exit(1)

    # Step 3: build output
    print("[3/3] Rebuilding LRF with DJI metadata tracks...")

    # ftyp from template
    ftyp_box = find_box(tmpl, "ftyp")
    ftyp_bytes = tmpl[ftyp_box[1]:ftyp_box[1]+ftyp_box[4]] if ftyp_box else b""

    # Build new moov: iterate template moov children, swap vide/soun trak
    tmpl_moov = find_box(tmpl, "moov")
    moov_children = bytearray()
    for box in read_boxes(tmpl, tmpl_moov[3], tmpl_moov[1]+tmpl_moov[4]):
        raw = tmpl[box[1]:box[1]+box[4]]
        if box[0] == "trak":
            h = trak_handler(tmpl, box)
            if h == "vide": raw = new_vide_trak
            elif h == "soun": raw = new_soun_trak
        moov_children += raw
    moov_bytes = build_box("moov", bytes(moov_children))

    # Where will mdat land in the output file?
    out_mdat_start = len(ftyp_bytes) + len(moov_bytes)

    # Patch stco in vide and soun traks inside moov_bytes:
    # current offsets point into newv (at new_mdat_start_in_newv + chunk_offset_within_mdat)
    # we need them to point into output file (at out_mdat_start + same chunk_offset_within_mdat)
    delta = out_mdat_start - new_mdat_start_in_newv

    moov_ba = bytearray(moov_bytes)
    moov_inner_start = 8
    for box in read_boxes(moov_ba, moov_inner_start, len(moov_ba)):
        if box[0] != "trak": continue
        h = trak_handler(moov_ba, box)
        if h not in ("vide", "soun"): continue
        trak_raw = bytes(moov_ba[box[1]:box[1]+box[4]])
        patched  = patch_stco_in_bytes(trak_raw, delta)
        moov_ba[box[1]:box[1]+box[4]] = patched

    moov_bytes = bytes(moov_ba)

    # Patch mvhd + tkhd durations to match actual video length
    # Template uses timescale=24000; new video uses timescale=1000
    # We need to convert new duration to template's timescale
    tmpl_mvhd = find_box(tmpl, "mvhd", tmpl_moov[3], tmpl_moov[1]+tmpl_moov[4])
    tmpl_ver  = tmpl[tmpl_mvhd[3]]
    if tmpl_ver == 0:
        tmpl_ts = struct.unpack_from(">I", tmpl, tmpl_mvhd[3]+12)[0]
    else:
        tmpl_ts = struct.unpack_from(">I", tmpl, tmpl_mvhd[3]+20)[0]

    # duration in template's timescale
    new_dur_in_tmpl_ts = new_dur * tmpl_ts // new_ts if new_ts else 0

    moov_ba2 = bytearray(moov_bytes)

    # patch mvhd inside moov_ba2
    mvhd2 = find_box(moov_ba2, "mvhd", 8, len(moov_ba2))
    if mvhd2:
        ver2 = moov_ba2[mvhd2[3]]
        if ver2 == 0:
            struct.pack_into(">I", moov_ba2, mvhd2[3]+16, new_dur_in_tmpl_ts)
        else:
            struct.pack_into(">Q", moov_ba2, mvhd2[3]+24, new_dur_in_tmpl_ts)

    # patch tkhd for every trak
    for box in read_boxes(moov_ba2, 8, len(moov_ba2)):
        if box[0] != "trak": continue
        tkhd = find_box(moov_ba2, "tkhd", box[3], box[1]+box[4])
        if not tkhd: continue
        ver2 = moov_ba2[tkhd[3]]
        if ver2 == 0:
            struct.pack_into(">I", moov_ba2, tkhd[3]+20, new_dur_in_tmpl_ts)
        else:
            struct.pack_into(">Q", moov_ba2, tkhd[3]+32, new_dur_in_tmpl_ts)

    moov_bytes = bytes(moov_ba2)

    # Write output
    with open(output_lrf, "wb") as f:
        f.write(ftyp_bytes)
        f.write(moov_bytes)
        f.write(new_mdat_bytes)

    size_mb = os.path.getsize(output_lrf) / 1024 / 1024
    print(f"Done! {output_lrf}  ({size_mb:.1f} MB)")

if __name__ == "__main__":
    main()
