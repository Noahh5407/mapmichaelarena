/* Map Michael Arena - C port of the HTML game. World units match the original (800x420). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

#define F 340.0f
#define OUT H(0x140c0c)
#define MAXSHOTS 32
#define PTS(...) (const float[]){__VA_ARGS__}, (int)(sizeof((float[]){__VA_ARGS__}) / sizeof(float) / 2)

static const char *NAMES[8] = {"Map Michael", "Aura Dude", "Throttle", "Hayes", "TT Pengu",
    "Deshawn", "921 AFT", "The most famous man on the Internet"};
static const char *STAGES[8] = {"Harbor Docks", "Temple Yard", "Night Rooftop", "Snow Summit",
    "Lava Forge", "Desert Canyon", "Coral Reef", "Space Station"};

enum { A_NONE, A_PUNCH, A_KICK, A_SPECIAL };
enum { CRICKET, WAVE, BURGER, HONEY, TURTLE, BOOM };
enum { TITLE, HELP, FIGHTER, STAGE, FIGHT };

typedef struct { int who, dir, act, t, stun, duck, block, ice; float x, y, vy, hp, meter; } Fighter;
typedef struct { int used, kind, own, dir, life, phase, boom; float x, y; } Shot;
typedef struct { int left, right, up, down, punch, kick, special, block; } Ctl;

static Fighter p[2];
static Shot shots[MAXSHOTS];
static int screen, chosen, pick, stage, cur, wins[2], wait_, over, frames, quit;
static char msg[64];
static unsigned ms;

static float rnd(void) { return rand() / (RAND_MAX + 1.0f); }

/* ---------------------------------------------------------------- rules --- */

static Fighter make(int who, float px, int dir) {
    return (Fighter){.who = who, .x = px, .y = F, .dir = dir, .hp = 100};
}
static void new_round(void) {
    p[0] = make(pick, 220, 1); p[1] = make(chosen, 580, -1);
    memset(shots, 0, sizeof shots);
    frames = 60 * 60; over = 0; strcpy(msg, "Fight!"); wait_ = 60;
}
static Shot *add_shot(int kind, int own, float x, float y) {
    for (int i = 0; i < MAXSHOTS; i++)
        if (!shots[i].used) {
            shots[i] = (Shot){.used = 1, .kind = kind, .own = own, .dir = p[own].dir,
                              .life = 120, .x = x, .y = y};
            return &shots[i];
        }
    return NULL;
}
static void hurt(Fighter *o, float dmg, int from) {
    if (o->block && o->dir != from) dmg *= .15f;
    else { o->stun = 16; o->act = A_NONE; }
    o->hp = fmaxf(0, o->hp - dmg);
    o->x += from * (o->block ? 8 : 22);
}
static float need(const Fighter *f) { return f->who == 5 ? 100 : 50; }

static void control(Fighter *f, const Fighter *o, Ctl c) {
    if (f->ice) f->ice--;
    if (f->stun) { f->stun--; f->block = 0; return; }
    f->dir = o->x > f->x ? 1 : -1;
    int ground = f->y >= F;
    f->block = c.block && ground && !f->act;
    f->duck = c.down && ground;
    if (!f->block && !f->duck) f->x += (c.right - c.left) * (f->who ? 4.0f : 4.5f);
    if (c.up && ground) f->vy = -14;
    if (!f->act && !f->block) {
        if (c.punch) { f->act = A_PUNCH; f->t = 0; }
        else if (c.kick) { f->act = A_KICK; f->t = 0; }
        else if (c.special && f->meter >= need(f)) { f->act = A_SPECIAL; f->t = 0; f->meter -= need(f); }
    }
}

static void special(int me) {
    Fighter *f = &p[me], *o = &p[1 - me];
    Shot *s;
    switch (f->who) {
    case 0:
        for (int i = 0; i < 3; i++)
            if ((s = add_shot(CRICKET, me, f->x + f->dir * (30 - i * 40), F))) s->phase = i;
        break;
    case 1:
        for (int d = -1; d <= 1; d += 2)
            if ((s = add_shot(WAVE, me, f->x, F))) s->dir = d;
        break;
    case 3:
        for (int i = 0; i < 3; i++) add_shot(BURGER, me, o->x + (i - 1) * 80, -40 - i * 90);
        break;
    case 5:
        f->hp = fminf(100, f->hp + 35);
        if ((s = add_shot(HONEY, me, fmaxf(40, fminf(760, f->x + f->dir * 100)), F))) s->life = 480;
        break;
    case 6:
        for (int i = 0; i < MAXSHOTS; i++)
            if (shots[i].used && shots[i].kind == TURTLE && shots[i].own == me) shots[i].used = 0;
        if ((s = add_shot(TURTLE, me, f->x + f->dir * 50, F))) s->life = 600;
        break;
    case 7:
        if (fabsf(o->x - f->x) < 320) { o->stun = 90; o->act = A_NONE; }
        break;
    }
}

