#include "game.h"

// ---------------------------------------------------------------------------
// The world: sky, hills, rock, pads, people and the ship. World units become
// screen pixels with SX() and SY(); zoom 1 (256) far away, zoom 2 (512) at a pad.
// ---------------------------------------------------------------------------
static Bmp s_sky, s_tex, s_ship[3], s_ship_s, s_things, s_things_s, s_carrier;
Bmp g_logo;
// Room for what changes from place to place, taken once: with little memory to spare
// (Pebble Round 2) freeing and taking it again would end in crumbs.
#define SKY_W (W + 16)
#define LOGO_W 180
#define LOGO_H 92
static uint8_t *s_sky_room, *s_tex_room, *s_extra_room;   // extra: the logo, or the ship to land on
#define SHIP_ROWS (ROUND ? 2 : 3)        // the Round 2 has no room for the steepest angles at zoom 2
static int s_place = -1;
static int32_t s_cx, s_cy, s_vx, s_vy;   // Q8: middle of the picture, and how fast it moves
static int s_zoom = 256;
static int s_shake, s_legs, s_squash, s_dead_t, s_board_t;
static int s_wind_x;                     // Q4, everything that blows

#define SX(q8) (CX + (int)(((q8) - s_cx) * s_zoom >> 16))
#define SY(q8) (H / 2 + (int)(((q8) - s_cy) * s_zoom >> 16))
#define Z(u) ((u) * s_zoom >> 8)
#define NEAR (s_zoom >= 384)

static const struct { col edge, edge2, glow, dust, ridge, ridge2, rim, mote; } LOOK[N_PLACES] = {
  [PL_MOON] = {WHITE, RGB(1, 2, 3), RGB(0, 1, 2), RGB(2, 2, 2), RGB(1, 1, 1), RGB(0, 0, 1), RGB(1, 1, 2), RGB(1, 1, 2)},
  [PL_MARS] = {RGB(3, 3, 2), RGB(3, 2, 0), RGB(3, 0, 0), RGB(3, 2, 1), RGB(1, 0, 0), RGB(1, 0, 0), RGB(3, 1, 0), RGB(3, 2, 1)},
  [PL_ICE] = {WHITE, RGB(0, 3, 3), RGB(0, 2, 2), WHITE, RGB(0, 1, 2), RGB(0, 0, 1), RGB(0, 2, 3), WHITE},
  [PL_ROCK] = {RGB(3, 3, 1), RGB(2, 3, 0), RGB(0, 2, 0), RGB(3, 2, 1), RGB(1, 0, 0), BLACK, RGB(2, 1, 0), RGB(2, 1, 0)},
  [PL_CAVE] = {RGB(3, 2, 3), RGB(3, 0, 3), RGB(1, 0, 2), RGB(2, 1, 3), RGB(1, 0, 1), RGB(0, 0, 1), RGB(1, 0, 2), RGB(0, 3, 2)},
};
#define L (LOOK[s_place])

// ---------------------------------------------------------------------------
// Pictures
// ---------------------------------------------------------------------------
void view_deinit(void) {
  Bmp *all[] = {&s_ship[0], &s_ship[1], &s_ship[2], &s_ship_s, &s_things, &s_things_s};
  for (int i = 0; i < (int)ARRAY_LENGTH(all); i++) bmp_free(all[i]);
  free(s_sky_room);
  free(s_tex_room);
  free(s_extra_room);
}

static void load_once(void) {
  static const uint32_t SHIP[3] = {RESOURCE_ID_SHIP0, RESOURCE_ID_SHIP1, RESOURCE_ID_SHIP2};
  for (int i = 0; i < SHIP_ROWS; i++) bmp_load(&s_ship[i], SHIP[i]);
  bmp_load(&s_ship_s, RESOURCE_ID_SHIP_S);
  bmp_load(&s_things, RESOURCE_ID_THINGS);
  bmp_load(&s_things_s, RESOURCE_ID_THINGS_S);
  s_sky_room = malloc(RAW_SIZE(SKY_W, H));
  s_tex_room = malloc(RAW_SIZE(64, 64));
  s_extra_room = malloc(RAW_SIZE(LOGO_W, LOGO_H));
  if (!s_sky_room || !s_tex_room || !s_extra_room) APP_LOG(APP_LOG_LEVEL_ERROR, "no room, heap %d", (int)heap_bytes_free());
}

void view_place(int place, bool logo) {
  static const uint32_t SKY[N_PLACES] = {RESOURCE_ID_BG0, RESOURCE_ID_BG1, RESOURCE_ID_BG2, RESOURCE_ID_BG3, RESOURCE_ID_BG4},
                        TEX[N_PLACES] = {RESOURCE_ID_TEX0, RESOURCE_ID_TEX1, RESOURCE_ID_TEX2, RESOURCE_ID_TEX3, RESOURCE_ID_TEX4};
  bool carrier = false;
  if (S.m) for (int k = 0; k < S.n_pads; k++) carrier |= S.m->pad[k].move == MV_SHIP;
  if (!s_sky_room) load_once();
  if (place != s_place) {
    bmp_raw(&s_sky, SKY[place], s_sky_room, SKY_W, H);
    bmp_raw(&s_tex, TEX[place], s_tex_room, 64, 64);
    s_place = place;
  }
  if (logo) { if (!g_logo.data) bmp_raw(&g_logo, RESOURCE_ID_LOGO, s_extra_room, LOGO_W, LOGO_H); s_carrier.data = NULL; }
  else if (carrier) { if (!s_carrier.data) bmp_raw(&s_carrier, RESOURCE_ID_CARRIER, s_extra_room, 176, 60); g_logo.data = NULL; }
}

// ---------------------------------------------------------------------------
// Particles and the phosphor trail, in world units Q8
// ---------------------------------------------------------------------------
typedef enum { P_FIRE, P_DUST, P_SPARK, P_DEBRIS, P_STEAM, P_SMOKE } PKind;
typedef struct { int32_t x, y; int16_t vx, vy; uint8_t life, kind; col c; } Part;
#define N_PART 72
static Part s_part[N_PART];
static int s_next;
#define TRAIL 30
static struct { int32_t x, y; } s_trail[TRAIL];
static int s_trail_n;

static void part(PKind k, int32_t x, int32_t y, int vx, int vy, int life, col c) {
  s_part[s_next] = (Part){x, y, vx, vy, life, k, c};
  s_next = (s_next + 1) % N_PART;
}
static void burst(PKind k, int32_t x, int32_t y, int n, int speed, int life, col c) {
  while (n--) {
    int32_t a = rnd(0x10000);
    int v = speed / 3 + rnd(speed);
    part(k, x, y, sin_s(a, v), cos_s(a, v), life / 2 + rnd(life), c);
  }
}

