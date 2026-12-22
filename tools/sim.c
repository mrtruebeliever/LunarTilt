// Proves on a computer that the game can be won, with a pilot that has human limits
// (src/c/pilot.c: 250 ms late, taps at most 6 times a second, unsteady hand).
//   gcc -O2 -fsanitize=address,undefined -Isrc/c tools/sim.c src/c/world.c src/c/pilot.c -lm -o /tmp/sim
//   /tmp/sim missions | buttons | classic | fuzz | trace <mission> [easy] [seed]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pilot.h"

static int ev[16];
void world_event(Event e, int32_t x, int32_t y, int n) { (void)x; (void)y; (void)n; ev[e]++; }

// steps used, or -1
static int play(const Mission *m, bool easy, int seed, int unsteady, int pad, int trace) {
  world_start(m, easy, seed + 1);
  S.t = 0;
  pilot_reset(seed * 77 + 5, unsteady);
  pilot_pad = pad;
  int t = 0, limit = RATE * 240;
  for (; t < limit && S.state != ST_WON && S.state != ST_LOST; t++) {
    pilot_step();
    world_step();
    if (trace && t % trace == 0) printf("%5.1f x %4d y %4d v %4d %4d ang %4d fuel %4d hull %d st %d %s wind %d\n", t / 60., S.x >> 16, S.y >> 16, S.vx * 60 / 65536, S.vy * 60 / 65536, S.ang * 360 / 65536, S.fuel, S.hull, S.state, S.burning ? "*" : "", S.wind * 225 / 4096);
    if (trace && S.cargo && t % trace == 0) printf("      crate %d %d hooked %d delivered %d\n", S.cx >> 16, S.cy >> 16, S.hooked, S.delivered);
  }
  return S.state == ST_WON ? t : -1;
}

static int missions(int runs) {
  int bad = 0;
  printf("pad widths and limits: normal v 28 h 16 angle 15, easy v 46 h 28 angle 24\n");
  printf("%-18s      %-34s | %s\n", "", "normal: won  3 stars  fuel left  s", "easy: won  3 stars  fuel left");
  for (int i = 0; i < N_MISSIONS; i++) {
    const Mission *m = &MISSION[i];
    printf("%2d %-18s", i + 1, m->name);
    for (int easy = 0; easy < 2; easy++) {
      int won = 0, three = 0, fuel = 0, low = 100, secs = 0, bumps = 0, n[3] = {0};
      for (int s = 0; s < runs; s++) {
        ev[EV_BUMP] = 0;
        int t = play(m, easy, s, 3, -1, 0);
        if (t < 0) continue;
        bool a, b, c;
        won++; secs += t / 60; bumps += ev[EV_BUMP];
        three += stars(&a, &b, &c) == 3; n[0] += a; n[1] += b; n[2] += c;
        int f = (long)S.fuel * 100 / S.fuel_max; fuel += f; if (f < low) low = f;
      }
      int w = won ? won : 1;
      printf("  %3d%% %3d%% (%3d %3d %3d) %3d%% min %3d%% %3ds %.1f |", won * 100 / runs, three * 100 / runs, n[0] * 100 / runs, n[1] * 100 / runs, n[2] * 100 / runs, fuel / w, low, secs / w, (double)bumps / w);
      if (won * 100 < runs * 90 || !three || low < 10) { bad++; printf(" <--"); }
    }
    printf("\n");
  }
  printf(bad ? "%d PROBLEMS\n" : "all missions proven\n", bad);
  return bad;
}

// every pad of many random landscapes, one by one
static int classic(int seeds) {
  int bad = 0;
  for (int easy = 0; easy < 2; easy++) for (int r = 0; r < 20; r++) {
    int tries = 0, won = 0, none = 0, narrow = 999, use = 0, worst = 0;
    for (int s = 0; s < seeds; s++) {
      int any = 0, n = 1;
      for (int k = 0; k < n; k++) {
        const Mission *m = world_classic(r, s * 31 + 7);
        Mission c = *m; c.fuel = 2400; c.fuel_star = 0;
        for (n = 0; n < MAX_PADS && c.pad[n].kind; n++) if (c.pad[n].w < narrow) narrow = c.pad[n].w;
        tries++;
        if (play(&c, easy, s, 3, k, 0) >= 0) { won++; any = 1; int u = S.fuel_max - S.fuel; use += u; if (u > worst) worst = u; }
      }
      none += !any;
    }
    printf("%s round %2d: pads landed on %4d of %4d (%d%%), landscapes without a pad %d, narrowest %d, fuel %d (most %d)\n", easy ? "easy  " : "normal", r + 1, won, tries, won * 100 / tries, none, narrow, use / (won ? won : 1), worst);
    bad += none;
  }
  printf(bad ? "%d LANDSCAPES IMPOSSIBLE\n" : "every landscape has a pad within reach\n", bad);
  return bad;
}