static void attack(int me) {
    Fighter *f = &p[me], *o = &p[1 - me];
    if (!f->act) return;
    f->t++;
    float d = (o->x - f->x) * f->dir;
    int kick = f->act == A_KICK;
    if (f->act == A_SPECIAL) {
        int w = f->who;
        if (f->t == 12) special(me);
        /* Throttle drives a car into them, TT Pengu belly-slides and freezes them */
        if ((w == 2 || w == 4) && f->t > 12 && f->t < 34) {
            f->x += f->dir * (w == 2 ? 13 : 10);
            if (fabsf(o->x - f->x) < 70 && f->y - o->y < 60) {
                hurt(o, w == 2 ? 22 : 12, f->dir);
                if (w == 4 && !o->block) { o->stun = 75; o->ice = 75; }
                f->t = 34;
            }
        }
        if (f->t > 40) f->act = A_NONE;
        return;
    }
    int hit = kick ? 14 : 8;
    float reach = f->who == 1 ? (kick ? 125 : 115) : (kick ? 110 : 90);
    /* Aura Dude's strikes are sound waves: longer reach, less damage */
    if (f->t == hit && d > 0 && d < reach && fabsf(o->y - f->y) < 80 && !(o->duck && !kick && !f->duck)) {
        hurt(o, (kick ? 11 : 6) - (f->who == 1 ? 1 : 0), f->dir);
        f->meter = fminf(100, f->meter + 7);
    }
    if (f->t > (kick ? 30 : 18)) f->act = A_NONE;
}

static Ctl ai(const Fighter *f, const Fighter *o) {
    Ctl c = {0};
    float d = fabsf(o->x - f->x), r = rnd();
    int *toward = o->x < f->x ? &c.left : &c.right, *away = o->x < f->x ? &c.right : &c.left;
    const Shot *threat = NULL;
    for (int i = 0; i < MAXSHOTS && !threat; i++) {
        const Shot *q = &shots[i];
        if (q->used && &p[q->own] == o && q->kind <= BURGER && fabsf(q->x - f->x) < 100) threat = q;
    }
    /* specials are aimed: heal when hurt, dash and grin only when in range */
    int range = f->who == 5 ? f->hp < 70 : f->who == 7 ? d < 300 : (f->who == 2 || f->who == 4) ? d < 280 : d > 90;
    if (f->meter >= need(f) && range && r < .08f) { c.special = 1; return c; }
    if (threat) {
        if (threat->kind == BURGER) *away = 1;
        else c.up = 1;
        return c;
    }
    if (o->act && d < 140 && r < .6f) { c.block = 1; return c; }
    if (o->stun && d > 85) *toward = 1;
    else if (d > 100) { *toward = 1; c.up = r < .006f; }
    else {
        c.punch = r < .08f; c.kick = r > .94f;
        if (o->block && r < .2f) { c.punch = 0; c.kick = 1; }
        if (f->hp < o->hp && r > .5f && r < .6f) *away = 1;
    }
    return c;
}

static int update_shot(Shot *s) {
    Fighter *own = &p[s->own], *o = &p[1 - s->own];
    float gap = fabsf(o->x - s->x);
    switch (s->kind) {
    case BOOM: return --s->boom > 0;
    case TURTLE:
        s->x += s->dir * 3;
        if (s->x < 30 || s->x > 770) s->dir = -s->dir;
        if (o->vy > 0 && o->y < F && o->y > F - 50 && gap < 45) {
            o->block = 0; hurt(o, 28, s->dir);
            s->kind = BOOM; s->boom = 24;
            return 1;
        }
        return --s->life > 0;
    case CRICKET:
        s->x += s->dir * 6;
        s->y = F - fabsf(sinf(s->life / 9.0f + s->phase)) * 90;
        if (fabsf(o->x - s->x) < 35 && s->y > o->y - 120) { hurt(o, 7, s->dir); return 0; }
        break;
    case WAVE:
        s->x += s->dir * 9;
        if (fabsf(o->x - s->x) < 30 && o->y > F - 40) { hurt(o, 18, s->dir); return 0; }
        break;
    case BURGER:
        s->y += 6;
        if (s->y > o->y - 140 && s->y < o->y && gap < 40) { hurt(o, 11, own->dir); return 0; }
        if (s->y > F) return 0;
        break;
    case HONEY:
        if (gap < 45 && o->y >= F) { o->stun = 60; return 0; }
        break;
    }
    return --s->life > 0 && s->x > -50 && s->x < 850;
}

void game_step(int held) {
    ms += 16;
    if (screen != FIGHT) return;
    if (wait_) {
        if (!--wait_) {
            if (over) { if (wins[0] >= 2 || wins[1] >= 2) wins[0] = wins[1] = 0; new_round(); }
            else msg[0] = 0;
        }
        return;
    }
    Ctl c = {!!(held & IN_LEFT), !!(held & IN_RIGHT), !!(held & (IN_UP | IN_JUMP)), !!(held & IN_DOWN),
             !!(held & IN_PUNCH), !!(held & IN_KICK), !!(held & IN_SPECIAL), !!(held & IN_BLOCK)};
    control(&p[0], &p[1], c);
    control(&p[1], &p[0], ai(&p[1], &p[0]));
    for (int i = 0; i < 2; i++) {
        Fighter *f = &p[i];
        attack(i);
        f->vy += .8f; f->y = fminf(F, f->y + f->vy);
        if (f->y == F) f->vy = 0;
        f->x = fmaxf(40, fminf(760, f->x));
        f->meter = fminf(100, f->meter + .02f);
    }
    for (int i = 0; i < MAXSHOTS; i++)
        if (shots[i].used && !update_shot(&shots[i])) shots[i].used = 0;
    frames--;
    if (p[0].hp <= 0 || p[1].hp <= 0 || frames <= 0) {
        over = 1; wait_ = 150;
        if (p[0].hp == p[1].hp) strcpy(msg, "Draw!");
        else {
            int w = p[0].hp > p[1].hp ? 0 : 1;
            wins[w]++;
            snprintf(msg, sizeof msg, "%s%s", p[w].who == 7 ? "Most Famous Man" : NAMES[p[w].who],
                     wins[w] >= 2 ? " wins the match!" : " wins the round");
        }
    }
}