void view_reset(void) {
  memset(s_part, 0, sizeof(s_part));
  s_trail_n = s_shake = s_dead_t = s_board_t = s_squash = 0;
  s_legs = 0;
  s_zoom = 256;
  s_vx = s_vy = 0;
  s_cx = S.x >> 8;
  s_cy = (S.y >> 8) + 40 * 256;
  // the camera comes flying from the goal
  int32_t gx, gy;
  if (G.mode != MO_TITLE && goal_pos(&gx, &gy)) { s_cx = gx >> 8; s_cy = (gy >> 8) - 30 * 256; }
}

void view_event(Event e, int32_t x, int32_t y, int n) {
  int32_t px_ = x >> 8, py = y >> 8;
  switch (e) {
    case EV_LAND:
      s_squash = clamp(S.hit_v / (S.limit_v / 8 + 1), 2, 9);
      for (int i = 0; i < 14; i++) part(P_DUST, (S.x >> 8) + (rnd(24) - 12) * 256, (S.y >> 8) + FEET * 256, (i & 1 ? 1 : -1) * (150 + rnd(400)), -rnd(130), 10 + rnd(14), L.dust);
      break;
    case EV_CRASH:
      s_shake = 16;
      s_dead_t = 1;
      burst(P_SPARK, px_, py, 18, 900, 12, WHITE);
      burst(P_FIRE, px_, py, 22, 520, 22, YELLOW);
      burst(P_DEBRIS, px_, py - 512, 14, 620, 40, AMBER);
      break;
    case EV_BUMP: s_shake = 7; burst(P_SPARK, px_, py, 12, 500, 12, YELLOW); break;
    case EV_HIT: burst(P_SPARK, px_, py, 4, 300, 8, YELLOW); break;
    case EV_METEOR: burst(P_FIRE, px_, py, 9, 380, 14, AMBER); burst(P_DUST, px_, py, 5, 300, 16, L.dust); if (n) s_shake = 8; break;
    case EV_OFF: for (int i = 0; i < 8; i++) part(P_DUST, px_, py + FEET * 256, (i & 1 ? 1 : -1) * (150 + rnd(300)), -rnd(100), 10 + rnd(10), L.dust); break;
    case EV_BRAKE: s_shake = 4; break;
    case EV_HOOK: case EV_DROP: burst(P_SPARK, px_, py, 10, 300, 12, GREEN); break;
    case EV_BOARD: burst(P_SPARK, px_, py, 8, 260, 10, CYAN); break;
    default: break;
  }
}

// ---------------------------------------------------------------------------
// Camera, once per frame
// ---------------------------------------------------------------------------
static int s_aim;                        // the pad or place that counts, -1 = none
static bool s_close;                     // near it: zoom in

static void camera(void) {
  int32_t gx = 0, gy = 0;
  bool goal = goal_pos(&gx, &gy);
  s_aim = S.on_pad >= 0 ? S.on_pad : goal_pad();
  if (S.on_pad >= 0) { gx = S.pad[S.on_pad].x; gy = S.pad[S.on_pad].y; goal = true; }
  if (S.state == ST_FLY && S.on_pad < 0) {  // any pad will do to look closer
    for (int k = 0; k < S.n_pads; k++) if (labs((long)(S.pad[k].x - S.x)) < 60 * ONE && S.pad[k].y - S.y > 0 && S.pad[k].y - S.y < 90 * ONE) { gx = S.pad[k].x; gy = S.pad[k].y; goal = true; s_aim = k; }
  }
  int far = s_close ? 78 : 56, high = s_close ? 76 : 60;
  s_close = goal && labs((long)(gx - S.x)) < far * ONE && gy - S.y > -12 * ONE && gy - S.y < high * ONE && G.mode != MO_INTRO;
  if (S.cargo && !S.delivered) s_close = false;
  int want = s_close || S.state == ST_WON ? 512 : 256;
  if (S.state == ST_LOST && s_zoom > 256) want = s_zoom;
  s_zoom += clamp(want - s_zoom, -22, 22);
  int32_t x = (S.x >> 8) + S.vx / 256 * 22, y = (S.y >> 8) + S.vy / 256 * 20 + 14 * 256;
  if (S.cargo && S.hooked) y += 14 * 256;
  if (s_close) { x = ((S.x >> 8) * 3 + (gx >> 8)) / 4; y = ((S.y >> 8) + (gy >> 8)) / 2 - 5 * 256; }
  else if (goal && labs((long)(gx - S.x)) < 100 * ONE && gy > S.y) {  // show where it goes down, as long as the ship stays in sight
    int32_t see = (gy >> 8) - (H / 2 - (ROUND ? 70 : 44)) * 256, most = (S.y >> 8) + (H / 2 - (ROUND ? 84 : 58)) * 256;
    if (see > y) y = see < most ? see : most;
  }
  if (S.state == ST_WON) { x = S.x >> 8; y = (S.y >> 8) - 26 * 256; }   // room for the stars
  if (G.mode == MO_INTRO) y = (S.y >> 8) - 26 * 256;   // the ship under the words
  if (G.mode == MO_INTRO && G.t < SEC(0.7)) return;  // first a look at where to go
  int half_w = (W / 2 << 16) / s_zoom, half_h = (H / 2 << 16) / s_zoom, ww = (S.nodes - 1) * STEP * 256;
  if (!ROUND) x = clamp(x, half_w, ww - half_w);
  int low = S.m->h * 256 + (ROUND ? 30 * 256 : 0) - half_h;
  if (y > low) y = low;
  if (has_ceil()) y = clamp(y, half_h - 40 * 256, low);
  int soft = G.mode == MO_INTRO ? 6 : G.mode == MO_PLAY && S.t < RATE * 2 ? 12 : 5;
  s_cx += (x - s_cx) / soft;
  s_cy += (y - s_cy) / soft;
}

