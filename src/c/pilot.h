#pragma once
#include "world.h"

// A pilot with human limits: sees everything a quarter of a second late, thinks
// six times per second, cannot tap the engine faster than that, and has a slightly
// unsteady hand. Flies the ship behind the title, plays the test builds, and proves
// in tools/sim.c that every mission can be done.
#define PILOT_LATE (RATE / 4)
#define PILOT_THINK 10
void pilot_reset(uint32_t seed, int unsteady);  // unsteady in degrees
void pilot_step(void);                          // before each world_step
extern bool pilot_buttons;                      // turns with UP and DOWN instead of tilting
extern int pilot_pad;                           // >= 0: land here (endless game)