/* -------------------------------------------------------------- drawing --- */

static void line(uint32_t c, float w, const float *xy, int n) { stroke(c, w, xy, n, 0); }
static void poly(uint32_t c, const float *xy, int n) { stroke(OUT, 5, xy, n, 1); fill(c, xy, n); }

typedef struct { uint32_t hi, lo; } Tone;
#define T(a, b) (Tone){H(a), H(b)}

/* outlined, two-tone limb: arcade sprite shading */
static void limb(Tone c, float w, const float *xy, int n) {
    float q[16];
    line(OUT, w + 6, xy, n);
    line(c.lo, w, xy, n);
    for (int i = 0; i < n; i++) { q[i * 2] = xy[i * 2] + w * .14f; q[i * 2 + 1] = xy[i * 2 + 1] - w * .14f; }
    line(c.hi, w * .55f, q, n);
}
static void orb(float cx, float cy, float rx, float ry, Tone c) {
    blob(cx, cy, rx + 3, ry + 3, OUT);
    blob(cx, cy, rx, ry, c.lo);
    blob(cx + rx * .15f, cy - ry * .15f, rx * .72f, ry * .72f, c.hi);
}
static void car(float cx, float cy, float sc, int d) {
    g_push(); g_translate(cx, cy); g_scale(sc * d, sc);
    box(H(0xe22d4b), -35, -10, 70, 22); box(H(0xe22d4b), -18, -28, 36, 20);
    box(H(0xbdf3ff), -12, -24, 26, 13);
    blob(-21, 13, 11, 11, H(0x111111)); blob(21, 13, 11, 11, H(0x111111));
    g_pop();
}