void view_tick(void) {
  if (G.mode == MO_MAP || G.mode == MO_OVER) return;
  camera();
  int height = (floor_q8(S.x >> 8) - (S.y >> 8)) / 256 - FEET;
  if (s_aim >= 0 && labs((long)(S.pad[s_aim].x - S.x)) < 40 * ONE && S.pad[s_aim].y > S.y) height = (S.pad[s_aim].y - S.y) / ONE - FEET;
  s_legs += clamp((height < 85 || S.state != ST_FLY ? 16 : 0) - s_legs, -1, 1);
  if (s_squash) s_squash--;
  if (s_shake) s_shake--;
  if (s_dead_t) s_dead_t++;
  s_wind_x += S.wind / 20 + (L.dust == WHITE ? 6 : 0);
  int32_t x = S.x >> 8, y = S.y >> 8;
  if (S.state == ST_FLY && g_t % 3 == 0) {
    memmove(&s_trail[1], &s_trail[0], sizeof(s_trail[0]) * (TRAIL - 1));
    s_trail[0].x = x; s_trail[0].y = y;
    if (s_trail_n < TRAIL) s_trail_n++;
  } else if (S.state != ST_FLY && s_trail_n && g_t % 2) s_trail_n--;
  if (S.burning) {
    bool strong = S.brake_t > BRAKE_REST;
    int32_t sn = sin_q12(S.ang), cs = cos_q12(S.ang);
    int32_t nx = x - sn * 13 / 16, ny = y + cs * 13 / 16;
    for (int i = 0; i < (strong ? 4 : 2); i++) {
      int v = 500 + rnd(500), w = rnd(260) - 130;
      part(P_FIRE, nx, ny, S.vx / 128 - sn * v / 4096 + cs * w / 4096, S.vy / 128 + cs * v / 4096 + sn * w / 4096, 6 + rnd(9), strong ? WHITE : YELLOW);
    }
    if (height < 48) for (int i = 0; i < 2; i++) {   // blows the dust away
      int side = rnd(2) ? 1 : -1;
      part(P_DUST, x - sn * height / 16 + side * rnd(9) * 256, y + (height + FEET - 1) * 256, side * (260 + rnd(560 - height * 7)), -40 - rnd(130), 8 + rnd(14), L.dust);
    }
  }
  if (S.state == ST_LOST && S.why != WHY_FUEL && g_t % (s_dead_t < 60 ? 3 : 7) == 0) part(P_SMOKE, x + (rnd(16) - 8) * 256, y + 4 * 256, rnd(80) - 40, -120 - rnd(120), 26 + rnd(14), RGB(1, 1, 1));
  for (int i = 0; i < 3; i++) {
    int p = geyser_power(i);
    if (!p) continue;
    int32_t gx = S.m->geyser[i] * 256, gy = floor_q8(gx);
    if (p < 0) { if (rnd(100) < 20 - p / 2) part(P_STEAM, gx + (rnd(9) - 4) * 256, gy, rnd(80) - 40, -150 - rnd(150), 6 + rnd(6), RGB(0, 2, 3)); }
    else for (int k = 0; k < 2; k++) part(P_STEAM, gx + (rnd(13) - 6) * 256, gy - rnd(GEYSER_H * p / 100) * 256, rnd(200) - 100, -900 - rnd(500), 6 + rnd(8), rnd(3) ? WHITE : CYAN);
  }
  for (int i = 0; i < MAX_METEORS; i++) if (S.met[i].on && g_t % 2) part(P_FIRE, S.met[i].x >> 8, S.met[i].y >> 8, S.met[i].vx / 512, S.met[i].vy / 512, 8 + rnd(8), AMBER);
  for (int i = 0; i < N_PART; i++) {
    Part *q = &s_part[i];
    if (!q->life) continue;
    q->life--;
    q->x += q->vx;
    q->y += q->vy;
    if (q->kind == P_DEBRIS || q->kind == P_SPARK) q->vy += 24;
    if (q->kind == P_DUST) { q->vx -= q->vx / 10; q->vx += S.wind / 60; }
    if (q->kind == P_SMOKE) q->vx += S.wind / 50;
    int32_t g = floor_q8(q->x);
    if (q->kind != P_STEAM && q->y > g) {
      q->y = g;
      if (q->kind == P_FIRE) { q->vx = q->vx + (rnd(2) ? q->vy / 2 : -q->vy / 2); q->vy = -rnd(60); }
      else q->vy = -q->vy / 2;
    }
  }
}

static void draw_parts(bool front) {
  for (int i = 0; i < N_PART; i++) {
    const Part *q = &s_part[i];
    if (!q->life || (q->kind == P_DEBRIS || q->kind == P_SPARK) != front) continue;
    int x = SX(q->x), y = SY(q->y), l = q->life, r = NEAR ? 2 : 1;
    if (x < -8 || x > W + 8 || y < -8 || y > H + 8) continue;
    switch (q->kind) {
      case P_FIRE: { col c = l > 11 ? q->c : l > 8 ? YELLOW : l > 5 ? AMBER : l > 2 ? RED : RGB(1, 0, 0); int s = l > 4 ? r + 1 : r; rect(x - s / 2, y - s / 2, s, s, c); break; }
      case P_DUST: { int s = l > 12 ? r : r + 1; if (l > 5 || g_t & 1) ell(x, y, s, s, l > 9 ? q->c : l > 4 ? RGB((q->c >> 4 & 3) / 2 + 1, (q->c >> 2 & 3) / 2, (q->c & 3) / 2) : GREY); break; }
      case P_SMOKE: { int s = (40 - l) / 6 * r / 2 + r; if (l > 8) for (int k = -s; k <= s; k++) hdither(x - s + abs(k) / 2, x + s - abs(k) / 2, y + k, q->c); break; }
      case P_STEAM: ell(x, y, r + (l < 6), r + (l < 6), l > 3 ? q->c : RGB(0, 1, 2)); break;
      case P_SPARK: rect(x, y, r, r, l > 4 ? q->c : AMBER); break;
      default: { int32_t a = l * 5000 + i * 9000; line(x - cos_s(a, r + 1), y - sin_s(a, r + 1), x + cos_s(a, r + 1), y + sin_s(a, r + 1), r, i % 3 ? q->c : SILVER); }
    }
  }
}

// ---------------------------------------------------------------------------
// Sky, stars, hills, rock
// ---------------------------------------------------------------------------
void draw_sky(int shift) {               // shift 0..16
  for (int y = 0; y < H; y++) bmp_row(&s_sky, y, -shift, y);
}

static uint32_t mix(uint32_t i) { i *= 2654435761u; i ^= i >> 15; i *= 2246822519u; return i ^ i >> 13; }

static void draw_stars(void) {
  if (s_place == PL_CAVE || s_place == PL_MARS) return;
  for (int i = 0; i < 34; i++) {         // two layers that slide past
    uint32_t r = mix(i + 5);
    int d = i < 22 ? 10 : 5;
    int x = ((int)(r & 0xFFF) - (s_cx >> 8) / d) % (W + 6), y = ((int)(r >> 12 & 0xFFF) - (s_cy >> 8) / d) % (H * 3 / 4);
    if (x < 0) x += W + 6;
    if (y < 0) y += H * 3 / 4;
    bool wink = ((g_t + (r >> 24)) & 63) < 4;
    px(x, y, wink ? WHITE : i < 22 ? RGB(1, 1, 2) : RGB(2, 2, 3));
    if (i >= 30 || (wink && i > 20)) { col c = RGB(1, 1, 3); px(x - 1, y, c); px(x + 1, y, c); px(x, y - 1, c); px(x, y + 1, c); }
  }
}

