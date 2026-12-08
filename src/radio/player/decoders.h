#pragma once
#include <stdint.h>
typedef struct vr_dec vr_dec;
/* Why the last vr_open() failed (issue #222): "" after a successful open.
   Names the file's real container/codec when the extension is supported but
   the contents are not (e.g. Ogg Opus, MP4/AAC renamed to .mp3). */
const char *vr_open_reason(void);
int vr_is_audio(const char *path);
vr_dec *vr_open(const char *path, unsigned *rate, unsigned *ch);
long vr_read(vr_dec *d, int16_t *buf, long frames);   /* interleaved s16, *ch channels; 0 = end */
void vr_close(vr_dec *d);
unsigned long long vr_length(vr_dec *d);              /* frames, 0 = unknown */
int vr_seek(vr_dec *d, unsigned long long frame);     /* 0 = ok */