// random hands on the controls: the ship may never end up inside something
static int fuzz(int runs) {
  long steps = 0; int inside = 0, through = 0, ends[4] = {0}, stuck = 0;
  for (int s = 0; s < runs; s++) {
    srand(s);
    const Mission *m = s % 3 ? &MISSION[s % N_MISSIONS] : world_classic(rand() % 20, s);
    world_start(m, s & 1, s + 1);
    if (rand() & 1) S.fuel = S.fuel_max = 60 * 60 * 5;
    int t = 0, style = rand() % 4;
    In.tilt = rand() & 1;
    for (; t < RATE * 120 && S.state != ST_WON && S.state != ST_LOST; t++) {
      if (rand() % 20 == 0) { In.target = DEG(rand() % 200 - 100); In.rot = rand() % 3 - 1; }
      if (style == 0) In.target /= 4;
      if (rand() % 12 == 0) In.thrust = rand() % 100 < (style == 1 ? 80 : 35 + style * 5);
      if (rand() % 300 == 0) In.brake = true;
      int32_t ox = S.x;
      world_step(); steps++;
      int32_t d = (S.y >> 8) - floor_q8(S.x >> 8);
      if (d > 0 && S.state != ST_LOST) { inside++; printf("INSIDE %s t %d depth %d state %d\n", m->name, t, d / 256, S.state); break; }
      if (has_ceil() && ceil_q8(S.x >> 8) - (S.y >> 8) > 0 && S.state != ST_LOST) { inside++; printf("IN THE ROOF %s t %d\n", m->name, t); break; }
      if (labs((long)(S.x - ox)) > 24 * ONE) through++;
      if (S.x < 0 || S.x > m->w * ONE || S.y < -10 * ONE) through++;
    }
    ends[S.state]++;
    if (S.state == ST_FLY && !S.fuel) { stuck++; printf("ADRIFT %s\n", m->name); }
  }
  printf("fuzz: %d flights, %ld steps, still flying %d, standing %d, won %d, lost %d; inside a wall %d, jumped %d, adrift without fuel %d\n", runs, steps, ends[0], ends[1], ends[2], ends[3], inside, through, stuck);
  return inside + through;
}

int main(int argc, char **argv) {
  const char *w = argc > 1 ? argv[1] : "all";
  if (!strcmp(w, "trace")) { int r = play(&MISSION[atoi(argv[2]) - 1], argc > 3 && atoi(argv[3]), argc > 4 ? atoi(argv[4]) : 0, 2, -1, 15); printf("result %d why %d v %d h %d a %d\n", r, S.why, S.vy * 60 / 65536, S.vx * 60 / 65536, S.ang * 360 / 65536); return 0; }
  if (!strcmp(w, "map")) {
    const Mission *m = &MISSION[atoi(argv[2]) - 1]; world_start(m, false, 1);
    for (int i = 0; i < S.nodes; i++) printf("%d:%d/%d ", i * STEP, S.ceil[i], S.floor[i]);
    printf("\n"); return 0;
  }
  int bad = 0;
  if (!strcmp(w, "buttons") || !strcmp(w, "all")) { printf("turning with the buttons:\n"); pilot_buttons = true; bad += missions(argc > 2 ? atoi(argv[2]) : 60); pilot_buttons = false; }
  if (!strcmp(w, "missions") || !strcmp(w, "all")) bad += missions(argc > 2 ? atoi(argv[2]) : 60);
  if (!strcmp(w, "classic") || !strcmp(w, "all")) bad += classic(argc > 2 ? atoi(argv[2]) : 40);
  if (!strcmp(w, "fuzz") || !strcmp(w, "all")) bad += fuzz(argc > 2 ? atoi(argv[2]) : 2000);
  return bad != 0;
}
