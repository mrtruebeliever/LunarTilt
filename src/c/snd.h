#pragma once
#include <pebble.h>

typedef enum { S_ENGINE, S_MENU, S_OK, S_BACK, S_FAST, S_FUEL, S_BUMP, S_BRAKE, S_CRASH, S_LAND, S_WIN, S_STAR, S_BOARD, S_HOME, S_HOOK, S_DROP,
               S_FULL, S_METEOR, S_GEYSER, S_RADIO_ON, S_RADIO_OFF, S_OVER, S_HIGH, S_TITLE, S_LOCKED, S_COUNT } Sfx;

extern uint8_t g_volume;   // 0 off .. 3 loud
extern bool g_vibes;

void sfx(Sfx s);           // a small sound never cuts off a big one
void snd_stop(void);
void buzz(int ms);
void buzz_crash(void);