static void draw_fighter(const Fighter *f) {
    const Tone LOOK[8][3] = { /* skin, top, legs */
        {T(0xd89c70, 0xa86c44), T(0xe04028, 0x98201c), T(0xe8e0c8, 0xa89c80)},
        {T(0xffffff, 0xb8b4d0), T(0x8850d8, 0x502890), T(0xffffff, 0xb8b4d0)},
        {T(0xf89830, 0xb85810), T(0x3880c8, 0x205088), T(0x305880, 0x1c3458)},
        {T(0xc8d0d8, 0x707888), T(0x80d040, 0x488820), T(0x909aa8, 0x505868)},
        {T(0x3888f0, 0x1850a8), T(0xf0f8ff, 0xa8c0d8), T(0xf89830, 0xb85810)},
        {T(0x8a5434, 0x5c341c), T(0x20a890, 0x106858), T(0x404048, 0x222228)},
        {T(0x8c5830, 0x603818), T(0x788840, 0x4c5828), T(0x8c5830, 0x603818)},
        {T(0xf0b888, 0xc08860), T(0xe8c030, 0xa08018), T(0x303048, 0x181828)}};
    Tone skin = LOOK[f->who][0], top = LOOK[f->who][1], leg = LOOK[f->who][2];
    int on = f->act && f->t > 4, punch = on && f->act == A_PUNCH, kick = on && f->act == A_KICK;
    float b = f->act || f->stun ? 0 : sinf(ms / 140.0f) * 3;
    const Tone hair = T(0x38221c, 0x1c100c);
    const uint32_t ink = H(0x1c100c);

    blob(f->x, F + 4, 48, 9, HA(0, 0x66));
    g_push(); g_translate(f->x, f->y); g_scale(f->dir, 1);
    if (f->stun) g_rotate(-.22f);
    int rush = f->act == A_SPECIAL && f->t > 12 && f->t < 34;
    if (rush && f->who == 4) { g_translate(-70, -35); g_rotate(1.4f); }
    if (f->duck) g_scale(1, .68f);
    if (f->who == 1 && f->meter >= 50) blob(0, -75, 55 + b, 90 + b, HA(0x80f0ff, 0x44));
    if (f->who == 2) limb(skin, 9, PTS(-10, -60, -48, -66, -52, -105 + b * 3));
    limb(leg, 21, PTS(-10, -62, -34, -36, -38, -7)); orb(-34, -5, 14, 7, skin);
    if (kick) { limb(leg, 21, PTS(10, -62, 48, -68, 88, -74)); orb(94, -72, 14, 8, skin); }
    else      { limb(leg, 21, PTS(10, -62, 30, -36, 28, -7));  orb(34, -5, 14, 8, skin); }
    limb(skin, 14, PTS(-16, -102 + b, -32, -78 + b, -8, -76 + b));
    poly(top.lo, PTS(-28, -112 + b, 28, -112 + b, 15, -60, -15, -60));
    poly(top.hi, PTS(-8, -108 + b, 25, -108 + b, 13, -68, -4, -68));
    box(OUT, -18, -66, 36, 10); box(H(0xf8c830), -4, -65, 11, 8);

    g_push(); g_translate(2, b);
    switch (f->who) {
    case 1:
        orb(-9, -163, 8, 27, skin); orb(13, -163, 8, 27, skin); blob(13, -163, 3, 18, H(0xf890b0));
        orb(3, -130, 21, 20, skin); blob(13, -135, 4, 4, H(0xc01858)); blob(24, -126, 4, 3, H(0xf890b0));
        blob(17, -118, 6, f->act ? 7 : 2, OUT);
        break;
    case 2:
        poly(skin.hi, PTS(-18, -140, -14, -166, 2, -148)); poly(skin.hi, PTS(6, -148, 24, -166, 22, -138));
        orb(3, -130, 22, 20, skin);
        for (int i = -10; i <= 10; i += 10) line(skin.lo, 4, PTS(i, -149, i + 2, -141));
        blob(16, -121, 11, 8, H(0xf8e0b8)); blob(24, -125, 4, 3, H(0xc01858));
        box(OUT, -17, -138, 40, 6); orb(14, -135, 6, 6, T(0xc0f0ff, 0x70b0d0));
        break;
    case 3:
        line(OUT, 5, PTS(2, -160, 2, -176)); orb(2, -177, 5, 5, T(0xff5050, 0xa01818));
        orb(2, -144, 29, 19, T(0xe8a040, 0xb06820));
        box(H(0xfff0c0), -14, -153, 5, 3); box(H(0xfff0c0), 2, -158, 5, 3); box(H(0xfff0c0), 18, -152, 5, 3);
        box(OUT, -31, -141, 66, 31); box(H(0x60c030), -28, -138, 60, 6); box(H(0xf8d020), -28, -132, 60, 5);
        box(H(0x703818), -28, -127, 60, 9); box(H(0xe8a040), -28, -118, 60, 6);
        box(OUT, 0, -137, 30, 12); box(H(0x40f8a0), 7, -134, 7, 6); box(H(0x40f8a0), 20, -134, 7, 6);
        break;
    case 4:
        orb(2, -132, 24, 24, skin); orb(10, -128, 14, 16, T(0xffffff, 0xc8d8e8)); blob(13, -135, 3, 5, OUT);
        poly(H(0xf89830), PTS(18, -128, 40, -121, 18, -115));
        box(H(0xe02848), -20, -113, 42, 9);
        break;
    case 5:
        orb(0, -137, 23, 22, hair); orb(7, -127, 16, 18, skin); blob(3, -144, 19, 9, ink);
        for (int i = 0; i < 3; i++) {
            float a = -20 + i * 8;
            line(ink, 8, PTS(a + 4, -148, a - 7, -126, a - 5, -102 + i * 3));
        }
        line(ink, 7, PTS(8, -148, 24, -138, 27, -124));
        box(OUT, 12, -132, 7, 5); box(OUT, 12, -117, 11, 3);
        break;
    case 6:
        orb(-16, -154, 10, 10, skin); orb(22, -154, 10, 10, skin); orb(3, -134, 25, 22, skin);
        orb(17, -125, 12, 9, T(0xd8a870, 0xb08050));
        blob(13, -140, 4, 5, OUT); blob(14, -141, 1.5f, 1.5f, H(0xffffff)); blob(25, -129, 5, 4, OUT);
        box(OUT, -24, -162, 54, 16); box(H(0xf8d020), -21, -159, 48, 10); box(OUT, 20, -152, 20, 6);
        break;
    case 7:
        orb(1, -134, 21, 24, skin);
        poly(H(0x583820), PTS(-21, -134, -23, -154, -6, -164, 16, -161, 24, -148, 10, -150, -8, -146, -12, -132));
        blob(-9, -132, 5, 7, H(0xc08860));
        for (int a = 5; a <= 17; a += 12) {
            blob(a, -138, 4, 3, H(0xffffff)); blob(a + 1, -138, 2, 2.5f, H(0x385878));
            line(H(0x583820), 2.5f, PTS(a - 4, -144, a + 4, -145));
        }
        line(H(0xa87048), 3, PTS(13, -136, 18, -128, 13, -127));
        fill(H(0xffffff), PTS(19, -122, 17.8f, -117.5f, 14.5f, -114.2f, 10, -113, 5.5f, -114.2f, 2.2f, -117.5f, 1, -122));
        line(H(0x883830), 2.5f, PTS(1, -122, 5, -116, 11, -113, 16, -116, 19, -122, 1, -122));
        break;
    default:
        orb(-1, -142, 31, 28, hair); orb(7, -127, 16, 18, skin); blob(4, -145, 20, 8, ink);
        box(OUT, 11, -135, 11, 4); box(OUT, 14, -130, 5, 5); box(OUT, 11, -117, 11, 3);
    }
    g_pop();

    float hx, hy;
    if (punch)         { limb(skin, 15, PTS(16, -102, 46, -102, 78, -102));          hx = 78; hy = -102; }
    else if (f->block) { limb(skin, 15, PTS(16, -102 + b, 36, -86, 30, -124));       hx = 30; hy = -124; }
    else               { limb(skin, 15, PTS(16, -102 + b, 34, -80 + b, 46, -106 + b)); hx = 46; hy = -106 + b; }
    if (f->who == 2) car(punch ? hx + 10 : kick ? 98 : hx, punch ? hy : kick ? -72 : hy, .6f, 1);
    else orb(hx, hy, 11, 11, skin);
    if (f->who == 0 && (punch || kick))
        for (int r = 14; r <= 26; r += 12) arc(H(0xb8ff4a), 5, punch ? 86 : 96, punch ? -102 : -74, r, -.9f, .9f);
    if (f->who == 1 && (punch || kick))
        for (int r = 30; r <= 74; r += 22) arc(H(0x80f0ff), 5, 24, -118, r + (kick ? 14 : 0), -.55f, .55f);
    if (f->who == 5 && f->act == A_SPECIAL) {
        poly(H(0xf8b818), PTS(14, -122, 40, -132, 48, -108, 22, -98));
        box(H(0xfff0c0), 24, -117, 14, 9);
        g_push(); g_scale(f->dir, 1); text("+HP", 0, -185, 22, H(0x60f870), 760); g_pop(); /* not mirrored */
    }
    if (f->who == 7 && f->act == A_SPECIAL && f->t >= 10) {
        const float g[3][2] = {{40, -130}, {60, -105}, {52, -155}};
        for (int i = 0; i < 3; i++) {
            box(H(0xffffff), g[i][0] - 12, g[i][1] - 2, 24, 5);
            box(H(0xffffff), g[i][0] - 2, g[i][1] - 12, 5, 24);
        }
    }
    if (f->stun > 16)
        for (int i = 0; i < 3; i++) {
            float a = ms / 150.0f + i * 2.1f;
            box(H(0xf8e830), cosf(a) * 30 - 5, -190 + sinf(a) * 9, 10, 10);
        }
    if (rush && f->who == 2) car(0, -40, 2.3f, 1);
    g_pop();
    if (f->ice) box(HA(0xa0e8ff, 0x88), f->x - 45, f->y - 170, 90, 170);
}

