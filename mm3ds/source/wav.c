#include <string.h>
#include "wav.h"

static uint32_t le(const unsigned char *p, int n) {
    uint32_t v = 0;
    while (n--) v = v << 8 | p[n];
    return v;
}

int wav_open(Wav *w, const char *path) {
    unsigned char h[16];
    int ok = 0;
    memset(w, 0, sizeof *w);
    w->f = fopen(path, "rb");
    if (!w->f) return 0;
    if (fread(h, 1, 12, w->f) == 12 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4))
        while (fread(h, 1, 8, w->f) == 8) {
            uint32_t size = le(h + 4, 4);
            long next = ftell(w->f) + (long)(size + (size & 1));
            if (!memcmp(h, "fmt ", 4) && size >= 16) {
                if (fread(h, 1, 16, w->f) != 16) break;
                w->channels = (int)le(h + 2, 2);
                w->rate = (int)le(h + 4, 4);
                ok = le(h, 2) == 1 && le(h + 14, 2) == 16 && (w->channels == 1 || w->channels == 2) && w->rate > 0;
            } else if (!memcmp(h, "data", 4)) {
                if (!ok) break;
                w->start = ftell(w->f);
                w->frames = (long)(size / (2 * w->channels));
                if (w->frames > 0) return 1;
                break;
            }
            if (fseek(w->f, next, SEEK_SET)) break;
        }
    fclose(w->f);
    w->f = NULL;
    return 0;
}

void wav_read(Wav *w, int16_t *out, int frames) {
    int rewound = 0;
    while (frames > 0) {
        long left = w->frames - w->pos;
        int want = left < frames ? (int)left : frames;
        int got = want > 0 ? (int)fread(out, 2 * w->channels, want, w->f) : 0;
        out += got * w->channels; frames -= got; w->pos += got;
        if (got == want && w->pos < w->frames) continue;
        if (got > 0) rewound = 0;
        if (rewound++) { memset(out, 0, (size_t)frames * 2 * w->channels); return; } /* broken file */
        fseek(w->f, w->start, SEEK_SET);
        w->pos = 0;
    }
}
