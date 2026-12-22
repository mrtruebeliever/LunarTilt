#include "game.h"

// Rules around a flight: missions, stars, the endless game, sounds and buzzes.
Game G;

static void enter(Mode m) { G.mode = m; G.t = 0; }

int star_sum(void) {
  int n = 0;
  for (int i = 0; i < N_MISSIONS; i++) n += g_save.star[g_save.easy][i];
  return n;
}

// One or two missions may be left for later, so nobody gets stuck.
bool mission_open(int i) {
  int done = 0;
  for (int k = 0; k < N_MISSIONS; k++) done += g_save.star[g_save.easy][k] > 0;
#ifdef GAME_TEST
  return true;
#endif
  return i <= done + 1;
}

void game_title(void) {
  static const uint8_t SHOW[] = {1, 8, 4, 12, 2, 9};   // the missions that fly by behind the title
  static uint8_t n;
  int i = SHOW[n++ % sizeof(SHOW)];
  enter(MO_TITLE);
  G.classic = false;
  world_start(&MISSION[i], true, rand());
  pilot_reset(rand(), 2);
  pilot_pad = -1;
  view_place(MISSION[i].place, true);
  view_reset();
}

void game_map(void) {
  while (g_save.mission && !mission_open(g_save.mission)) g_save.mission--;  // easy and normal have their own stars
  G.mission = g_save.mission;
  G.classic = false;
  view_place(G.mission / 4, false);
  enter(MO_MAP);
}

void game_mission(int i, bool again) {
  G.mission = g_save.mission = i;
  G.classic = false;
  G.home_t = 0;
  world_start(&MISSION[i], g_save.easy, rand());
  view_place(MISSION[i].place, false);
  view_reset();
  enter(MO_INTRO);
  G.hint_t = 0;
  if (again) G.t = SEC(1.3);
  else sfx(S_RADIO_ON);
  pilot_reset(rand(), 3);
}

static void next_landscape(void) {
  const Mission *m = world_classic(G.round, rand());
  world_start(m, g_save.easy, rand());
  S.fuel_max = g_save.easy ? 2000 : 1400;
  S.fuel = G.tank;
  G.home_t = 0;
  view_place(m->place, false);
  view_reset();
  enter(MO_INTRO);
  sfx(S_RADIO_ON);
  pilot_pad = goal_pad();
  pilot_reset(rand(), 3);
}

void game_classic(void) {
  G.classic = true;
  G.round = 0;
  G.score = G.gain = 0;
  G.new_high = false;
  G.tank = g_save.easy ? 2000 : 1400;
  next_landscape();
}

int lost_fuel(void) { return g_save.easy ? 200 : 300; }

void game_next(void) {
  if (G.classic) {
    if (G.mode == MO_WIN) { G.round++; next_landscape(); }
    else if (G.mode == MO_LOST) {
      G.tank = S.fuel - lost_fuel();
      if (G.tank > 0) { next_landscape(); return; }
      if (G.score > g_save.high[g_save.easy]) { g_save.high[g_save.easy] = G.score; G.new_high = true; }
      save_store();
      enter(MO_OVER);
      sfx(G.new_high ? S_HIGH : S_OVER);
    } else game_title();
    return;
  }
  if (G.mode == MO_LOST) { game_mission(G.mission, true); return; }
  if (G.mission + 1 < N_MISSIONS) g_save.mission = G.mission + 1;
  save_store();
  game_map();
}

static void won(void) {
  G.stars = stars(&G.soft, &G.exact, &G.thrifty);
  if (G.classic) {
    int mul = S.m->pad[S.on_pad].n;
    G.gain = (50 + G.soft * 25 + G.exact * 25) * mul * (G.round < 9 ? G.round + 1 : 10) / 2;
    G.score += G.gain;
    G.tank = S.fuel + 60 + 60 * mul;     // a hard pad pays in fuel too
    if (G.tank > S.fuel_max) G.tank = S.fuel_max;
  } else {
    uint8_t *best = &g_save.star[g_save.easy][G.mission];
    bool next = G.mission + 1 < N_MISSIONS && mission_open(G.mission + 1);
    if (g_save.seen < 250) g_save.seen++;
    G.before = *best;
    if (G.stars > *best) *best = G.stars;
    G.unlocked = G.mission + 1 < N_MISSIONS && !next;
    save_store();
  }
  enter(MO_WIN);
}

void world_event(Event e, int32_t x, int32_t y, int n) {
  view_event(e, x, y, n);
  if (G.mode == MO_TITLE) return;        // the demo is silent
  switch (e) {
    case EV_LAND: sfx(S_LAND); buzz(S.hit_v > S.limit_v * 6 / 10 ? 60 : 25); break;
    case EV_WIN: won(); break;
    case EV_CRASH: sfx(S_CRASH); buzz_crash(); enter(MO_LOST); break;
    case EV_NO_FUEL: if (!n) { sfx(S_LOCKED); enter(MO_LOST); } else sfx(S_FUEL); break;
    case EV_BUMP: sfx(S_BUMP); buzz(40); break;
    case EV_BOARD: sfx(S_BOARD); break;
    case EV_HOME: sfx(S_HOME); G.home_t = 1; G.home_n = n; break;
    case EV_HOOK: sfx(S_HOOK); break;
    case EV_DROP: sfx(S_DROP); break;
    case EV_FUEL_FULL: sfx(S_FULL); break;
    case EV_METEOR: if (labs((long)(x - S.x)) < 120 * ONE) sfx(S_METEOR); break;
    case EV_GEYSER: if (labs((long)(x - S.x)) < 130 * ONE) sfx(S_GEYSER); break;
    case EV_BRAKE: sfx(S_BRAKE); break;
    default: break;
  }
}

static void warnings(void) {
  if (S.state != ST_FLY) return;
  int high = (floor_q8(S.x >> 8) - (S.y >> 8)) / 256 - FEET;
  if (S.burning) sfx(S_ENGINE);
  if (high < 90 && S.vy > S.limit_v && G.t % (high < 45 ? 5 : 9) == 0) sfx(S_FAST);
  if (S.fuel && S.fuel < S.fuel_max / 6 && G.t % SEC(2) == 0) sfx(S_FUEL);
}

void game_tick(void) {
  G.t++;
  if (G.home_t && ++G.home_t > SEC(3)) G.home_t = 0;
  switch (G.mode) {
    case MO_TITLE: if ((S.state == ST_WON && S.land_t > RATE * 4) || S.state == ST_LOST || S.t > RATE * 70) { if (S.t > RATE * 3) game_title(); } break;
    case MO_INTRO:
      if (G.t > SEC(2)) { enter(MO_PLAY); if (!G.classic) sfx(S_RADIO_OFF); }
      break;
    case MO_PLAY: G.hint_t++; warnings(); break;
    case MO_WIN: {
      if (G.t == SEC(1)) sfx(S_WIN);
      break;
    }
    default: break;
  }
}