static void scene(int n) {
    static const unsigned SKY[8][3] = {
        {0x3868c8, 0x68a0e0, 0xa8d0f0}, {0xe06030, 0xf09040, 0xf8c868}, {0x100828, 0x201048, 0x402870},
        {0x5888c0, 0x88b8e0, 0xc8e0f0}, {0x200808, 0x501008, 0x902810}, {0xf0a050, 0xf8c070, 0xf8e0a0},
        {0x104878, 0x1868a0, 0x2088b0}, {0x04040c, 0x080818, 0x101028}};
    static const unsigned GROUND[8] = {0x986838, 0xa89880, 0x585868, 0xd8e8f8, 0x483030, 0xd89850, 0xc8b878, 0x788090};
    static const unsigned SEAM[8] = {0x684018, 0x706050, 0x343444, 0x90a8c8, 0xf86010, 0xa86828, 0x988848, 0x40e8f8};
    box(H(SKY[n][0]), 0, -60, 800, 150);              /* extra sky: the 3DS screen is taller */
    box(H(SKY[n][1]), 0, 90, 800, 90);
    box(H(SKY[n][2]), 0, 180, 800, 240);
    switch (n) {
    case 0:
        box(H(0x205880), 0, 230, 800, 110);
        for (int i = 0; i < 14; i++) box(H(0x88c0e0), fmodf(i * 67 + ms / 60.0f, 800), 245 + (i * 29) % 80, 30, 4);
        poly(H(0x702820), PTS(60, 215, 360, 215, 330, 270, 95, 270));
        box(H(0xe8e0d0), 140, 170, 120, 45); box(H(0xc03020), 220, 125, 30, 45);
        {
            const float cr[4][2] = {{520, 270}, {590, 270}, {555, 205}, {690, 270}};
            for (int i = 0; i < 4; i++) {
                float a = cr[i][0], b = cr[i][1];
                poly(H(0xa86830), PTS(a, b, a + 65, b, a + 65, b + 65, a, b + 65));
                line(H(0x704018), 6, PTS(a, b, a + 65, b + 65));
            }
        }
        break;
    case 1:
        poly(H(0x784860), PTS(0, 300, 180, 110, 380, 300)); poly(H(0x603850), PTS(300, 300, 560, 80, 800, 300));
        box(H(0xe8d8b0), 220, 200, 360, 140);
        poly(H(0x287060), PTS(180, 205, 260, 140, 540, 140, 620, 205));
        poly(H(0x287060), PTS(260, 140, 320, 95, 480, 95, 540, 140));
        box(H(0xb02818), 240, 205, 22, 135); box(H(0xb02818), 320, 205, 22, 135);
        box(H(0xb02818), 460, 205, 22, 135); box(H(0xb02818), 540, 205, 22, 135);
        box(H(0x401810), 370, 245, 60, 95);
        break;
    case 2:
        blob(650, 80, 40, 40, H(0xf8f0c0));
        for (int i = 0; i < 9; i++) {
            int h = 110 + (i * 61) % 130;
            box(H(0x180c30), i * 92, F - h, 75, h);
            for (int j = 0; j < 12; j++)
                if ((i + j * 5) % 3) box(H(0xf8d048), i * 92 + 10 + j % 3 * 22, F - h + 12 + (j / 3) * 24, 10, 12);
        }
        if (screen != TITLE && screen != HELP) { /* would clash with the title */
            box(H(0xe02878), 310, 120, 180, 50);
        text("ARENA", 400, 157, 32, H(0xffffff), 760);
        }
        break;
    case 3: {
        const float pk[3][2] = {{180, 90}, {480, 60}, {700, 130}};
        for (int i = 0; i < 3; i++) {
            float a = pk[i][0], h = pk[i][1];
            poly(H(0x687898), PTS(a - 220, F, a, h, a + 220, F));
            poly(H(0xf8f8ff), PTS(a - 64, h + 73, a, h, a + 64, h + 73));
        }
        for (int i = 0; i < 40; i++) box(H(0xffffff), (i * 97) % 800, fmodf(i * 53 + ms / 30.0f, F), 5, 5);
        break;
    }
    case 4:
        poly(H(0x301818), PTS(120, F, 320, 90, 480, 90, 680, F));
        poly(H(0xf86010), PTS(320, 90, 480, 90, 440, 120, 420, 240, 390, 130, 350, 115));
        for (int i = 0; i < 20; i++) blob((i * 131) % 800, F - fmodf(i * 47 + ms / 20.0f, F), 4, 4, H(0xf8c030));
        break;
    case 5:
        blob(140, 90, 45, 45, H(0xfff0a0));
        poly(H(0xb85830), PTS(0, F, 40, 150, 170, 150, 220, F));
        poly(H(0xa04820), PTS(560, F, 610, 110, 740, 110, 800, F));
        for (int a = 300; a <= 470; a += 170) {
            line(H(0x387838), 24, PTS(a, F, a, 220));
            line(H(0x387838), 16, PTS(a, 290, a - 35, 285, a - 35, 250));
            line(H(0x387838), 16, PTS(a, 270, a + 35, 265, a + 35, 230));
        }
        break;
    case 6: {
        const unsigned coral[3] = {0xe86080, 0xf0a030, 0x40b070};
        for (int i = 0; i < 9; i++)
            line(H(coral[i % 3]), 14, PTS(i * 95 + 20, F, i * 95 + 40, 290 - (i * 37) % 90, i * 95 + 15, 240 - (i * 37) % 90));
        for (int i = 0; i < 5; i++) {
            float a = fmodf(i * 190 + ms / 25.0f, 900) - 50, h = 80 + i * 38;
            orb(a, h, 22, 12, T(0xf8d830, 0xc09010));
            poly(H(0xf89020), PTS(a - 20, h, a - 36, h - 12, a - 36, h + 12));
        }
        for (int i = 0; i < 20; i++) blob((i * 89) % 800, F - fmodf(i * 61 + ms / 15.0f, F), 4, 4, HA(0xc0f0ff, 0x88));
        break;
    }
    default:
        for (int i = 0; i < 60; i++) box(H(0xffffff), (i * 137) % 800, (i * 71) % 320, 3, 3);
        orb(610, 120, 75, 75, T(0x3880d8, 0x1850a0)); blob(590, 100, 30, 18, H(0x48a850));
        for (int a = 0; a <= 720; a += 240) box(H(0x606878), a, -60, 26, F + 60);
        box(H(0x808898), 0, 235, 800, 16);
    }
    box(H(GROUND[n]), 0, F, 800, 80);
    for (int i = -400; i <= 1200; i += 90)
        line(H(SEAM[n]), 4, PTS((i - 400) * .7f + 400, F, (i - 400) * 1.5f + 400, 420));
    box(OUT, 0, F, 800, 5);
}