static int hill(int x, int wave, int seed) {  // 0..255
  int i = x / wave, f = x % wave;
  return ((mix(i * 7 + seed) & 255) * (wave - f) + (mix(i * 7 + 7 + seed) & 255) * f) / wave;
}

static int16_t s_top[W], s_roof[W], s_hill[W];
static int8_t s_shade[W];

static void draw_ground(void) {
  int32_t step = 65536 / s_zoom, x0 = s_cx - CX * step;
  bool cave = has_ceil();
  int sway = s_shake ? rnd(s_shake / 2 + 1) - s_shake / 4 : 0;
  for (int x = 0; x < W; x++) s_top[x] = clamp(SY(floor_q8(x0 + x * step)) + sway, -200, H + 60);
  if (cave) for (int x = 0; x < W; x++) s_roof[x] = clamp(SY(ceil_q8(x0 + x * step)) + sway, -60, H + 60);
  if (!cave) {                           // hills halfway to the horizon
    int off = (s_cx >> 8) / 2 + 4000, dy = H * 74 / 100 - ((s_cy >> 8) - S.m->h + 150) / 5;
    for (int x = 0; x < W; x++) s_hill[x] = dy - hill(x + off, 46, s_place) * 34 / 256 - hill(x + off, 13, 9) * 11 / 256;
    curtain(s_hill, s_top, L.ridge, L.ridge2, L.rim);
  }
  int32_t light = S.x >> 8;
  int reach = 0;
  if (S.burning) { int h = (floor_q8(light) - (S.y >> 8)) / 256 - FEET; reach = h < 60 ? 34 - h / 3 : 0; }
  int lx = SX(light), lr = Z(reach);
  for (int x = 0; x < W; x++) {
    int a = s_top[x > 1 ? x - 2 : 0], b = s_top[x < W - 2 ? x + 2 : W - 1];
    int v = (a - b) * 5 + 14;            // slopes to the left catch the light
    if (lr && abs(x - lx) < lr) v -= 18 * (lr - abs(x - lx)) / lr + (g_t & 1) * 3;
    s_shade[x] = clamp(v, 2, 34);
  }
  Rock r = {&s_tex, L.edge, L.edge2, L.glow, (x0 & 0xFFFFFF), 0, step};
  r.v = (s_cy - (H / 2 + sway) * step) & 0xFFFF;
  ground(s_top, cave ? s_roof : NULL, s_shade, &r);
  // the shadow of the ship, longer when it is higher
  if (S.state != ST_LOST) {
    int32_t g = floor_q8(S.x >> 8);
    int h = clamp((g - (S.y >> 8)) / 256 - FEET, 0, 90), half = Z(11) * (120 - h) / 120, sx = SX((S.x >> 8) + h * 70);
    for (int x = sx - half; x <= sx + half + Z(h) / 6; x++) if (x >= 0 && x < W && (h < 55 || x & 1)) shadow(x, x, s_top[x], Z(4) + 1);
  }
}

// ---------------------------------------------------------------------------
// Things from the sheets
// ---------------------------------------------------------------------------
// (x, y, w, h) in units on the sheet; the middle of the bottom goes to (cx, by)
static void thing(int x, int y, int w, int h, int cx, int by, int zoom, bool flip) {
  if (zoom >= 384) spr(&s_things, x * 2, y * 2, w * 2, h * 2, cx, by - h * zoom / 512, zoom / 2, flip, 0);
  else spr(&s_things_s, x, y, w, h, cx, by - h * zoom / 512, zoom, flip, 0);
}
void draw_man(int cx, int by, int zoom, int pose, bool orange, bool flip) { thing(pose * 10, orange ? 12 : 0, 10, 12, cx, by + (zoom >> 8), zoom, flip); }

void draw_man_shape(int cx, int by, col c) { spr(&s_things_s, 0, 12, 10, 12, cx, by - 6, 256, false, c); }

static void lamp(int x, int y, col c, int phase) {
  bool on = ((g_t + phase) & 31) < 7;
  if (on) { rect(x - 2, y - 2, 5, 5, RGB((c >> 4 & 3) / 2, (c >> 2 & 3) / 2, (c & 3) / 2)); }
  rect(x - 1, y - 1, NEAR ? 3 : 2, NEAR ? 3 : 2, on ? c : RGB(1, 1, 1));
}

static void flag(int x, int y, int up) {  // up 0..16: how far it is raised
  int hgt = Z(16), s = Z(1);
  line(x, y, x, y - hgt, s, WHITE);
  int fy = y - hgt * up / 16;
  for (int i = 0; i < Z(11); i++) {
    int w = sin_s(i * 5200 / s - g_t * 4200, s + 1) * i / Z(11);
    for (int k = 0; k < Z(7); k++) px(x + s + i, fy + k + w, k < Z(7) / 2 ? RGB(0, 2, 3) : RGB(0, 1, 3));
    if (i > Z(3) && i < Z(7)) rect(x + s + i, fy + w + Z(2), 1, Z(3), YELLOW);
  }
}

// ---------------------------------------------------------------------------
// The lander. The body is a picture at 12 angles, the legs are lines so they fold and give.
// ---------------------------------------------------------------------------
void draw_lander(int cx, int cy, int zoom, int32_t ang, int legs, int squash) {
  static const uint8_t ANG[12] = {0, 4, 8, 12, 17, 23, 30, 38, 47, 57, 69, 82};
  int a = labs((long)ang) * 360 / 65536, best = 0;
  bool left = ang < 0;
  for (int i = 1; i < 12; i++) if (abs(ANG[i] - a) < abs(ANG[best] - a)) best = i;
  int32_t q = DEG(ANG[best]) * (left ? -1 : 1), sn = sin_q12(q), cs = cos_q12(q);
  int t = zoom >= 384 ? 2 : 1;
#define PX(u, v) (cx + (int)((((u) * cs - (v) * sn) >> 8) * zoom >> 16))    // Q4 units
#define PY(u, v) (cy + (int)((((u) * sn + (v) * cs) >> 8) * zoom >> 16))
  int foot = 9 * 16 + legs * (FEET - 9) - squash * 8, out = 12 * 16 + legs * 2 + squash * 5;
  for (int pass = 0; pass < 2; pass++) for (int s = -1; s <= 1; s += 2) {
    int hx = PX(s * 8 * 16, 5 * 16), hy = PY(s * 8 * 16, 5 * 16), h2 = PX(s * 10 * 16, 1 * 16), h3 = PY(s * 10 * 16, 1 * 16);
    int fx = PX(s * out, foot), fy = PY(s * out, foot), ix = PX(s * (out - 28), foot), iy = PY(s * (out - 28), foot), ox = PX(s * (out + 28), foot), oy = PY(s * (out + 28), foot);
    col c = pass ? SILVER : BLACK;
    int w = pass ? t : t + 2;
    line(hx, hy, fx, fy, w, c);
    line(h2, h3, fx, fy, w, pass ? RGB(2, 2, 2) : c);
    line(ix, iy, ox, oy, w, pass ? WHITE : c);
  }
  int y = cy + squash * zoom / 1024;
  if (zoom >= 384 && best / 4 < SHIP_ROWS) spr(&s_ship[best / 4], best % 4 * 52, 0, 52, 52, cx, y, zoom / 2, left, 0);
  else spr(&s_ship_s, best % 4 * 26, best / 4 * 26, 26, 26, cx, y, zoom, left, 0);
}

