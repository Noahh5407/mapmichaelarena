/* Reads a 16-bit PCM .wav a block at a time, looping at the end. */
#ifndef WAV_H
#define WAV_H
#include <stdint.h>
#include <stdio.h>
typedef struct { FILE *f; int channels, rate; long start, frames, pos; } Wav;
int  wav_open(Wav *w, const char *path);            /* 1 on success */
void wav_read(Wav *w, int16_t *out, int frames);    /* always fills the whole buffer */
#endif
