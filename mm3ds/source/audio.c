/* Loops romfs:/music.wav. Stays silent if the file or the DSP firmware is missing. */
#include <3ds.h>
#include <string.h>
#include "audio.h"
#include "wav.h"

#define BUFS 3
#define FRAMES 8192

static Wav wav;
static ndspWaveBuf buf[BUFS];
static int16_t *mem;
static int on;

static void queue(ndspWaveBuf *b) {
    wav_read(&wav, b->data_pcm16, FRAMES);
    DSP_FlushDataCache(b->data_pcm16, FRAMES * wav.channels * 2);
    ndspChnWaveBufAdd(0, b);
}

void audio_init(void) {
    if (!wav_open(&wav, "romfs:/music.wav")) return;
    if (R_FAILED(ndspInit())) return;
    mem = (int16_t *)linearAlloc(BUFS * FRAMES * wav.channels * 2);
    if (!mem) { ndspExit(); return; }
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, wav.rate);
    ndspChnSetFormat(0, wav.channels == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    memset(buf, 0, sizeof buf);
    for (int i = 0; i < BUFS; i++) {
        buf[i].data_pcm16 = mem + i * FRAMES * wav.channels;
        buf[i].nsamples = FRAMES;
        queue(&buf[i]);
    }
    on = 1;
}

void audio_update(void) {
    for (int i = 0; on && i < BUFS; i++)
        if (buf[i].status == NDSP_WBUF_DONE) queue(&buf[i]);
}

void audio_exit(void) {
    if (on) { ndspChnWaveBufClear(0); ndspExit(); linearFree(mem); }
    if (wav.f) fclose(wav.f);
}
