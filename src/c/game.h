#pragma once
#include "gfx.h"
#include "pilot.h"
#include "snd.h"
#include "world.h"

#define TICK_MS 33
#define SEC(s) ((int)((s) * 1000 / TICK_MS))

typedef enum { MO_TITLE, MO_OPTIONS, MO_MAP, MO_INTRO, MO_PLAY, MO_WIN, MO_LOST, MO_OVER } Mode;

typedef struct {
  Mode mode;
  int t;                     // ticks in this mode
  bool paused, classic;
  int row;                   // cursor on the title and in the options
  int mission;               // 0..19
  int round;                 // endless game
  int32_t score, gain, tank; // tank = fuel that goes along to the next landscape
  bool soft, exact, thrifty, new_high, unlocked;
  int stars, before;         // of this landing, and the best until now
  int hint_t;                // ticks without a touch of the engine, for the help on screen
  int home_t, home_n;        // astronauts walking to the dome
} Game;

typedef struct {
  uint8_t ver, volume, vibes, easy, buttons, tilt, mission, seen;
  uint8_t star[2][N_MISSIONS];           // best stars, normal and easy
  int32_t high[2];
} Save;

extern Game G;
extern Save g_save;
extern int g_t;

// game.c
void game_title(void);
void game_map(void);
void game_mission(int i, bool again);
void game_classic(void);
void game_next(void);                    // after a landing or a crash
void game_tick(void);
bool mission_open(int i);
int star_sum(void);
int lost_fuel(void);

// view.c: the world
void view_place(int place, bool logo);   // loads the pictures
void view_deinit(void);
void view_reset(void);                   // new flight: camera, particles
void view_tick(void);
void view_world(void);
void view_event(Event e, int32_t x, int32_t y, int n);
void draw_sky(int shift);
void draw_lander(int cx, int cy, int zoom, int32_t ang, int legs, int squash);  // zoom Q8, legs 0..16
void draw_man(int cx, int foot_y, int zoom, int pose, bool orange, bool flip);
void draw_man_shape(int cx, int by, col c);   // somebody who is not here yet
void draw_goal_arrow(void);
extern Bmp g_logo;
#define GREEN RGB(0, 3, 1)
#define RED RGB(3, 0, 0)
#define YELLOW RGB(3, 3, 0)
#define AMBER RGB(3, 2, 0)
#define CYAN RGB(0, 3, 3)
#define SILVER RGB(2, 2, 3)
#define GREY RGB(1, 1, 2)

// ui.c: everything on top of it
void ui_draw(void);
#define N_OPTIONS 5
#define N_TITLE 3
int ui_row_at(int y);                    // touch: which line, -1 = none
int ui_node_x(int i);                    // place of a mission on the map

// main.c
void save_store(void);
