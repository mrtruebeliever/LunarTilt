#include "world.h"
#include <stdlib.h>
#include <string.h>

World S;
Input In;

// ---- places ---------------------------------------------------------------
static const struct { uint8_t gravity, power; } PLACE[N_PLACES] = {
  [PL_MOON] = {26, 78}, [PL_MARS] = {33, 92}, [PL_ICE] = {24, 78}, [PL_ROCK] = {9, 44}, [PL_CAVE] = {24, 76},
};

// ---- missions -------------------------------------------------------------
#define GOAL(x, w) {PK_GOAL, MV_FIX, x, w, 0, 0, 0, 0}
#define FUELPAD(x, w) {PK_FUEL, MV_FIX, x, w, 0, 0, 0, 0}
#define RESCUE(x, w, n) {PK_RESCUE, MV_FIX, x, w, 0, 0, 0, n}

const Mission MISSION[N_MISSIONS] = {
  // Moon
  {.name = "FIRST STEP", .hint = "LAND SOFTLY", .place = PL_MOON, .seed = 11, .w = 420, .h = 320, .x0 = 170, .y0 = 60, .base = 60, .amp = 30,
   .fuel = 700, .fuel_star = 50, .pad = {GOAL(215, 64)}},
  {.name = "OVER THE HILL", .hint = "LAND AT THE BASE", .place = PL_MOON, .seed = 23, .w = 640, .h = 360, .x0 = 90, .y0 = 130, .base = 60, .amp = 40,
   .fuel = 750, .fuel_star = 50, .hill = {{310, 90, 90}}, .pad = {GOAL(520, 52)}},
  {.name = "LOST AND FOUND", .hint = "PICK UP 1,/FLY HOME", .place = PL_MOON, .seed = 37, .w = 700, .h = 360, .x0 = 200, .y0 = 70, .base = 60, .amp = 50,
   .fuel = 1400, .fuel_star = 48, .pad = {GOAL(130, 52), RESCUE(540, 48, 1)}},
  {.name = "DEEP CRATER", .hint = "DOWN IN/THE HOLE", .place = PL_MOON, .seed = 41, .w = 620, .h = 420, .x0 = 100, .y0 = 80, .base = 130, .amp = 30,
   .fuel = 840, .fuel_star = 48, .hill = {{430, 100, -110}, {320, 60, 40}}, .pad = {GOAL(430, 42)}},
  // Mars
  {.name = "RED WIND", .hint = "LEAN INTO/THE WIND", .place = PL_MARS, .seed = 52, .w = 600, .h = 360, .x0 = 90, .y0 = 80, .base = 60, .amp = 45,
   .fuel = 750, .fuel_star = 45, .wind = 6, .gust = 4, .pad = {GOAL(480, 50)}},
  {.name = "SPECIAL DELIVERY", .hint = "HOOK IT,/BRING IT", .place = PL_MARS, .seed = 63, .w = 700, .h = 360, .x0 = 110, .y0 = 120, .base = 60, .amp = 35,
   .fuel = 1700, .fuel_star = 45, .crate = 200, .depot = 500, .hill = {{350, 60, 45}}, .pad = {GOAL(600, 50)}},
  {.name = "LAST DROPS", .hint = "REFUEL/ON THE WAY", .place = PL_MARS, .seed = 74, .w = 1000, .h = 380, .x0 = 80, .y0 = 100, .base = 60, .amp = 50,
   .fuel = 760, .fuel_star = 28, .hill = {{250, 80, 60}, {760, 90, 90}}, .pad = {GOAL(900, 48), FUELPAD(470, 50)}},
  {.name = "DUST STORM", .hint = "SAVE 2 PEOPLE", .place = PL_MARS, .seed = 85, .w = 820, .h = 380, .x0 = 330, .y0 = 80, .base = 60, .amp = 50,
   .fuel = 2050, .fuel_star = 45, .wind = -4, .gust = 11, .pad = {GOAL(400, 52), RESCUE(150, 46, 1), RESCUE(680, 46, 1)}},
  // Ice moon
  {.name = "THIN ICE", .hint = "MIND/THE GEYSERS", .place = PL_ICE, .seed = 91, .w = 620, .h = 380, .x0 = 90, .y0 = 90, .base = 60, .amp = 40,
   .fuel = 640, .fuel_star = 45, .geyser = {280, 400}, .pad = {GOAL(510, 44)}},
  {.name = "HOT SPRINGS", .hint = "SAVE 2 PEOPLE", .place = PL_ICE, .seed = 102, .w = 760, .h = 380, .x0 = 110, .y0 = 90, .base = 60, .amp = 40,
   .fuel = 1450, .fuel_star = 45, .geyser = {250, 420, 560}, .pad = {GOAL(130, 50), RESCUE(640, 44, 2)}},
  {.name = "THE CANYON", .hint = "DOWN BETWEEN/THE ICE", .place = PL_ICE, .seed = 113, .w = 640, .h = 500, .x0 = 100, .y0 = 80, .base = 210, .amp = 30,
   .fuel = 700, .fuel_star = 45, .geyser = {215}, .hill = {{420, 80, -170}, {320, 50, 30}, {520, 50, 30}}, .pad = {GOAL(420, 40)}},
  {.name = "SKY SHIP", .hint = "LAND/ON THE SHIP", .place = PL_ICE, .seed = 124, .w = 720, .h = 420, .x0 = 90, .y0 = 190, .base = 60, .amp = 40,
   .fuel = 1000, .fuel_star = 40, .geyser = {200, 330, 560}, .pad = {{PK_GOAL, MV_SHIP, 440, 64, 205, 110, 20, 0}}},
  // Asteroid
  {.name = "FEATHER", .hint = "ALMOST/NO GRAVITY", .place = PL_ROCK, .seed = 131, .w = 560, .h = 380, .x0 = 100, .y0 = 90, .base = 70, .amp = 60,
   .fuel = 750, .fuel_star = 40, .pad = {GOAL(430, 46)}},
  {.name = "SEESAW", .hint = "WAIT UNTIL/IT IS LEVEL", .place = PL_ROCK, .seed = 142, .w = 600, .h = 380, .x0 = 100, .y0 = 90, .base = 70, .amp = 60,
   .fuel = 1050, .fuel_star = 40, .pad = {{PK_GOAL, MV_ROCK, 460, 52, 0, 26, 9, 0}}},
  {.name = "BIG WHEEL", .hint = "FOLLOW THE PAD", .place = PL_ROCK, .seed = 153, .w = 640, .h = 440, .x0 = 90, .y0 = 80, .base = 60, .amp = 50,
   .fuel = 900, .fuel_star = 40, .pad = {{PK_GOAL, MV_WHEEL, 440, 52, 190, 62, 24, 0}}},
  {.name = "METEORS", .hint = "SAVE 2, DODGE", .place = PL_ROCK, .seed = 164, .w = 720, .h = 400, .x0 = 140, .y0 = 90, .base = 70, .amp = 60,
   .fuel = 1900, .fuel_star = 35, .meteor = 23, .pad = {GOAL(150, 50), RESCUE(560, 46, 2)}},
  // Cave
  {.name = "INTO THE DARK", .hint = "DO NOT TOUCH", .place = PL_CAVE, .seed = 171, .w = 760, .h = 420, .x0 = 70, .y0 = 0, .base = 200, .amp = 60, .gap = 170,
   .fuel = 1200, .fuel_star = 42, .pad = {GOAL(680, 48)}},
  {.name = "CRYSTAL HALL", .hint = "IN, SAVE 1, OUT", .place = PL_CAVE, .seed = 182, .w = 760, .h = 460, .x0 = 90, .y0 = 0, .base = 210, .amp = 74, .gap = 176,
   .fuel = 2400, .fuel_star = 40, .pad = {GOAL(100, 48), RESCUE(660, 44, 1)}},
  {.name = "HEAVY LOAD", .hint = "CARGO/IN THE CAVE", .place = PL_CAVE, .seed = 193, .w = 820, .h = 460, .x0 = 80, .y0 = 0, .base = 210, .amp = 60, .gap = 190,
   .fuel = 2200, .fuel_star = 42, .crate = 170, .depot = 610, .pad = {GOAL(730, 48)}},
  {.name = "THE WAY HOME", .hint = "EVERYBODY OUT", .place = PL_CAVE, .seed = 204, .w = 1140, .h = 520, .x0 = 70, .y0 = 0, .base = 240, .amp = 90, .gap = 170,
   .fuel = 1600, .fuel_star = 25, .pad = {{PK_GOAL, MV_ROCK, 1060, 54, 0, 18, 8, 0}, RESCUE(300, 46, 1), FUELPAD(560, 48), RESCUE(800, 44, 1)}},
};