static void draw_shot(const Shot *s) {
    switch (s->kind) {
    case BOOM: {
        float r = 90 - s->boom * 2;
        blob(s->x, F - 25, r, r * .8f, H(0xf86010)); blob(s->x, F - 25, r * .55f, r * .45f, H(0xf8e830));
        break;
    }
    case TURTLE: {
        g_push(); g_translate(s->x, F); g_scale(s->dir, 1);
        float w = sinf(ms / 70.0f) * 4;
        box(OUT, -20 + w, -10, 12, 12); box(OUT, 10 - w, -10, 12, 12);
        orb(26, -16, 10, 9, T(0x80d850, 0x489028)); orb(0, -18, 25, 16, T(0x38a048, 0x1c6028));
        box(H(ms % 500 < 250 ? 0xf83020 : 0x801810), -6, -38, 12, 9);
        g_pop();
        break;
    }
    case CRICKET:
        orb(s->x, s->y - 10, 15, 9, T(0x90e040, 0x489820));
        line(H(0x489820), 4, PTS(s->x - 8, s->y - 8, s->x - 16, s->y - 28, s->x - 22, s->y));
        blob(s->x + s->dir * 9, s->y - 13, 3, 3, H(0x111111));
        break;
    case WAVE:
        for (int i = 0; i < 3; i++) {
            float h = i == 1 ? 75 : i == 2 ? 45 : 40;
            box(H(0x80f0ff), s->x - s->dir * i * 18, F - h, 10, h);
        }
        break;
    case BURGER:
        orb(s->x, s->y - 12, 24, 13, T(0xe8a040, 0xb06820));
        box(H(0x60c030), s->x - 26, s->y - 6, 52, 6); box(H(0x703818), s->x - 24, s->y, 48, 9);
        box(H(0xe8a040), s->x - 22, s->y + 9, 44, 7);
        break;
    case HONEY:
        blob(s->x, F + 2, 50, 9, H(0xf8b818)); blob(s->x - 12, F, 14, 4, H(0xfff0a0));
        break;
    }
}

