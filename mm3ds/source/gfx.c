#include <math.h>
#include <string.h>
#include "gfx.h"

#define MAXV 64
typedef struct { float a, b, c, d, e, f; int cx0, cy0, cx1, cy1; } State;

static uint16_t *fb;
static int W, H_;
static State s, stack[16];
static int depth;

void g_target(uint16_t *pixels, int w, int h) {
    fb = pixels; W = w; H_ = h; depth = 0;
    s = (State){1, 0, 0, 1, 0, 0, 0, 0, w, h};
}
void g_push(void) { if (depth < 16) stack[depth++] = s; }
void g_pop(void)  { if (depth > 0) s = stack[--depth]; }
void g_translate(float x, float y) { s.e += s.a * x + s.c * y; s.f += s.b * x + s.d * y; }
void g_scale(float x, float y) { s.a *= x; s.b *= x; s.c *= y; s.d *= y; }
void g_rotate(float r) {
    float co = cosf(r), si = sinf(r), a = s.a, b = s.b;
    s.a = a * co + s.c * si; s.b = b * co + s.d * si;
    s.c = s.c * co - a * si; s.d = s.d * co - b * si;
}
static void tx(float x, float y, float *X, float *Y) {
    *X = s.a * x + s.c * y + s.e;
    *Y = s.b * x + s.d * y + s.f;
}
void g_clip(float x, float y, float w, float h) {
    float x0, y0, x1, y1;
    tx(x, y, &x0, &y0); tx(x + w, y + h, &x1, &y1);
    if ((int)x0 > s.cx0) s.cx0 = (int)x0;
    if ((int)y0 > s.cy0) s.cy0 = (int)y0;
    if ((int)x1 < s.cx1) s.cx1 = (int)x1;
    if ((int)y1 < s.cy1) s.cy1 = (int)y1;
}

/* limited colour palette, like old arcade hardware (same as the HTML version) */
static int crunch(int v) { v = (v + 18) / 36 * 36; return v > 255 ? 255 : v; }
static uint16_t pack(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)); }

static void span(int y, int x0, int x1, uint32_t c) {
    if (x0 < s.cx0) x0 = s.cx0;
    if (x1 > s.cx1) x1 = s.cx1;
    if (x0 >= x1) return;
    int r = crunch(c >> 24), g = crunch((c >> 16) & 255), b = crunch((c >> 8) & 255), a = c & 255;
    uint16_t *p = fb + y * W + x0, *end = fb + y * W + x1;
    if (a == 255) {
        uint16_t v = pack(r, g, b);
        while (p < end) *p++ = v;
        return;
    }
    for (; p < end; p++) {
        int dr = (*p >> 11) << 3, dg = ((*p >> 5) & 63) << 2, db = (*p & 31) << 3;
        *p = pack(dr + (r - dr) * a / 255, dg + (g - dg) * a / 255, db + (b - db) * a / 255);
    }
}

/* scanline fill of a polygon already in screen coordinates */
static void raster(uint32_t c, const float *p, int n) {
    float lo = 1e9f, hi = -1e9f, xs[MAXV];
    for (int i = 0; i < n; i++) {
        if (p[i * 2 + 1] < lo) lo = p[i * 2 + 1];
        if (p[i * 2 + 1] > hi) hi = p[i * 2 + 1];
    }
    int y0 = (int)ceilf(lo - .5f), y1 = (int)ceilf(hi - .5f);
    if (y0 < s.cy0) y0 = s.cy0;
    if (y1 > s.cy1) y1 = s.cy1;
    for (int y = y0; y < y1; y++) {
        float sy = y + .5f;
        int k = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            float ax = p[j * 2], ay = p[j * 2 + 1], bx = p[i * 2], by = p[i * 2 + 1];
            if ((ay <= sy) == (by <= sy)) continue;
            float v = ax + (sy - ay) * (bx - ax) / (by - ay);
            int m = k++;
            while (m > 0 && xs[m - 1] > v) { xs[m] = xs[m - 1]; m--; }
            xs[m] = v;
        }
        for (int i = 0; i + 1 < k; i += 2)
            span(y, (int)ceilf(xs[i] - .5f), (int)ceilf(xs[i + 1] - .5f), c);
    }
}