static void flame(int cx, int cy, bool strong) {
  int32_t sn = sin_q12(S.ang), cs = cos_q12(S.ang), zoom = s_zoom;
  int len = (strong ? 26 : 15) * 16 + rnd(5 * 16);
  static const struct { uint8_t w, l; col c[2]; } F[4] = {{74, 16, {RGB(3, 0, 0), RGB(0, 1, 3)}}, {60, 13, {RGB(3, 1, 0), RGB(0, 2, 3)}}, {44, 10, {RGB(3, 3, 0), RGB(1, 3, 3)}}, {24, 7, {WHITE, WHITE}}};
  for (int i = 0; i < 4; i++) {
    int w = F[i].w, l = 11 * 16 + len * F[i].l / 16, b = 11 * 16;
    GPoint p = GPoint(PX(-w, b), PY(-w, b)), r = GPoint(PX(w, b), PY(w, b)), t = GPoint(PX(0, l), PY(0, l));
    GPoint m1 = GPoint(PX(-w * 9 / 10, b + (l - b) / 3), PY(-w * 9 / 10, b + (l - b) / 3)), m2 = GPoint(PX(w * 9 / 10, b + (l - b) / 3), PY(w * 9 / 10, b + (l - b) / 3));
    tri(p, r, m1, F[i].c[strong]); tri(r, m1, m2, F[i].c[strong]); tri(m1, m2, t, F[i].c[strong]);
  }
  // little jets when it turns
}

static void draw_jets(int cx, int cy) {
  static int32_t last;
  int32_t turn = S.ang - last, sn = sin_q12(S.ang), cs = cos_q12(S.ang);
  int zoom = s_zoom;
  last = S.ang;
  if (S.state != ST_FLY || labs((long)turn) < DEG(2) || labs((long)turn) > DEG(40)) return;
  int s = turn > 0 ? -1 : 1;
  for (int i = 0; i < 4; i++) { int u = s * 9 * 16, v = -2 * 16 + i * 20; rect(PX(u, v), PY(u, v), NEAR ? 3 - i / 2 : 1, NEAR ? 3 - i / 2 : 1, i < 2 ? WHITE : CYAN); }
}

static void draw_ship(void) {
  int x = SX(S.x >> 8), y = SY(S.y >> 8);
  if (S.state == ST_LOST && S.why != WHY_FUEL) {   // a bright ball that falls apart
    int t = s_dead_t;
    if (t < 9) { int r = Z(8 + t * 5); ell(x, y, r, r, t < 3 ? WHITE : t & 1 ? YELLOW : AMBER); if (t > 3) ell(x, y, r * (t - 3) / 6, r * (t - 3) / 6, t & 1 ? RED : RGB(1, 0, 0)); }
    else if (t < 20) for (int k = 0; k < 40; k++) { int32_t a = k * 65536 / 40; int r = Z(30 + (t - 9) * 9); px(x + sin_s(a, r), y + cos_s(a, r), AMBER); px(x + sin_s(a, r - 1), y + cos_s(a, r - 1), RED); }
    if (t > 5) {                         // what is left of it
      int g = SY(floor_q8(S.x >> 8)), u = Z(1);
      if (g - y > Z(40)) return;
      ell(x, g + u, Z(15), Z(4), BLACK); ell(x, g + u * 2, Z(12), Z(2), RGB(1, 0, 0));
      for (int k = 0; k < 6; k++) {
        int sx = x + (k * 2 - 5) * Z(5) / 2, h = Z(3 + k * 5 % 7);
        line(sx, g + u, sx + (k & 1 ? h : -h) / 2, g - h, u + 3, BLACK); line(sx, g + u, sx + (k & 1 ? h : -h) / 2, g - h, u + 1, k % 3 ? SILVER : AMBER);
      }
      ell(x + Z(3), g - u, Z(6), Z(4), BLACK); ell(x + Z(3), g - u, Z(5), Z(3), SILVER); ell(x + Z(4), g - u, Z(3), Z(2), RGB(0, 1, 2));
    }
    return;
  }
  if (S.burning) flame(x, y, S.brake_t > BRAKE_REST);
  if (S.inv_t && g_t & 2) return;        // blinks after a knock
  draw_lander(x, y, s_zoom, S.ang, s_legs, S.state == ST_FLY ? 0 : s_squash);
  draw_jets(x, y);
}

static void draw_trail(void) {
  for (int i = 1; i + 1 < s_trail_n; i++) {
    col c = i < 6 ? RGB(0, 3, 2) : i < 13 ? RGB(0, 2, 1) : RGB(0, 1, 1);
    int x0 = SX(s_trail[i].x), y0 = SY(s_trail[i].y), x1 = SX(s_trail[i + 1].x), y1 = SY(s_trail[i + 1].y);
    if (abs(x0 - x1) + abs(y0 - y1) > 60 || y0 < 0 || y0 > H) continue;
    if (i > 20 && i & 1) continue;
    line(x0, y0, x1, y1, i < 4 ? 2 : 1, c);
  }
}