/* -------------------------------------------------------------- screens --- */

static void spot(int i, float *L, float *Top) { *L = 22 + i % 4 * 192; *Top = 76 + i / 4 * 156; }
static void cellpos(int i, float *L, float *Top) { *L = 252 + i % 4 * 134; *Top = 82 + i / 4 * 140; }
static Fighter portrait(int i) { return (Fighter){.who = i, .dir = 1}; }

static void render_fight(void) {
    scene(stage);
    draw_fighter(&p[0]); draw_fighter(&p[1]);
    for (int i = 0; i < MAXSHOTS; i++) if (shots[i].used) draw_shot(&shots[i]);
    g_push(); g_translate(0, -52);                     /* HUD hugs the top edge */
    for (int i = 0; i < 2; i++) {
        const Fighter *f = &p[i];
        float L = i ? 440 : 40, w = f->hp * 3.2f;
        box(H(0xf8f8f8), L - 4, 16, 328, 30); box(H(0xc01818), L, 20, 320, 22);
        box(H(0xf8d820), i ? L : L + 320 - w, 20, w, 22);
        box(OUT, L, 50, 160, 9);
        box(H(f->meter >= need(f) ? 0x40e8f8 : 0x888888), L, 50, f->meter * 1.6f, 9);
        char label[48];
        snprintf(label, sizeof label, "%s %s", f->who == 7 ? "Most Famous Man" : NAMES[f->who],
                 wins[i] >= 2 ? "**" : wins[i] ? "*" : "");
        text(label, L + 160, 86, 20, H(0xf8f8f8), 320);
    }
    char t[16];
    snprintf(t, sizeof t, "%d", (frames + 59) / 60);
    text("KO", 400, 42, 30, H(0xf83818), 760); text(t, 400, 88, 34, H(0xf8d820), 760);
    g_pop();
    if (msg[0]) text(msg, 400, 180, 38, H(0xf8d820), 780);
}

static void render_title(void) {
    scene(2);
    box(HA(0, 0x88), 0, -60, 800, 480);
    if (screen == HELP) {
        static const char *L[] = {"Win two rounds to take the match.", "Circle Pad / D-Pad: move and duck",
            "B or Up: jump", "Y punch   A kick   X special", "L or R: block",
            "Land hits to fill the blue special bar."};
        text("HOW TO PLAY", 400, 55, 36, H(0xf8c830), 760);
        for (int i = 0; i < 6; i++) text(L[i], 400, 110 + i * 40, 19, H(0xffffff), 780);
        text("Press A to go back", 400, 390, 18, H(0xf8e830), 760);
        return;
    }
    text("MAP MICHAEL", 400, 85, 62, H(0xf8c830), 780);
    text("ARENA", 400, 150, 62, H(0xf83818), 780);
    const char *menu[2] = {"1 Player", "How to Play"};
    for (int i = 0; i < 2; i++) {
        box(H(i == cur ? 0xf8e830 : 0x8888a8), 255, 210 + i * 70, 290, 50);
        box(H(0x283878), 260, 215 + i * 70, 280, 40);
        text(menu[i], 400, 242 + i * 70, 22, H(i == cur ? 0xf8e830 : 0xffffff), 280);
    }
    text("Press A, or tap below", 400, 390, 16, H(0xffffff), 760);
}

static void render_select(void) {
    int st = screen == STAGE;
    uint32_t sel = H(ms % 400 < 200 ? 0xf83818 : 0xf8e830);
    box(H(0x101048), 0, -60, 800, 480);
    for (int i = -2; i < 14; i++) box(H(0x181868), 0, i * 32, 800, 14);
    text(st ? "SELECT STAGE" : "PLAYER SELECT", 400, 48, 36, H(0xf8c830), 760);
    float L, Top;
    if (st) {
        for (int i = 0; i < 8; i++) {
            spot(i, &L, &Top);
            box(i == cur ? sel : H(0xc8c8d8), L - 5, Top - 5, 190, 130);
            g_push(); g_clip(L, Top, 180, 120); g_translate(L, Top); g_scale(.225f, .286f); scene(i); g_pop();
            text(STAGES[i], L + 90, Top + 146, 15, H(0xffffff), 186);
        }
    } else {
        box(H(0xf8c830), 16, 76, 220, 284); box(H(0x283878), 21, 81, 210, 274);
        Fighter f = portrait(cur);
        g_push(); g_clip(21, 81, 210, 274); g_translate(118, 345); g_scale(1.35f, 1.35f); draw_fighter(&f); g_pop();
        for (int i = 0; i < 8; i++) {
            cellpos(i, &L, &Top);
            box(i == cur ? sel : H(0x8888a8), L - 4, Top - 4, 132, 136);
            Fighter m = portrait(i);
            g_push(); g_clip(L, Top, 124, 128);
            box(H(i == cur ? 0x4868c0 : 0x283878), L, Top, 124, 128);
            g_translate(L + 60, Top + 225); g_scale(1.25f, 1.25f); draw_fighter(&m); g_pop();
        }
        text(NAMES[cur], 400, 392, 22, H(0xffffff), 780);
    }
}

