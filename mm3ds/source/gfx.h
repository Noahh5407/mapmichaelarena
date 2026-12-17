/* Tiny software renderer: the few canvas calls the game needs, drawn to RGB565. */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>

#define H(rgb)      (((uint32_t)(rgb) << 8) | 0xffu)
#define HA(rgb, a)  (((uint32_t)(rgb) << 8) | (uint32_t)(a))

void g_target(uint16_t *pixels, int w, int h);   /* also resets transform and clip */
void g_push(void);
void g_pop(void);
void g_translate(float x, float y);
void g_scale(float x, float y);
void g_rotate(float a);
void g_clip(float x, float y, float w, float h); /* axis-aligned; undone by g_pop */

void box(uint32_t c, float x, float y, float w, float h);
void blob(float cx, float cy, float rx, float ry, uint32_t c);
void fill(uint32_t c, const float *xy, int n);
void stroke(uint32_t c, float width, const float *xy, int n, int closed);
void arc(uint32_t c, float width, float cx, float cy, float r, float a0, float a1);
void text(const char *s, float x, float y, float size, uint32_t c, float maxw);
#endif
