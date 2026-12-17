/* Platform-independent game. The 3DS file only feeds it input and shows its pixels. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>

#define TOP_W 400
#define TOP_H 240
#define BOT_W 320
#define BOT_H 240

enum { IN_LEFT = 1, IN_RIGHT = 2, IN_UP = 4, IN_DOWN = 8, IN_PUNCH = 16, IN_KICK = 32,
       IN_SPECIAL = 64, IN_BLOCK = 128, IN_OK = 256, IN_BACK = 512, IN_SELECT = 1024,
       IN_START = 2048, IN_JUMP = 4096 };

void game_init(unsigned seed);
void game_input(int pressed, int tapped, int tx, int ty); /* once per displayed frame */
void game_step(int held);                                 /* 60 times a second */
int  game_wants_quit(void);
void game_render_top(uint16_t *fb);
void game_render_bottom(uint16_t *fb);
#endif
