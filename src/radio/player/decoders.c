// VI-Patch radio decoders. Third-party single-file decoders, licence headers kept in their files:
//   dr_mp3 / dr_flac / dr_wav (mackron/dr_libs) - public domain or MIT-0
//   stb_vorbis (nothings/stb)                    - public domain or MIT
#define DR_MP3_IMPLEMENTATION
#include "../third_party/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "../third_party/dr_flac.h"
#define DR_WAV_IMPLEMENTATION
#include "../third_party/dr_wav.h"
#include "../third_party/stb_vorbis.c"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "decoders.h"

struct vr_dec {
    int kind;                                  // 1 mp3, 2 flac, 3 wav, 4 ogg
    unsigned ch;
    drmp3 mp3;
    drflac *flac;
    drwav wav;
    stb_vorbis *ogg;
};

static int ext_is(const char *p, const char *e) {
    size_t n = strlen(p), m = strlen(e);
    return n > m && !strcasecmp(p + n - m, e);
}

/* ---- open diagnostics (issue #222) -------------------------------------
   The extension picks the decoder, but the contents decide whether it opens.
   When it does not, read the first bytes so radio.log says why instead of a
   bare "cannot open". This runs only after a failed open; the play path and
   every supported file are unchanged. */
#define VR_HEAD 65536

static char g_reason[160];

const char *vr_open_reason(void) { return g_reason; }

static void set_reason(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vsnprintf(g_reason, sizeof g_reason, fmt, a);
    va_end(a);
}

static unsigned char *read_head(const char *path, size_t *len, long *size, int *open_err) {
    *len = 0;
    *size = -1;
    *open_err = 0;
    FILE *f = fopen(path, "rb");
    if (!f) { *open_err = errno; return NULL; }
    if (fseek(f, 0, SEEK_END) == 0) {
        long s = ftell(f);
        if (s >= 0) *size = s;
    }
    if (fseek(f, 0, SEEK_SET) != 0) { *open_err = errno; fclose(f); return NULL; }
    unsigned char *b = malloc(VR_HEAD);
    if (!b) { fclose(f); return NULL; }
    *len = fread(b, 1, VR_HEAD, f);
    fclose(f);
    return b;
}

static int head_has(const unsigned char *b, size_t n, size_t off, const char *s, size_t sl) {
    return off <= n && sl <= n - off && !memcmp(b + off, s, sl);
}

static long head_find(const unsigned char *b, size_t n, const char *s, size_t sl) {
    if (!sl || n < sl) return -1;
    for (size_t i = 0; i + sl <= n; i++)
        if (b[i] == (unsigned char)s[0] && !memcmp(b + i, s, sl)) return (long)i;
    return -1;
}

/* ID3v2 tag at the start: the audio begins after 10 + synchsafe size. */
static size_t id3_offset(const unsigned char *b, size_t n) {
    if (n < 10 || memcmp(b, "ID3", 3)) return 0;
    size_t tag = ((size_t)(b[6] & 0x7f) << 21) | ((size_t)(b[7] & 0x7f) << 14) |
                 ((size_t)(b[8] & 0x7f) << 7) | (size_t)(b[9] & 0x7f);
    size_t off = 10 + tag;
    return off < n ? off : 0;
}

static void diagnose_mp3(const char *path) {
    size_t n;
    long size;
    int e;
    unsigned char *b = read_head(path, &n, &size, &e);
    if (!b) {
        if (e) set_reason("file cannot be read: %s", strerror(e));
        else set_reason("out of memory while reading the file header");
        return;
    }
    size_t off = id3_offset(b, n);
    if (size >= 0 && (long)off >= size) off = 0;
    if (head_has(b, n, off + 4, "ftyp", 4))
        set_reason("MP4/M4A container, not MP3 (usually AAC); unsupported");
    else if (head_has(b, n, off, "OggS", 4))
        set_reason("Ogg container named .mp3; unsupported (Ogg Vorbis only)");
    else if (head_has(b, n, off, "RIFF", 4) && head_has(b, n, off + 8, "WAVE", 4))
        set_reason("WAV container named .mp3; unsupported");
    else if (head_has(b, n, off, "fLaC", 4))
        set_reason("FLAC data named .mp3; unsupported");
    else if (off + 1 < n && b[off] == 0xFF && (b[off + 1] & 0xF6) == 0xF0)
        set_reason("raw AAC (ADTS) stream named .mp3; unsupported");
    else if (off + 188 < n && b[off] == 0x47 && b[off + 188] == 0x47)
        set_reason("MPEG transport stream named .mp3; unsupported");
    else
        set_reason("not a valid MP3 (corrupt or unsupported codec)");
    free(b);
}