// ---------------------------------------------------------------------------
// Pads
// ---------------------------------------------------------------------------
static void draw_pad(int k) {
  const Pad *p = &S.pad[k];
  const PadDef *d = &S.m->pad[k];
  int x = SX(p->x >> 8), y = SY(p->y >> 8), hw = Z(d->w) / 2, gy = SY(floor_q8(p->x >> 8));
  if (x < -hw - 120 || x > W + hw + 120 || y > H + 60) return;
  bool target = k == s_aim || (G.classic && S.state == ST_FLY);
  bool near_ = labs((long)(p->x - S.x)) < 90 * ONE && p->y > S.y && p->y - S.y < 170 * ONE && S.state == ST_FLY;
  col c = near_ && target ? (speed_ok(k) ? GREEN : RED) : target ? (g_t & 8 ? YELLOW : AMBER) : RGB(0, 1, 2);
  if (S.on_pad == k) c = GREEN;
  int dx = cos_q12(p->ang) * hw / 4096, dy = sin_q12(p->ang) * hw / 4096, t = NEAR ? 3 : 2;

  if (d->move == MV_SHIP) {
    if (s_carrier.data) spr(&s_carrier, 0, 0, 176, 60, x, y + Z(7), s_zoom / 2, p->vx < 0, 0);
    int back = p->vx < 0 ? 1 : -1, fl = Z(6) + rnd(Z(6));
    for (int i = 0; i < Z(4); i++) hline(back > 0 ? x + Z(43) : x - Z(43) - fl + i, back > 0 ? x + Z(43) + fl - i : x - Z(43), y + Z(4) + i, i < Z(1) ? CYAN : RGB(0, 1, 3));
  } else if (d->move == MV_WHEEL) {
    int cx = SX(d->x * 256), cy = SY((S.m->h - d->y) * 256), r = Z(d->amp);
    line(cx, cy, cx - Z(16), gy, t + 2, BLACK); line(cx, cy, cx + Z(16), gy, t + 2, BLACK);
    line(cx, cy, cx - Z(16), gy, t, GREY); line(cx, cy, cx + Z(16), gy, t, GREY);
    int32_t a = (S.t % (d->period * RATE)) * 65536 / (d->period * RATE);
    for (int i = 0; i < 48; i++) { int32_t q = a + i * 65536 / 48; int px_ = cx + sin_s(q, r), py = cy - cos_s(q, r); line(px_, py, cx + sin_s(q + 1366, r), cy - cos_s(q + 1366, r), t + 1, RGB(1, 1, 2)); if (i % 4 == 0) rect(px_ - t, py - t, t * 2, t * 2, (i / 4 + g_t / 4) % 3 ? RGB(1, 0, 2) : RGB(3, 1, 3)); }
    for (int i = 0; i < 4; i++) { int32_t q = a + i * 16384; line(cx, cy, cx + sin_s(q, r), cy - cos_s(q, r), t, i ? GREY : SILVER); }
    ell(cx, cy, Z(6), Z(6), BLACK); ell(cx, cy, Z(5), Z(5), RGB(1, 1, 3)); ell(cx, cy, Z(2), Z(2), YELLOW);
    int32_t q = a + 32768; ell(cx + sin_s(q, r), cy - cos_s(q, r), Z(7), Z(7), BLACK); ell(cx + sin_s(q, r), cy - cos_s(q, r), Z(6), Z(6), RGB(2, 1, 0));  // counterweight
  } else if (d->move == MV_ROCK) {
    tri(GPoint(x, y), GPoint(x - Z(9), gy), GPoint(x + Z(9), gy), BLACK);
    tri(GPoint(x, y + Z(3)), GPoint(x - Z(7), gy), GPoint(x + Z(7), gy), GREY);
    tri(GPoint(x, y + Z(3)), GPoint(x - Z(7), gy), GPoint(x, gy), SILVER);
  } else {
    for (int s = -1; s <= 1; s++) { line(x + s * (hw - Z(5)), y, x + s * (hw - Z(3)), gy, t + 1, BLACK); line(x + s * (hw - Z(5)), y, x + s * (hw - Z(3)), gy, t - 1, SILVER); }
  }
  // the deck: dark rim, steel, stripes, a line of light on top
  int th = Z(3);
  line(x - dx, y - dy + th / 2 + 1, x + dx, y + dy + th / 2 + 1, th + 2, BLACK);
  line(x - dx, y - dy + th / 2 + 1, x + dx, y + dy + th / 2 + 1, th, RGB(2, 2, 2));
  for (int i = -3; i <= 3; i++) line(x + dx * i / 4 - 1, y + dy * i / 4 + th / 2 + 1, x + dx * i / 4 + 1, y + dy * i / 4 + th / 2 + 1, th - 1 > 0 ? th - 1 : 1, i & 1 ? YELLOW : RGB(0, 0, 1));
  line(x - dx, y - dy, x + dx, y + dy, NEAR ? 2 : 1, c);
  int mx = Z(5); line(x - mx * dx / (hw + 1), y - mx * dy / (hw + 1), x + mx * dx / (hw + 1), y + mx * dy / (hw + 1), NEAR ? 3 : 2, WHITE);  // the middle
  for (int s = -1; s <= 1; s += 2) {
    int lx = x + s * dx, ly = y + s * dy;
    rect(lx - t / 2 - 1, ly - t - 1, t + 2, t + 2, BLACK); rect(lx - t / 2, ly - t, t, t, target && g_t & 4 ? WHITE : c);
    if (target && S.state == ST_FLY) beam(lx, ly - Z(34), ly - t, Z(2), 11, c);
  }
  if (G.classic && d->n && G.mode != MO_WIN) {
    char b[4] = {'X', '0' + d->n, 0};
    label(b, x + 1, gy + 5, 2, WHITE, c);
  }
}