void fill(uint32_t c, const float *xy, int n) {
    float p[MAXV * 2];
    if (n > MAXV) n = MAXV;
    for (int i = 0; i < n; i++) tx(xy[i * 2], xy[i * 2 + 1], &p[i * 2], &p[i * 2 + 1]);
    raster(c, p, n);
}
void box(uint32_t c, float x, float y, float w, float h) {
    float q[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    fill(c, q, 4);
}
void blob(float cx, float cy, float rx, float ry, uint32_t c) {
    float q[40];
    int n = (rx > 20 || ry > 20) ? 20 : 12;
    for (int i = 0; i < n; i++) {
        float a = i * 6.2831853f / n;
        q[i * 2] = cx + cosf(a) * rx;
        q[i * 2 + 1] = cy + sinf(a) * ry;
    }
    fill(c, q, n);
}
/* thick polyline with round joints and caps */
void stroke(uint32_t c, float width, const float *xy, int n, int closed) {
    float h = width / 2;
    for (int i = 0; i < (closed ? n : n - 1); i++) {
        const float *a = xy + i * 2, *b = xy + (i + 1) % n * 2;
        float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
        if (len < .01f) continue;
        float nx = -dy / len * h, ny = dx / len * h;
        float q[8] = {a[0] + nx, a[1] + ny, b[0] + nx, b[1] + ny, b[0] - nx, b[1] - ny, a[0] - nx, a[1] - ny};
        fill(c, q, 4);
    }
    for (int i = 0; i < n; i++) blob(xy[i * 2], xy[i * 2 + 1], h, h, c);
}
void arc(uint32_t c, float width, float cx, float cy, float r, float a0, float a1) {
    float q[32];
    for (int i = 0; i < 16; i++) {
        float a = a0 + (a1 - a0) * i / 15;
        q[i * 2] = cx + cosf(a) * r;
        q[i * 2 + 1] = cy + sinf(a) * r;
    }
    stroke(c, width, q, 16, 0);
}

/* 5x7 font */
static const struct { char ch; const char *rows; } FONT[] = {
 {'A',".###.#...##...#######...##...##...#"},{'B',"####.#...##...#####.#...##...#####."},
 {'C',".###.#...##....#....#....#...#.###."},{'D',"####.#...##...##...##...##...#####."},
 {'E',"######....#....####.#....#....#####"},{'F',"######....#....####.#....#....#...."},
 {'G',".###.#...##....#.####...##...#.####"},{'H',"#...##...##...#######...##...##...#"},
 {'I',".###...#....#....#....#....#...###."},{'J',"..###...#....#....#....#.#..#..##.."},
 {'K',"#...##..#.#.#..##...#.#..#..#.#...#"},{'L',"#....#....#....#....#....#....#####"},
 {'M',"#...###.###.#.##.#.##...##...##...#"},{'N',"#...###..##.#.##..###...##...##...#"},
 {'O',".###.#...##...##...##...##...#.###."},{'P',"####.#...##...#####.#....#....#...."},
 {'Q',".###.#...##...##...##.#.##..#..##.#"},{'R',"####.#...##...#####.#.#..#..#.#...#"},
 {'S',".#####....#.....###.....#....#####."},{'T',"#####..#....#....#....#....#....#.."},
 {'U',"#...##...##...##...##...##...#.###."},{'V',"#...##...##...##...##...#.#.#...#.."},
 {'W',"#...##...##...##.#.##.#.##.#.#.#.#."},{'X',"#...##...#.#.#...#...#.#.#...##...#"},
 {'Y',"#...##...#.#.#...#....#....#....#.."},{'Z',"#####....#...#...#...#...#....#####"},
 {'0',".###.#...##..###.#.###..##...#.###."},{'1',"..#...##....#....#....#....#...###."},
 {'2',".###.#...#....#...#...#...#...#####"},{'3',"####.....#....#.###.....#....#####."},
 {'4',"...#...##..#.#.#..#.#####...#....#."},{'5',"######....####.....#....##...#.###."},
 {'6',"..##..#...#....####.#...##...#.###."},{'7',"#####....#...#...#...#....#....#..."},
 {'8',".###.#...##...#.###.#...##...#.###."},{'9',".###.#...##...#.####....#...#..##.."},
 {'!',"..#....#....#....#....#.........#.."},{'?',".###.#...#....#...#...#.........#.."},
 {'.',"..........................##...##.."},{',',".........................##...#.#.."},
 {':',"......##...##........##...##......."},{'-',"...............#####..............."},
 {'+',".......#....#..#####..#....#......."},{'/',"....#....#...#...#...#...#....#...."},
 {'\'',"..#....#..........................."},{'*',".......#...###.#####.###..#.#......"},
};

static void cell(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        if (j >= s.cy0 && j < s.cy1) span(j, x, x + w, c);
}

/* centred on x, baseline at y; size is in the same units as the HTML canvas */
void text(const char *str, float x, float y, float size, uint32_t c, float maxw) {
    float X, Y, unit = fabsf(s.a);
    tx(x, y, &X, &Y);
    int k = (int)(size * unit / 8 + .5f), n = (int)strlen(str);
    if (k < 1) k = 1;
    while (k > 1 && n * 6 * k > maxw * unit) k--;
    int left = (int)X - (n * 6 - 1) * k / 2, top = (int)Y - 7 * k;
    for (int pass = 0; pass < 2; pass++)          /* dark drop outline, then the letters */
        for (int i = 0; i < n; i++) {
            char ch = str[i];
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            const char *rows = 0;
            for (unsigned f = 0; f < sizeof FONT / sizeof *FONT; f++)
                if (FONT[f].ch == ch) { rows = FONT[f].rows; break; }
            if (!rows) continue;
            for (int b = 0; b < 35; b++) {
                if (rows[b] != '#') continue;
                int px = left + i * 6 * k + b % 5 * k, py = top + b / 5 * k;
                if (pass) cell(px, py, k, k, c);
                else cell(px - 1, py - 1, k + 2, k + 2, H(0x160d2e));
            }
        }
}