// ---- whole numbers --------------------------------------------------------
int32_t world_root(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 30;
  while (bit > v) bit >>= 2;
  for (; bit; bit >>= 2) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
  }
  return r;
}

int32_t sin_q12(int32_t a) {
  static const int16_t Q[33] = {0, 201, 401, 601, 799, 995, 1189, 1380, 1567, 1751, 1931, 2106, 2276, 2440, 2598, 2751, 2896,
                                3035, 3166, 3290, 3406, 3513, 3612, 3703, 3784, 3857, 3920, 3973, 4017, 4052, 4076, 4091, 4096};
  a &= 0xFFFF;
  bool neg = a & 0x8000;
  a &= 0x7FFF;
  if (a > 0x4000) a = 0x8000 - a;
  int i = a >> 9, f = a & 511;
  int32_t v = i >= 32 ? 4096 : Q[i] + ((Q[i + 1] - Q[i]) * f >> 9);
  return neg ? -v : v;
}
int32_t cos_q12(int32_t a) { return sin_q12(a + 0x4000); }

static int32_t clampl(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint32_t rng(void) {
  S.rng ^= S.rng << 13; S.rng ^= S.rng >> 17; S.rng ^= S.rng << 5;
  return S.rng;
}

// ---- terrain --------------------------------------------------------------
static int hash(uint32_t s, int i) {     // 0..255
  uint32_t h = s * 2654435761u ^ (uint32_t)(i + 77) * 2246822519u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
  return h & 255;
}
static int noise(uint32_t seed, int x, int wave) {  // -128..127, straight lines between random heights
  int i = x / wave, f = x % wave;
  return (hash(seed, i) * (wave - f) + hash(seed, i + 1) * f) / wave - 128;
}

int32_t floor_q8(int32_t x) {
  int32_t p = clampl(x, 0, (S.nodes - 1) * STEP * 256 - 1);
  int i = p / (STEP * 256), f = p % (STEP * 256);
  return S.floor[i] * 256 + (S.floor[i + 1] - S.floor[i]) * f / STEP;
}
int32_t ceil_q8(int32_t x) {
  int32_t p = clampl(x, 0, (S.nodes - 1) * STEP * 256 - 1);
  int i = p / (STEP * 256), f = p % (STEP * 256);
  return S.ceil[i] * 256 + (S.ceil[i + 1] - S.ceil[i]) * f / STEP;
}
bool has_ceil(void) { return S.m && S.m->gap; }

static void flatten(int x0, int x1) {    // to the lowest point, so a cave never gets narrower
  int a = clampl(x0 / STEP, 0, S.nodes - 1), b = clampl((x1 + STEP - 1) / STEP, 0, S.nodes - 1), sum = 0, low = 0;
  for (int i = a; i <= b; i++) { sum += S.floor[i]; if (S.floor[i] > low) low = S.floor[i]; }
  int y = has_ceil() ? low : sum / (b - a + 1);
  for (int i = a; i <= b; i++) S.floor[i] = y;
}

static void make_terrain(const Mission *m) {
  S.nodes = m->w / STEP + 1;
  if (S.nodes > NODES) S.nodes = NODES;
  for (int i = 0; i < S.nodes; i++) {
    int x = i * STEP, y;
    int big = noise(m->seed, x, 132), mid = noise(m->seed + 1, x, 48), fine = noise(m->seed + 2, x, STEP);
    if (m->gap) {
      y = m->h - m->base + big * m->amp / 100;
      int gap = m->gap + mid * 14 / 128;
      S.floor[i] = y + gap / 2 + fine * 5 / 128;
      S.ceil[i] = y - gap / 2 + noise(m->seed + 3, x, 24) * 12 / 128;
      int side = i < 3 ? 3 - i : i > S.nodes - 4 ? i - S.nodes + 4 : 0;
      S.floor[i] -= side * 26; S.ceil[i] += side * 26;
      if (S.ceil[i] > S.floor[i] - 4) S.ceil[i] = S.floor[i] - 4;
    } else {
      y = m->h - m->base - (big * 5 + mid * 2) * m->amp / 640 - fine * m->amp / 900;
      for (int k = 0; k < 3; k++) {
        int r = m->hill[k].r, d = abs(x - m->hill[k].x);
        if (r && d < r) y -= m->hill[k].dh * (4096 + cos_q12(d * 32768 / r)) / 8192;
      }
      int side = i < 5 ? 5 - i : i > S.nodes - 6 ? i - S.nodes + 6 : 0;
      y -= side * side * 6;              // cliffs at both ends
      S.floor[i] = clampl(y, 120, m->h - 14);
      S.ceil[i] = -4000;
    }
  }
  if (m->crate) flatten(m->crate - 18, m->crate + 18);
  if (m->depot) flatten(m->depot - 42, m->depot + 42);
  for (int k = 0; k < MAX_PADS; k++) {
    const PadDef *p = &m->pad[k];
    if (!p->kind || p->move == MV_SHIP) continue;
    if (p->move == MV_WHEEL) flatten(p->x - 14, p->x + 14);
    else flatten(p->x - p->w / 2 - (p->kind == PK_GOAL ? 44 : 14), p->x + p->w / 2 + (p->kind == PK_SCORE ? 10 : 26));
  }
}

static void soften(void) {               // no steps beside the pads in a cave: dig them off
  for (int i = 4; i < S.nodes - 4; i++) if (S.floor[i] < S.floor[i - 1] - 20) S.floor[i] = S.floor[i - 1] - 20;
  for (int i = S.nodes - 5; i > 3; i--) if (S.floor[i] < S.floor[i + 1] - 20) S.floor[i] = S.floor[i + 1] - 20;
}

// ---- pads -----------------------------------------------------------------
static void pad_at(int k, int32_t t, Pad *o) {
  const PadDef *p = &S.m->pad[k];
  int per = p->period * RATE;
  int32_t a = per ? (t % per) * 65536 / per : 0;
  int32_t ground = floor_q8(p->x * 256) * 256;
  o->ang = 0;
  o->x = p->x * ONE;
  o->y = ground - 6 * ONE;
  if (p->move == MV_SHIP) { o->x += p->amp * 16 * sin_q12(a); o->y = (S.m->h - p->y) * ONE; }
  if (p->move == MV_WHEEL) { o->x += p->amp * 16 * sin_q12(a); o->y = (S.m->h - p->y) * ONE - p->amp * 16 * cos_q12(a); }
  if (p->move == MV_ROCK) { o->y = ground - 18 * ONE; o->ang = DEG(p->amp) * sin_q12(a) / 4096; }
}

static void move_pads(void) {
  for (int k = 0; k < S.n_pads; k++) {
    Pad n;
    pad_at(k, S.t, &n);
    S.pad[k].vx = n.x - S.pad[k].x; S.pad[k].vy = n.y - S.pad[k].y;
    S.pad[k].x = n.x; S.pad[k].y = n.y; S.pad[k].ang = n.ang;
  }
}

// ---- start ----------------------------------------------------------------
void world_start(const Mission *m, bool easy, uint32_t seed) {
  memset(&S, 0, sizeof(S));
  memset(&In, 0, sizeof(In));
  S.m = m;
  S.easy = easy;
  S.rng = seed * 2654435761u | 1;
  make_terrain(m);
  if (m->gap) soften();
  S.gravity = ACC(PLACE[m->place].gravity) * (easy ? 3 : 4) / 4;
  S.power = ACC(PLACE[m->place].power);
  S.fuel = S.fuel_max = m->fuel * (easy ? 8 : 5) / 5;
  S.hull = easy ? 5 : 3;
  S.limit_v = VEL(easy ? 46 : 28);
  S.limit_h = VEL(easy ? 28 : 16);
  S.limit_a = DEG(easy ? 24 : 15);
  S.on_pad = -1;
  while (S.n_pads < MAX_PADS && m->pad[S.n_pads].kind) {
    pad_at(S.n_pads, 0, &S.pad[S.n_pads]);
    if (m->pad[S.n_pads].kind == PK_RESCUE) S.people += S.pad[S.n_pads].waiting = m->pad[S.n_pads].n;
    S.n_pads++;
  }
  S.x = m->x0 * ONE;
  S.vx = VEL(m->vx0);
  S.y = m->gap ? (floor_q8(m->x0 * 256) + ceil_q8(m->x0 * 256)) / 2 * 256 : m->y0 * ONE;
  if (m->crate) {
    S.cargo = true;
    S.cx = m->crate * ONE;
    S.cy = floor_q8(m->crate * 256) * 256 - 6 * ONE;
  }
}

const Mission *world_classic(int round, uint32_t seed) {
  static Mission m;
  static const uint8_t W_[4][4] = {{70, 56, 48, 40}, {60, 48, 42, 36}, {54, 44, 38, 34}, {48, 40, 36, 32}}, MUL[4] = {1, 2, 3, 5};
  uint32_t keep = S.rng;
  S.rng = (seed + round * 7919u) * 2654435761u | 1;
  for (int i = 0; i < 4; i++) rng();
  int hard = round > 12 ? 12 : round;    // rounds count from 0
  memset(&m, 0, sizeof(m));
  m.name = "CLASSIC";
  m.hint = "SMALL PAD,/MORE POINTS";
  m.place = round / 2 % 4;
  m.seed = rng();
  m.w = 640;
  m.h = 380;
  m.x0 = 100 + rng() % 440;
  m.y0 = 60;
  m.vx0 = (int)(rng() % 31) - 15;
  m.base = 60;
  m.amp = 40 + hard * 5;
  int place_wind = m.place == PL_MARS ? 5 : 0;
  m.wind = hard > 3 || place_wind ? (int)(rng() % (2 * (place_wind + hard / 2) + 1)) - place_wind - hard / 2 : 0;
  if (m.place == PL_ROCK) m.wind /= 3;
  m.gust = hard / 3;
  m.meteor = hard >= 6 ? 34 - hard : 0;
  int n = round < 2 ? 4 : 3, first = round < 2 ? 0 : rng() % 2;
  int slot = rng() % n;                  // each pad has its own part of the ground
  for (int i = 0; i < n; i++) {
    int k = first + i, x0 = 90 + 460 * slot / n, room = 460 / n - 60;
    m.pad[i] = (PadDef){PK_SCORE, MV_FIX, x0 + 30 + (room > 0 ? rng() % room : 0), W_[hard / 4 > 3 ? 3 : hard / 4][k], 0, 0, 0, MUL[k]};
    slot = (slot + 1) % n;
  }
  if (m.place == PL_ICE) for (int i = 0; i < 3; i++) {  // geysers stay away from the pads
    int x = 80 + rng() % 480; bool ok = true;
    for (int k = 0; k < n; k++) ok &= abs(x - m.pad[k].x) > 52;
    if (ok) m.geyser[i] = x;
  }
  S.rng = keep;
  return &m;
}

// ---- goals ----------------------------------------------------------------
bool tasks_done(void) { return S.saved + S.aboard >= S.people && (!S.cargo || S.delivered); }

int goal_pad(void) {
  if (S.cargo && !S.delivered) return -1;
  int best = -1;
  int32_t near_ = 0x7FFFFFFF;
  bool done = tasks_done();
  for (int k = 0; k < S.n_pads; k++) {
    int kind = S.m->pad[k].kind;
    bool want = kind == PK_SCORE || (done ? kind == PK_GOAL : kind == PK_RESCUE && S.pad[k].waiting);
    int32_t d = labs((long)(S.pad[k].x - S.x) / 256);
    if (want && d < near_) { near_ = d; best = k; }
  }
  return best;
}
bool goal_pos(int32_t *x, int32_t *y) {
  int k = goal_pad();
  if (k >= 0) { *x = S.pad[k].x; *y = S.pad[k].y; return true; }
  if (!S.cargo) return false;
  int gx = S.hooked ? S.m->depot : S.cx / ONE;
  *x = gx * ONE;
  *y = floor_q8(gx * 256) * 256;
  return true;
}
bool speed_ok(int k) {
  int32_t vx = k >= 0 ? S.pad[k].vx : 0, vy = k >= 0 ? S.pad[k].vy : 0, a = k >= 0 ? S.pad[k].ang : 0;
  return S.vy - vy <= S.limit_v && labs((long)(S.vx - vx)) <= S.limit_h && labs((long)(S.ang - a)) <= S.limit_a;
}
int stars(bool *soft, bool *exact, bool *thrifty) {
  *soft = S.hit_v <= S.limit_v * 6 / 10 && S.hit_h <= S.limit_h * 7 / 10;
  *exact = S.hit_dx <= S.m->pad[S.on_pad < 0 ? 0 : S.on_pad].w * 256 / (S.easy ? 4 : 5);
  *thrifty = S.fuel >= S.fuel_max / 100 * S.m->fuel_star;
  int n = *soft + *exact + *thrifty;
  return n < 2 ? 1 : n;
}

// ---- hits -----------------------------------------------------------------
static void lose(Why why) {
  if (S.state == ST_LOST) return;
  S.state = ST_LOST;
  S.why = why;
  S.burning = false;
  S.brake_t = 0;
  world_event(why == WHY_FUEL ? EV_NO_FUEL : EV_CRASH, S.x, S.y, 0);
}

// Against something hard. (nx, ny) is Q12 and points at the ship. Gentle: it hops
// back. Harder: that costs a bit of the hull. Too hard: that was it.
static void bump(int32_t nx, int32_t ny, int32_t svx, int32_t svy, bool sound) {
  int32_t vx = S.vx - svx, vy = S.vy - svy;
  int32_t vn = -(((vx >> 4) * nx + (vy >> 4) * ny) >> 8);
  int32_t vt = labs((long)(((vx >> 4) * -ny + (vy >> 4) * nx) >> 8));
  if (vn < 0) vn = 0;
  int32_t hard = vn + vt / 3;
  if (hard > VEL(S.easy ? 85 : 48) || S.fuel <= 0) { lose(WHY_CRASH); return; }
  if (hard > VEL(S.easy ? 22 : 12) && !S.inv_t) {
    if (--S.hull <= 0) { lose(WHY_CRASH); return; }
    S.inv_t = RATE * 6 / 10;
    world_event(EV_BUMP, S.x - nx * 13 * 16, S.y - ny * 13 * 16, S.hull);
  } else if (sound && hard > VEL(5)) {
    world_event(EV_HIT, S.x - nx * 13 * 16, S.y - ny * 13 * 16, 0);
  }
  int32_t up = vn + vn * 4 / 10;
  if (up < vn + VEL(9)) up = vn + VEL(9);
  S.vx += (up >> 4) * nx >> 8;
  S.vy += (up >> 4) * ny >> 8;
  S.vx -= (S.vx - svx) >> 3;
}

// feet, corners and engine bell of the ship
static const int8_t POINT[][2] = {{-FOOT_X, FEET}, {FOOT_X, FEET}, {0, 10}, {-11, 5}, {11, 5}, {-10, -4}, {10, -4}, {-6, -12}, {6, -12}};
#define N_POINT ((int)(sizeof(POINT) / sizeof(POINT[0])))

static void land_on(int k, int32_t vn, int32_t vt) {
  S.state = ST_LANDED;
  S.on_pad = k;
  S.land_t = 0;
  S.armed = false;
  S.hit_v = vn < 0 ? 0 : vn;
  S.hit_h = labs((long)vt);
  S.hit_a = labs((long)(S.ang - S.pad[k].ang));
  S.hit_dx = labs((long)(S.x - S.pad[k].x)) >> 8;
  S.burning = false;
  S.brake_t = 0;
  world_event(EV_LAND, S.pad[k].x, S.pad[k].y, k);
}

static bool hit_pads(int32_t sn, int32_t cs) {
  for (int k = 0; k < S.n_pads; k++) {
    const Pad *p = &S.pad[k];
    int hw = S.m->pad[k].w * 128;
    int32_t dx = (S.x - p->x) >> 8, dy = (S.y - p->y) >> 8;   // Q8
    if (labs((long)dx) > hw + 18 * 256 || labs((long)dy) > 34 * 256) continue;
    int32_t ps = sin_q12(p->ang), pc = cos_q12(p->ang);
    int32_t lx = (dx * pc + dy * ps) >> 12, ly = (dy * pc - dx * ps) >> 12;   // the ship as the pad sees it
    int32_t deep = -1; int which = 0;
    for (int i = 0; i < N_POINT; i++) {
      int32_t rx = (POINT[i][0] * cs - POINT[i][1] * sn) >> 4, ry = (POINT[i][0] * sn + POINT[i][1] * cs) >> 4;
      int32_t qx = lx + ((rx * pc + ry * ps) >> 12), qy = ly + ((ry * pc - rx * ps) >> 12);
      int32_t d = ly < 0 ? qy : 8 * 256 - qy;  // from above or from below
      if (labs((long)qx) > hw + 256 || d < 0 || d > 14 * 256) continue;
      if (d > deep) { deep = d; which = i; }
    }
    if (deep < 0) continue;
    int32_t rvx = S.vx - p->vx, rvy = S.vy - p->vy;
    int32_t vn = ((rvy >> 4) * pc - (rvx >> 4) * ps) >> 8, vt = ((rvx >> 4) * pc + (rvy >> 4) * ps) >> 8;
    if (ly < 0) {
      if (vn < 0) continue;              // already leaving
      if (vn <= S.limit_v && labs((long)vt) <= S.limit_h && labs((long)(S.ang - p->ang)) <= S.limit_a && labs((long)lx) <= hw && which < 2) {
        land_on(k, vn, vt);
        return true;
      }
      S.x += ps * deep >> 4;
      S.y -= pc * deep >> 4;
      if (labs((long)(S.ang - p->ang)) > S.limit_a * 2) { lose(WHY_CRASH); return true; }
      bump(ps, -pc, p->vx, p->vy, true);
      if (S.state == ST_FLY && labs((long)lx) > hw) S.vx += lx > 0 ? VEL(12) : -VEL(12);
    } else {
      S.y += deep * 256;
      bump(0, 4096, p->vx, p->vy, true);
    }
    return true;
  }
  return false;
}

static void hit_terrain(int32_t sn, int32_t cs) {
  int32_t deep = 0, wx = 0; bool top = false;
  for (int i = 0; i < N_POINT; i++) {
    int32_t x = (S.x >> 8) + ((POINT[i][0] * cs - POINT[i][1] * sn) >> 4), y = (S.y >> 8) + ((POINT[i][0] * sn + POINT[i][1] * cs) >> 4);
    int32_t d = y - floor_q8(x);
    if (d > deep) { deep = d; wx = x; top = false; }
    if (has_ceil()) { d = ceil_q8(x) - y; if (d > deep) { deep = d; wx = x; top = true; } }
  }
  if (!deep) return;
  if (deep > 12 * 256) { lose(WHY_CRASH); return; }
  int32_t (*edge)(int32_t) = top ? ceil_q8 : floor_q8;
  int32_t sl = (edge(wx + 3 * 256) - edge(wx - 3 * 256)) / 6;  // slope, Q8
  int32_t l = world_root(sl * sl + 65536);
  int32_t nx = sl * 4096 / l, ny = -256 * 4096 / l;
  if (top) { nx = -nx; ny = -ny; }
  int32_t out = deep * 256 / l + 64;     // straight out is shorter than straight up
  S.x += nx * out >> 4;
  S.y += ny * out >> 4;
  bump(nx, ny, 0, 0, true);
}

// ---- cargo ----------------------------------------------------------------
static void move_cargo(void) {
  if (!S.cargo || S.delivered) return;
  if (!S.hooked && (labs((long)(S.cx - S.x)) > 60 * ONE || labs((long)(S.cy - S.y)) > 60 * ONE)) return;
  int32_t dx = (S.cx - S.x) >> 8, dy = (S.cy - S.y) >> 8, d = world_root(dx * dx + dy * dy);
  if (!S.hooked) {
    if (S.state == ST_FLY && dy > 14 * 256 && d < (CABLE + 3) * 256 && labs((long)dx) < 14 * 256 && labs((long)S.vx) < VEL(45) && labs((long)S.vy) < VEL(45)) {
      S.hooked = true;
      world_event(EV_HOOK, S.cx, S.cy, 0);
    }
    return;
  }
  S.cvy += S.gravity;
  S.cvx += S.wind;
  S.cvx -= S.cvx >> 8;                   // swings die out slowly
  S.cx += S.cvx;
  S.cy += S.cvy;
  int32_t g = floor_q8(S.cx >> 8) * 256 - 6 * ONE;
  bool ground = false;
  if (S.cy >= g) { S.cy = g; ground = true; if (S.cvy > 0) S.cvy = 0; S.cvx -= S.cvx >> 3; }
  if (has_ceil()) { int32_t c = ceil_q8(S.cx >> 8) * 256 + 6 * ONE; if (S.cy < c && c < g) { S.cy = c; if (S.cvy < 0) S.cvy = 0; } }
  dx = (S.cx - S.x) >> 8; dy = (S.cy - S.y) >> 8;
  d = world_root(dx * dx + dy * dy);
  if (d > CABLE * 256) {
    int32_t nx = dx * 4096 / d, ny = dy * 4096 / d, over = d - CABLE * 256;
    S.cx -= nx * over >> 4;
    S.cy -= ny * over >> 4;
    int32_t vr = (((S.cvx - S.vx) >> 4) * nx + ((S.cvy - S.vy) >> 4) * ny) >> 8;
    if (vr > 0) {
      int32_t a = vr * 82 / 100, b = vr - a;
      S.cvx -= (a >> 4) * nx >> 8; S.cvy -= (a >> 4) * ny >> 8;
      if (S.state == ST_FLY) { S.vx += (b >> 4) * nx >> 8; S.vy += (b >> 4) * ny >> 8; }
    }
  }
  if (ground && labs((long)(S.cx / ONE - S.m->depot)) < 20 && labs((long)S.cvx) < VEL(35)) {
    S.hooked = false;
    S.delivered = true;
    world_event(EV_DROP, S.cx, S.cy, 0);
  }
}

// ---- meteors, geysers, wind ------------------------------------------------
int geyser_power(int i) {
  int per = RATE * 5, t = (S.t + i * RATE * 17 / 10) % per;
  if (!S.m->geyser[i]) return 0;
  if (t < RATE) return -1 - t * 99 / RATE;                      // rumbles for a second
  t -= RATE;
  if (t < RATE * 3 / 2) return t < 12 ? 10 + t * 90 / 12 : t > RATE * 3 / 2 - 18 ? (RATE * 3 / 2 - t) * 100 / 18 : 100;
  return 0;
}

static void move_dangers(void) {
  const Mission *m = S.m;
  S.wind = 0;
  if (m->wind || m->gust) {
    int32_t g = (sin_q12(S.t * 97) + sin_q12(S.t * 173 + 9000)) / 2;
    S.wind = (ACC(m->wind) + ACC(m->gust) * g / 4096) * (S.easy ? 1 : 2) / 2;
  }
  if (S.state == ST_FLY) for (int i = 0; i < 3; i++) {
    int p = geyser_power(i);
    if (p == 2 || p == 10) world_event(EV_GEYSER, m->geyser[i] * ONE, 0, i);
    int32_t dx = S.x / ONE - m->geyser[i], up = (floor_q8(m->geyser[i] * 256) >> 8) - S.y / ONE;
    if (p <= 0 || labs((long)dx) > 16 || up < 0 || up > GEYSER_H) continue;
    S.vy -= ACC(95) * p / 100 * (GEYSER_H + 30 - up) / (GEYSER_H + 30);
    S.vx += dx > 0 ? ACC(12) : -ACC(12);
  }
  if (m->meteor && S.t > RATE * 3 && S.t % (m->meteor * 10) == 0) {
    for (int i = 0; i < MAX_METEORS; i++) if (!S.met[i].on) {
      int side = rng() & 1 ? 1 : -1;
      Meteor *o = &S.met[i];
      o->on = true;
      o->vx = side * VEL(40 + rng() % 30);
      o->vy = VEL(75 + rng() % 35);
      o->y = S.y - 200 * ONE;
      if (o->y > -20 * ONE) o->y = -20 * ONE;
      o->x = S.x - side * 100 * ONE + ((int)(rng() % 180) - 90) * ONE;
      break;
    }
  }
  for (int i = 0; i < MAX_METEORS; i++) {
    Meteor *o = &S.met[i];
    if (!o->on) continue;
    o->x += o->vx;
    o->y += o->vy;
    if (o->y > floor_q8(o->x >> 8) * 256) { o->on = false; world_event(EV_METEOR, o->x, o->y, 0); continue; }
    int32_t dx = (o->x - S.x) >> 16, dy = (o->y - S.y) >> 16;
    if (dx * dx + dy * dy < 15 * 15 && S.state == ST_FLY && !S.inv_t) {
      o->on = false;
      world_event(EV_METEOR, o->x, o->y, 1);
      if (--S.hull <= 0) { lose(WHY_METEOR); return; }
      S.inv_t = RATE;
      S.vx += o->vx / 3;
      S.vy += o->vy / 4;
      world_event(EV_BUMP, S.x, S.y, S.hull);
    }
  }
}

// ---- one step -------------------------------------------------------------
static void stand(void) {
  Pad *p = &S.pad[S.on_pad];
  const PadDef *d = &S.m->pad[S.on_pad];
  S.land_t++;
  S.x += p->vx;
  S.vx = p->vx; S.vy = p->vy;
  int32_t lx = S.x - p->x;
  int32_t down = (p->ang ? (int32_t)((lx >> 8) * (sin_q12(p->ang) >> 4)) : 0);
  S.y = p->y + down - (FEET * 16) * cos_q12(p->ang);
  S.ang += (p->ang - S.ang) / 4;
  if (S.state == ST_WON) return;
  if (d->kind == PK_SCORE) { S.state = ST_WON; world_event(EV_WIN, p->x, p->y, S.on_pad); return; }
  if (d->kind == PK_GOAL) {
    if (S.aboard) { S.saved += S.aboard; world_event(EV_HOME, p->x, p->y, S.aboard); S.aboard = 0; }
    if (tasks_done()) { S.state = ST_WON; world_event(EV_WIN, p->x, p->y, S.on_pad); return; }
  }
  if (d->kind == PK_RESCUE && p->waiting && S.land_t % RATE == RATE - 1) {
    p->waiting--;
    S.aboard++;
    world_event(EV_BOARD, S.x, S.y, S.aboard);
  }
  if (d->kind == PK_FUEL && S.fuel < S.fuel_max) {
    S.fuel += S.fuel_max / (RATE * 2);
    if (S.fuel >= S.fuel_max) { S.fuel = S.fuel_max; world_event(EV_FUEL_FULL, S.x, S.y, 0); }
  }
  if (S.fuel <= 0 && d->kind != PK_FUEL && S.land_t > RATE * 2) { lose(WHY_FUEL); return; }
  if (!In.thrust) S.armed = true;
  if (In.thrust && S.armed && S.fuel > 0) {
    S.state = ST_FLY;
    S.vy -= VEL(16);
    S.y -= ONE;
    world_event(EV_OFF, S.x, S.y, 0);
    S.on_pad = -1;
  }
}

static void fly(void) {
  int32_t most = S.easy ? DEG(42) : DEG(85);
  if (In.tilt) {
    int32_t d = clampl(In.target, -most, most) - S.ang;
    S.ang += clampl(d / 6, -DEG(4), DEG(4));
  } else {
    int32_t want = In.rot * DEG(2);
    S.spin += clampl(want - S.spin, -DEG(1) / 6, DEG(1) / 6);
    if (!In.rot) S.spin = 0;
    S.ang = clampl(S.ang + S.spin, -most, most);
    if (S.easy && !In.rot) S.ang -= S.ang / 24;                   // finds level by itself
  }
  if (S.brake_t) S.brake_t--;
  if (In.brake && !S.brake_t && S.fuel > 0) { S.brake_t = BRAKE_T + BRAKE_REST; world_event(EV_BRAKE, S.x, S.y, 0); }
  In.brake = false;
  bool strong = S.brake_t > BRAKE_REST;
  S.burning = (In.thrust || strong) && S.fuel > 0;
  int32_t sn = sin_q12(S.ang), cs = cos_q12(S.ang);
  S.vy += S.gravity;
  S.vx += S.wind;
  if (S.burning) {
    int32_t p = strong ? S.power * 2 : S.power;
    S.vx += p * sn >> 12;
    S.vy -= p * cs >> 12;
    S.fuel -= strong ? 4 : 1;
    if (S.fuel <= 0) { S.fuel = 0; world_event(EV_NO_FUEL, S.x, S.y, 1); }
  }
  int32_t vmax = VEL(150);
  S.vx = clampl(S.vx, -vmax, vmax);
  S.vy = clampl(S.vy, -vmax, vmax);
  S.x += S.vx;
  S.y += S.vy;
  if (S.x < 16 * ONE) { S.x = 16 * ONE; S.vx = labs((long)S.vx) / 3; }
  int32_t right = (S.nodes - 1) * STEP * ONE - 16 * ONE;
  if (S.x > right) { S.x = right; S.vx = -labs((long)S.vx) / 3; }
  if (!has_ceil() && S.y < 24 * ONE) { S.vy += ACC(60); if (S.y < 14 * ONE) { S.y = 14 * ONE; if (S.vy < 0) S.vy = 0; } }
  if (!hit_pads(sn, cs)) hit_terrain(sn, cs);
}

void world_step(void) {
  S.t++;
  if (S.inv_t) S.inv_t--;
  move_pads();
  move_dangers();
  if (S.state == ST_FLY) fly();
  else if (S.state == ST_LANDED || S.state == ST_WON) stand();
  move_cargo();
}