static void draw_buildings(int k) {
  const Pad *p = &S.pad[k];
  const PadDef *d = &S.m->pad[k];
  if (d->move == MV_SHIP || d->move == MV_WHEEL) return;
  int x = p->x >> 8, g = SY(floor_q8(p->x >> 8)) + 1, half = d->w * 128;
  if (SX(x) < -160 || SX(x) > W + 160) return;
  if (d->kind == PK_GOAL) {
    int bx = SX(x - half - 24 * 256), rx = SX(x + half + 14 * 256);
    thing(0, 24, 32, 22, bx, g, s_zoom, false);
    thing(32, 24, 14, 22, rx, g, s_zoom, false);
    lamp(bx, g - Z(19), RED, 0);
    lamp(bx - Z(14), g - Z(6), GREEN, 11);
    lamp(rx + Z(4), g - Z(17), RED, 17);
    if (G.home_t) for (int i = 0; i < G.home_n; i++) {   // those who came home walk to the dome
      int t = G.home_t - i * 14, go = clamp(t * 2 / 3, 0, 99);
      if (t < 0) continue;
      int32_t mx = x - half + 6 * 256 - go * 256;
      if (mx < x - half - 23 * 256) continue;
      draw_man(SX(mx), (mx > x - half ? SY(p->y >> 8) : g) - (t / 3 & 1 ? Z(1) : 0), s_zoom, 1 + (t / 3 & 1), true, true);
    }
  } else if (d->kind == PK_FUEL) {
    int tx = SX(x + half + 9 * 256);
    thing(46, 24, 14, 22, tx, g, s_zoom, false);
    lamp(tx, g - Z(21), AMBER, 0);
    if (S.on_pad == k && S.fuel < S.fuel_max) {  // the hose
      int sx = SX(S.x >> 8) + Z(9), sy = SY(S.y >> 8) + Z(4);
      for (int i = 0; i <= 12; i++) { int hx = tx - Z(4) + (sx - tx + Z(4)) * i / 12, hy = g - Z(8) + (sy - g + Z(8)) * i / 12 + i * (12 - i) * Z(1) / 6; rect(hx - 1, hy - 1, 3, 3, (i + g_t / 2) % 4 ? RGB(2, 1, 0) : YELLOW); }
    }
  } else if (d->kind == PK_RESCUE) {
    int n = p->waiting;
    if (!n) return;
    bool here = S.on_pad == k && S.state == ST_LANDED;
    int t = here ? S.land_t % RATE : 0;
    for (int i = 0; i < n; i++) {
      int32_t mx = x + half + (7 + i * 8) * 256;
      if (here && !i) {                  // the first one runs and jumps in
        int32_t to = S.x >> 8;
        mx += (to - mx) * t / RATE;
        int hop = t > RATE * 3 / 5 ? (t - RATE * 3 / 5) * 14 / RATE + 6 : mx < x + half ? 6 : 0;
        draw_man(SX(mx), g - Z(hop) - (t / 5 & 1) * Z(1), s_zoom, t > RATE * 3 / 5 ? 3 : 1 + (t / 5 & 1), true, true);
      } else {
        int jump = (g_t + i * 9) % 26;
        draw_man(SX(mx), g - (jump < 8 ? Z(jump * (8 - jump)) / 4 : 0), s_zoom, jump < 8 ? 3 : g_t / 6 & 1 ? 4 : 0, true, true);
      }
    }
    if (!here && g_t & 16) label("SOS", SX(x), SY(p->y >> 8) - Z(NEAR ? 22 : 28), 2, WHITE, YELLOW);
  }
}

// After a good landing the pilot hops out and plants a flag.
static void draw_pilot(void) {
  if (S.state != ST_WON || G.mode == MO_TITLE) return;
  int t = G.t - 14;
  if (t < 0) return;
  const Pad *p = &S.pad[S.on_pad];
  const PadDef *d = &S.m->pad[S.on_pad];
  bool moves = d->move != MV_FIX;
  int32_t from = S.x >> 8, side = 1, to = (p->x >> 8) + d->w * 128 + 9 * 256, foot = p->y >> 8, down = floor_q8(to);
  if (moves) { side = S.x > p->x ? -1 : 1; to = (p->x >> 8) + side * (d->w * 128 - 6 * 256); down = foot + (int32_t)(sin_q12(p->ang) * side * (d->w / 2 - 6) / 16); }
  if (d->kind == PK_SCORE) { side = S.x > p->x ? -1 : 1; to = (p->x >> 8) + side * (d->w * 128 - 5 * 256); down = foot; }
  int32_t x, y;
  int pose;
  bool flip = side < 0;
  if (t < 34) {                          // three slow hops
    x = from + side * 8 * 256 + (to - from - side * 8 * 256) * t / 34;
    int h = t % 12, hop = h * (12 - h) / 5;
    y = foot + (down - foot) * clamp(t - 12, 0, 22) / 22 - hop * 256 - (t < 8 ? (8 - t) * 128 : 0);
    pose = hop > 4 ? 3 : 1 + (t / 4 & 1);
  } else {
    x = to; y = down;
    int j = (t - 34) % 40;
    if (t > 56 && j < 10) { y -= j * (10 - j) * 64; pose = 3; } else pose = t > 56 && j < 28 ? (j / 5 & 1 ? 4 : 0) : 0;
    flag(SX(x + side * 6 * 256), SY(down) + 1, clamp(t - 36, 0, 16));
  }
  draw_man(SX(x), SY(y) + 1, s_zoom, pose, false, flip);
}

// ---------------------------------------------------------------------------
// Cargo, geysers, meteors, weather
// ---------------------------------------------------------------------------
static void draw_cargo(void) {
  if (!S.cargo) return;
  int gx = S.m->depot, x = SX(gx * 256), y = SY(floor_q8(gx * 256));
  if (!S.delivered && x > -60 && x < W + 60) {  // where it has to go
    int w = Z(20);
    col c = S.hooked ? (g_t & 8 ? YELLOW : WHITE) : RGB(1, 2, 2);
    for (int i = -w; i < w; i += 6) line(x + i, y + 3, x + i + 3, y + 1, 2, c);
    beam(x - w, y - Z(30), y, 2, 10, c); beam(x + w, y - Z(30), y, 2, 10, c);
    int b = y - Z(18) + (g_t / 4 & 3);
    tri(GPoint(x - 7, b - 7), GPoint(x + 7, b - 7), GPoint(x, b + 1), c);
  }
  int cx = SX(S.cx >> 8), cy = SY(S.cy >> 8), sx = SX(S.x >> 8), sy = SY((S.y >> 8) + 8 * 256);
  if (S.hooked) {                        // slack cable hangs through
    int32_t dx = (S.cx - S.x) >> 8, dy = (S.cy - S.y) >> 8, l = world_root(dx * dx + dy * dy);
    int sag = clamp((CABLE * 256 - l) / 256, 0, 20), ox = sx, oy = sy;
    for (int i = 1; i <= 8; i++) {
      int nx = sx + (cx - sx) * i / 8 + Z(sag) * i * (8 - i) / 32, ny = sy + (cy - Z(3) - sy) * i / 8;
      line(ox, oy, nx, ny, 1, i & 1 ? WHITE : SILVER);
      ox = nx; oy = ny;
    }
  } else if (!S.delivered && S.state == ST_FLY && abs(cx - sx) < 90) {
    line(sx, sy, sx, sy + Z(14), 1, SILVER); rect(sx - 1, sy + Z(14), 3, 3, YELLOW);   // the hook looks for it
  }
  if (S.state == ST_FLY || S.hooked || cx > -30) thing(50, 0, 10, 10, cx, cy + Z(7), s_zoom, false);
  if (!S.hooked && !S.delivered && cx > -20 && cx < W + 20) { int b = cy - Z(16) + (g_t / 4 & 3); tri(GPoint(cx - 7, b - 7), GPoint(cx + 7, b - 7), GPoint(cx, b + 1), g_t & 8 ? YELLOW : AMBER); }
}

