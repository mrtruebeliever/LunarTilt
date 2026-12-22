#pragma once
#include <stdbool.h>
#include <stdint.h>

// The flight model. No Pebble calls: tools/sim.c runs the same file on a computer.
// One world unit is a pixel at zoom 1, y points down. Positions and speeds are Q16
// (units, units per step), angles are 0x10000 to the turn, 0 = straight up, + = right.

#define ONE 65536
#define RATE 60                          // steps per second
#define STEP 12                          // distance between two corners of the terrain
#define NODES 100
#define ACC(a) ((int32_t)(a) * 1024 / 225 * 4)  // units/s2 -> Q16 per step per step
#define VEL(v) ((int32_t)(v) * ONE / RATE)      // units/s -> Q16 per step
#define DEG(d) ((int32_t)(d) * 65536 / 360)
#define FEET 14                          // from the middle of the ship down to the feet
#define FOOT_X 11
#define CABLE 38
#define MAX_PADS 5
#define MAX_METEORS 5
#define BRAKE_T 24                       // length of the brake burn, steps
#define BRAKE_REST 48                    // before it can be used again
#define N_MISSIONS 20

typedef enum { PL_MOON, PL_MARS, PL_ICE, PL_ROCK, PL_CAVE, N_PLACES } Place;
typedef enum { PK_NONE, PK_GOAL, PK_FUEL, PK_RESCUE, PK_SCORE } PadKind;
typedef enum { MV_FIX, MV_SHIP, MV_WHEEL, MV_ROCK } PadMove;

typedef struct { uint8_t kind, move; int16_t x, w, y, amp; uint8_t period; uint8_t n; } PadDef;
// x = middle, w = width, y = height of the middle of the movement (movers only), amp = how
// far (or degrees), period in s, n = astronauts waiting or the multiplier

typedef struct {
  const char *name, *hint;
  uint8_t place;
  uint16_t seed;
  int16_t w, h, x0, y0, vx0;             // size of the world, start
  int16_t base, amp, gap;                // height of the ground, of the hills, of the cave
  uint16_t fuel;                         // steps of full thrust
  uint8_t fuel_star;                     // % left for the fuel star
  int8_t wind, gust;                     // units/s2
  uint8_t meteor;                        // steps between two meteors / 10, 0 = none
  int16_t geyser[3];
  int16_t crate, depot;
  struct { int16_t x, r, dh; } hill[3];  // + = up, - = crater
  PadDef pad[MAX_PADS];
} Mission;

typedef enum { ST_FLY, ST_LANDED, ST_WON, ST_LOST } State;
typedef enum { WHY_CRASH, WHY_FUEL, WHY_METEOR } Why;
typedef enum { EV_BUMP, EV_CRASH, EV_LAND, EV_WIN, EV_OFF, EV_BOARD, EV_HOME, EV_HOOK, EV_DROP, EV_FUEL_FULL,
               EV_METEOR, EV_GEYSER, EV_NO_FUEL, EV_BRAKE, EV_HIT } Event;

typedef struct { int32_t x, y, vx, vy; int32_t ang; int16_t waiting; } Pad;  // y = the surface
typedef struct { int32_t x, y, vx, vy; bool on; } Meteor;

typedef struct {                         // what the player does
  bool tilt;                             // true: the ship follows target, false: rot turns it
  int32_t target;
  int8_t rot;
  bool thrust, brake;
} Input;

typedef struct {
  const Mission *m;
  bool easy;
  int32_t t;
  State state;
  Why why;
  int32_t x, y, vx, vy, ang, spin;
  int32_t gravity, power;
  int32_t fuel, fuel_max;
  int hull, inv_t, brake_t;              // brake_t > BRAKE_REST: burning
  bool burning, armed;                   // armed: the button was up since the landing
  int on_pad;                            // -1 = none
  int land_t, aboard, saved, people;
  int32_t limit_v, limit_h, limit_a;
  int32_t hit_v, hit_h, hit_a;           // how the last landing went
  int32_t hit_dx;                        // Q8 distance to the middle of the pad
  int32_t wind;                          // Q16 per step per step, now
  Pad pad[MAX_PADS];
  int n_pads;
  bool cargo, hooked, delivered;
  int32_t cx, cy, cvx, cvy;
  Meteor met[MAX_METEORS];
  int16_t floor[NODES], ceil[NODES];
  int nodes;
  uint32_t rng;
} World;

extern World S;
extern Input In;
extern const Mission MISSION[N_MISSIONS];

void world_start(const Mission *m, bool easy, uint32_t rng);
const Mission *world_classic(int round, uint32_t seed);  // the endless game makes its own
void world_step(void);
void world_event(Event e, int32_t x, int32_t y, int n);  // written by the game (or the simulation)

int32_t floor_q8(int32_t x);             // x in Q8, height in Q8
int32_t ceil_q8(int32_t x);
bool has_ceil(void);
int32_t sin_q12(int32_t a);
int32_t cos_q12(int32_t a);
int32_t world_root(int32_t v);
int geyser_power(int i);                 // -1..-100 = about to blow, 0 = quiet, 1..100 = blows
#define GEYSER_H 120
bool tasks_done(void);                   // only the landing on the base is left
int goal_pad(void);                      // where to go now, -1 = the crate or the depot
bool goal_pos(int32_t *x, int32_t *y);   // Q16
bool speed_ok(int pad);                  // slow and straight enough to land now
int stars(bool *soft, bool *exact, bool *thrifty);  // after ST_WON