void game_render_top(uint16_t *fb) {
    g_target(fb, TOP_W, TOP_H);
    g_scale(.5f, .5f); g_translate(0, 60);
    if (screen == FIGHT) render_fight();
    else if (screen == TITLE || screen == HELP) render_title();
    else render_select();
}

/* bottom (touch) screen: a list of buttons per screen */
typedef struct { int x, y, w, h; const char *label; } Button;

static int buttons(Button *b) {
    if (screen == TITLE) {
        b[0] = (Button){40, 60, 240, 50, "1 Player"};
        b[1] = (Button){40, 130, 240, 50, "How to Play"};
        return 2;
    }
    if (screen == HELP) { b[0] = (Button){40, 170, 240, 44, "Back"}; return 1; }
    if (screen == FIGHT) {
        b[0] = (Button){20, 188, 136, 40, "Main Menu"};
        b[1] = (Button){164, 188, 136, 40, "Characters"};
        return 2;
    }
    for (int i = 0; i < 8; i++)
        b[i] = (Button){6 + i % 2 * 156, 30 + i / 2 * 52, 152, 46,
                        screen == STAGE ? STAGES[i] : i == 7 ? "Famous Man" : NAMES[i]};
    return 8;
}

void game_render_bottom(uint16_t *fb) {
    g_target(fb, BOT_W, BOT_H);
    box(H(0x101048), 0, 0, BOT_W, BOT_H);
    Button b[8];
    int n = buttons(b);
    for (int i = 0; i < n; i++) {
        int lit = screen != FIGHT && screen != HELP && i == cur;
        box(H(lit ? 0xf8e830 : 0x8888a8), b[i].x, b[i].y, b[i].w, b[i].h);
        box(H(0x283878), b[i].x + 3, b[i].y + 3, b[i].w - 6, b[i].h - 6);
        text(b[i].label, b[i].x + b[i].w / 2, b[i].y + b[i].h / 2 + 4, 10, H(lit ? 0xf8e830 : 0xffffff), b[i].w);
    }
    if (screen == FIGHT) {
        static const char *L[] = {"Circle Pad: move / duck", "B or Up: jump", "Y: punch    A: kick",
                                  "X: special    L/R: block"};
        text("CONTROLS", 160, 30, 16, H(0xf8c830), 320);
        for (int i = 0; i < 4; i++) text(L[i], 160, 66 + i * 28, 10, H(0xffffff), 320);
    } else if (screen == FIGHTER || screen == STAGE)
        text(screen == STAGE ? "Tap a stage   B: back" : "Tap a fighter   B: back", 160, 18, 10, H(0xffffff), 320);
    else if (screen == TITLE)
        text("START: quit", 160, 222, 10, H(0xffffff), 320);
}

/* ---------------------------------------------------------------- menus --- */

static void go(int where) { screen = where; cur = 0; }

static void choose(int i) {
    if (screen == TITLE) { go(i == 1 ? HELP : FIGHTER); return; }
    if (screen == HELP) { go(TITLE); return; }
    cur = i;
    if (screen == FIGHTER) {
        pick = i;
        chosen = (i + 1 + rand() % 7) % 8;
        screen = STAGE;
    } else {
        stage = i; screen = FIGHT; wins[0] = wins[1] = 0;
        new_round();
    }
}

void game_input(int pressed, int tapped, int tx, int ty) {
    if (tapped) {
        Button b[8];
        int n = buttons(b);
        for (int i = 0; i < n; i++)
            if (tx >= b[i].x && tx < b[i].x + b[i].w && ty >= b[i].y && ty < b[i].y + b[i].h) {
                if (screen == FIGHT) go(i ? FIGHTER : TITLE);
                else choose(i);
                return;
            }
    }
    if (screen == FIGHT) {
        if (pressed & IN_START) go(TITLE);
        else if (pressed & IN_SELECT) go(FIGHTER);
        return;
    }
    if (screen == TITLE) {
        if (pressed & IN_START) quit = 1;
        if (pressed & (IN_UP | IN_DOWN)) cur ^= 1;
        if (pressed & IN_OK) choose(cur);
        return;
    }
    if (screen == HELP) {
        if (pressed & (IN_OK | IN_BACK | IN_START)) go(TITLE);
        return;
    }
    if (pressed & IN_LEFT)  cur = (cur + 7) % 8;
    if (pressed & IN_RIGHT) cur = (cur + 1) % 8;
    if (pressed & (IN_UP | IN_DOWN)) cur = (cur + 4) % 8;   /* two rows of four on top */
    if (pressed & IN_OK) choose(cur);
    else if (pressed & IN_BACK) go(screen == STAGE ? FIGHTER : TITLE);
    else if (pressed & IN_START) go(TITLE);
}

int game_wants_quit(void) { return quit; }

void game_init(unsigned seed) {
    srand(seed);
    screen = TITLE; cur = 0; quit = 0;
    new_round();
}