static void diagnose_ogg(const char *path) {
    size_t n;
    long size;
    int e;
    unsigned char *b = read_head(path, &n, &size, &e);
    if (!b) {
        if (e) set_reason("file cannot be read: %s", strerror(e));
        else set_reason("out of memory while reading the file header");
        return;
    }
    if (head_find(b, n, "OpusHead", 8) >= 0)
        set_reason("OGG Opus audio (supported: Ogg Vorbis only)");
    else if (head_find(b, n, "\x7f" "FLAC", 5) >= 0)
        set_reason("OGG FLAC audio (supported: Ogg Vorbis only)");
    else if (head_find(b, n, "Speex   ", 8) >= 0)
        set_reason("OGG Speex audio (supported: Ogg Vorbis only)");
    else if (head_has(b, n, 0, "OggS", 4))
        set_reason("Ogg container is not Vorbis (unsupported codec or corrupt)");
    else
        set_reason("not an Ogg Vorbis file (wrong container or corrupt)");
    free(b);
}

static void diagnose_container(const char *path, const char *kind) {
    size_t n;
    long size;
    int e;
    unsigned char *b = read_head(path, &n, &size, &e);
    if (!b) {
        if (e) set_reason("file cannot be read: %s", strerror(e));
        else set_reason("out of memory while reading the file header");
        return;
    }
    set_reason("not a valid %s file (corrupt or unsupported codec)", kind);
    free(b);
}

static void diagnose(const char *path) {
    if (ext_is(path, ".mp3")) diagnose_mp3(path);
    else if (ext_is(path, ".ogg")) diagnose_ogg(path);
    else if (ext_is(path, ".flac")) diagnose_container(path, "FLAC");
    else if (ext_is(path, ".wav")) diagnose_container(path, "WAV");
    else set_reason("unsupported file extension");
}

int vr_is_audio(const char *p) {
    return ext_is(p, ".mp3") || ext_is(p, ".flac") || ext_is(p, ".wav") || ext_is(p, ".ogg");
}

vr_dec *vr_open(const char *path, unsigned *rate, unsigned *ch) {
    g_reason[0] = 0;
    vr_dec *d = calloc(1, sizeof *d);
    if (!d) { set_reason("out of memory"); return NULL; }
    if (ext_is(path, ".mp3") && drmp3_init_file(&d->mp3, path, NULL)) {
        d->kind = 1; *rate = d->mp3.sampleRate; *ch = d->mp3.channels;
    } else if (ext_is(path, ".flac") && (d->flac = drflac_open_file(path, NULL))) {
        d->kind = 2; *rate = d->flac->sampleRate; *ch = d->flac->channels;
    } else if (ext_is(path, ".wav") && drwav_init_file(&d->wav, path, NULL)) {
        d->kind = 3; *rate = d->wav.sampleRate; *ch = d->wav.channels;
    } else if (ext_is(path, ".ogg")) {
        int err = 0;
        d->ogg = stb_vorbis_open_filename(path, &err, NULL);
        if (d->ogg) { stb_vorbis_info i = stb_vorbis_get_info(d->ogg); d->kind = 4; *rate = i.sample_rate; *ch = (unsigned)i.channels; }
    }
    if (!d->kind || !*ch || !*rate) { free(d); diagnose(path); return NULL; }
    d->ch = *ch;
    return d;
}

long vr_read(vr_dec *d, int16_t *buf, long frames) {
    switch (d->kind) {
    case 1: return (long)drmp3_read_pcm_frames_s16(&d->mp3, (drmp3_uint64)frames, buf);
    case 2: return (long)drflac_read_pcm_frames_s16(d->flac, (drflac_uint64)frames, buf);
    case 3: return (long)drwav_read_pcm_frames_s16(&d->wav, (drwav_uint64)frames, buf);
    case 4: return (long)stb_vorbis_get_samples_short_interleaved(d->ogg, (int)d->ch, buf, (int)(frames * d->ch));
    }
    return 0;
}

void vr_close(vr_dec *d) {
    if (!d) return;
    switch (d->kind) {
    case 1: drmp3_uninit(&d->mp3); break;
    case 2: drflac_close(d->flac); break;
    case 3: drwav_uninit(&d->wav); break;
    case 4: stb_vorbis_close(d->ogg); break;
    }
    free(d);
}

unsigned long long vr_length(vr_dec *d) {
    switch (d->kind) {
    case 1: return (unsigned long long)drmp3_get_pcm_frame_count(&d->mp3);
    case 2: return (unsigned long long)d->flac->totalPCMFrameCount;
    case 3: return (unsigned long long)d->wav.totalPCMFrameCount;
    case 4: return (unsigned long long)stb_vorbis_stream_length_in_samples(d->ogg);
    }
    return 0;
}

int vr_seek(vr_dec *d, unsigned long long frame) {
    switch (d->kind) {
    case 1: return drmp3_seek_to_pcm_frame(&d->mp3, frame) ? 0 : -1;
    case 2: return drflac_seek_to_pcm_frame(d->flac, frame) ? 0 : -1;
    case 3: return drwav_seek_to_pcm_frame(&d->wav, frame) ? 0 : -1;
    case 4: return stb_vorbis_seek(d->ogg, (unsigned)frame) ? 0 : -1;
    }
    return -1;
}