static void draw_geysers(void) {
  for (int i = 0; i < 3; i++) {
    if (!S.m->geyser[i]) continue;
    int32_t gx = S.m->geyser[i] * 256;
    int x = SX(gx), y = SY(floor_q8(gx)), p = geyser_power(i);
    if (x < -40 || x > W + 40) continue;
    if (p > 0) {
      int h = Z(GEYSER_H) * p / 100;
      for (int k = 0; k < h; k++) {      // a white column with blue edges, wider at the top
        int w = Z(5) + k * Z(7) / Z(GEYSER_H) + ((k - g_t * 9) & 15) / 6, yy = y - k;
        if (k > h * 3 / 4) { hdither(x - w, x + w, yy, k & 2 ? WHITE : RGB(1, 3, 3)); continue; }
        hdither(x - w - 2, x + w + 2, yy, RGB(0, 2, 3));
        hline(x - w, x + w, yy, RGB(1, 3, 3));
        hline(x - w * 2 / 3, x + w / 2, yy, WHITE);
        if (((k - g_t * 9) & 15) < 3) hline(x - w / 2, x, yy, CYAN);
      }
    } else if (p < 0) beam(x, y - Z(30), y, Z(4), -p / 9, CYAN);
    ell(x, y + 1, Z(8), Z(3), BLACK); ell(x, y, Z(7), Z(2), p ? CYAN : RGB(0, 1, 2)); ell(x, y, Z(4), Z(1), p ? WHITE : BLACK);
  }
}

static void draw_meteors(void) {
  for (int i = 0; i < MAX_METEORS; i++) {
    const Meteor *m = &S.met[i];
    if (!m->on) continue;
    int x = SX(m->x >> 8), y = SY(m->y >> 8), tx = m->vx * 14 / m->vy;
    if (y < 34) {                        // not in sight yet: warn at the top
      int wx = clamp(x + (34 - y) * m->vx / m->vy, 14, W - 14);
      int wy = ROUND ? 70 : 36;
      if (g_t & 4) { tri(GPoint(wx - 7, wy), GPoint(wx + 7, wy), GPoint(wx, wy + 11), RED); rect(wx - 1, wy + 2, 2, 5, WHITE); }
      continue;
    }
    for (int k = 5; k > 0; k--) ell(x - tx * k * s_zoom / 512, y - 14 * k * s_zoom / 512, Z(6 - k), Z(6 - k), k > 3 ? RGB(2, 0, 0) : k > 1 ? RGB(3, 1, 0) : RGB(3, 2, 0));
    thing(48, 11, 12, 12, x, y + Z(6), s_zoom, i & 1);
  }
}

static void draw_weather(void) {
  int gust = labs((long)S.wind) * 225 / 4096;
  if (s_place == PL_MARS && S.m->gust > 7) haze(clamp(gust / 3 + 1, 1, 6), -s_wind_x / 8, RGB(3, 1, 0));
  int n = S.m->wind || S.m->gust ? 16 : s_place == PL_ICE ? 14 : s_place == PL_CAVE || s_place == PL_ROCK ? 9 : 0;
  for (int i = 0; i < n; i++) {
    uint32_t r = mix(i + 60);
    int deep = 2 + i % 3, sp = 1 + i % 3;
    int x = ((int)(r & 0xFFF) + s_wind_x * sp / 16 - (s_cx >> 8) * s_zoom / 256 / deep) % (W + 20), y = ((int)(r >> 12 & 0xFFF) + (s_place == PL_ICE ? g_t * sp / 2 : s_place == PL_CAVE ? -g_t * sp / 4 : 0) + sin_s(g_t * 300 + r, 5) - (s_cy >> 8) * s_zoom / 256 / deep) % H;
    if (x < 0) x += W + 20;
    if (y < 0) y += H;
    int len = clamp(gust * sp / 3, 0, 22);
    if (len > 2) { hline(x - 10, x - 10 + len, y, L.mote); if (sp > 2) hline(x - 10 + len / 3, x - 10 + len, y + 1, L.mote); }
    else if (s_place == PL_CAVE) { if ((g_t + i * 7) & 24) { px(x, y, L.mote); if (sp > 1) { px(x + 1, y, RGB(0, 1, 1)); px(x - 1, y, RGB(0, 1, 1)); px(x, y - 1, RGB(0, 1, 1)); px(x, y + 1, RGB(0, 1, 1)); } } }
    else rect(x, y, sp > 2 ? 2 : 1, sp > 2 ? 2 : 1, L.mote);
  }
}

// ---------------------------------------------------------------------------
void draw_goal_arrow(void) {
  int32_t gx, gy;
  if (S.state != ST_FLY || !goal_pos(&gx, &gy)) return;
  int x = SX(gx >> 8), y = SY(gy >> 8);
  if (x > 12 && x < W - 12 && y > 24 && y < H - 6 && (!ROUND || (x - CX) * (x - CX) + (y - H / 2) * (y - H / 2) < 115 * 115)) return;
  int dx = x - CX, dy = y - H / 2, l = isqrt(dx * dx / 16 + dy * dy / 16) * 4 + 1, r = ROUND ? H / 2 - 18 : 0;
  int ax, ay;
  if (ROUND) { ax = CX + dx * r / l; ay = H / 2 + dy * r / l; }
  else { ax = clamp(x, 14, W - 14); ay = clamp(y, 62, H - 14); }
  int32_t a = atan2_lookup(dy, dx);
  int b = 9 + (g_t / 4 & 1);
#define PT(o, k) GPoint(ax + cos_s(a + (o), k), ay + sin_s(a + (o), k))
  tri(PT(0, b + 4), PT(0x6000, b + 3), PT(-0x6000, b + 3), BLACK);
  tri(PT(0, b), PT(0x6000, b - 1), PT(-0x6000, b - 1), g_t & 8 ? YELLOW : AMBER);
}

void view_world(void) {
  if (!S.m) return;
  int32_t keep_x = s_cx, keep_y = s_cy;
  if (s_shake) { s_cx += (rnd(s_shake + 1) - s_shake / 2) * 160; s_cy += (rnd(s_shake + 1) - s_shake / 2) * 160; }
  int ww = (S.nodes - 1) * STEP;
  draw_sky(clamp((s_cx >> 8) * 16 / ww, 0, 16));
  draw_stars();
  draw_ground();
  for (int k = 0; k < S.n_pads; k++) draw_buildings(k);
  draw_geysers();
  for (int k = 0; k < S.n_pads; k++) draw_pad(k);
  draw_trail();
  draw_cargo();
  draw_parts(false);
  draw_ship();
  draw_pilot();
  draw_meteors();
  draw_parts(true);
  draw_weather();
  if (s_dead_t == 1 || s_dead_t == 2) fade_white(12 - s_dead_t * 4);
  s_cx = keep_x; s_cy = keep_y;
}
