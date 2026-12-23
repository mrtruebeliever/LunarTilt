#include "game.h"

// Instruments, title, map, options, results.
static const char *const PLACES[N_PLACES] = {"MOON", "MARS", "ICE MOON", "ASTEROID", "CAVES"};

static void tick_mark(int x, int y, bool ok) {
  col c = ok ? GREEN : RGB(2, 0, 0);
  for (int pass = 0; pass < 2; pass++) {
    int w = pass ? 3 : 6;
    col k = pass ? c : BLACK;
    if (ok) { line(x - 5, y, x - 1, y + 4, w, k); line(x - 1, y + 4, x + 6, y - 5, w, k); }
    else { line(x - 4, y - 4, x + 4, y + 4, w, k); line(x - 4, y + 4, x + 4, y - 4, w, k); }
  }
}

static void big_star(int x, int y, int r, bool on) {
  star5(x, y, r + 3, 0, BLACK);
  star5(x, y, r, 0, on ? AMBER : RGB(1, 1, 1));
  star5(x, y - 1, r * 6 / 10, 0, on ? YELLOW : RGB(0, 0, 1));
  if (on && r > 7) rect(x - r / 4, y - r / 3, r / 6 + 1, r / 6 + 1, WHITE);
}

static void small_stars(int cx, int y, int n, int r) { for (int i = 0; i < 3; i++) big_star(cx + (i - 1) * (r * 2 + 3), y, r, i < n); }

static void arrow_icon(int x, int y, int dir, col c) {   // 0 up 1 right 2 down 3 left, 9 px
  for (int pass = 0; pass < 2; pass++) {
    int r = pass ? 5 : 7;
    col k = pass ? c : BLACK;
    switch (dir) {
      case 0: tri(GPoint(x - r, y + r / 2 + 1), GPoint(x + r, y + r / 2 + 1), GPoint(x, y - r), k); break;
      case 1: tri(GPoint(x - r / 2 - 1, y - r), GPoint(x - r / 2 - 1, y + r), GPoint(x + r, y), k); break;
      case 2: tri(GPoint(x - r, y - r / 2 - 1), GPoint(x + r, y - r / 2 - 1), GPoint(x, y + r), k); break;
      default: tri(GPoint(x + r / 2 + 1, y - r), GPoint(x + r / 2 + 1, y + r), GPoint(x - r, y), k); break;
    }
  }
}

// ---------------------------------------------------------------------------
// Instruments: fuel, hull, height, speed down, speed sideways
// ---------------------------------------------------------------------------
static void draw_hud(void) {
  char b[12];
  int part = S.fuel_max ? (int)((int64_t)S.fuel * 100 / S.fuel_max) : 0;
  bool low = part < 17;
  col c = part > 45 ? GREEN : low ? RED : YELLOW;
  int y = ROUND ? 32 : 13;
  if (ROUND) {                           // the fuel runs along the edge
    darken(0, 54);
    for (int i = 0; i < 27; i++) {
      int32_t a = DEG(-52) + DEG(104) * i / 26;
      int x0 = CX + sin_s(a, 121), y0 = H / 2 - cos_s(a, 121);
      bool on = i * 100 < part * 27 && !(low && g_t & 8);
      ell(x0, y0, 4, 4, BLACK); ell(x0, y0, 3, 3, on ? c : RGB(1, 1, 1));
      if (on) px(x0 - 1, y0 - 1, WHITE);
    }
  } else {
    darken(0, 31);
    for (int i = 0; i < 24; i++) {
      bool on = i * 100 < part * 24 && !(low && g_t & 8);
      rect(20 + i * 5, 3, 4, 6, on ? c : RGB(1, 1, 1));
      if (on) hline(20 + i * 5, 23 + i * 5, 3, WHITE);
    }
    tri(GPoint(11, 1), GPoint(7, 6), GPoint(15, 6), low ? RED : CYAN); ell(11, 6, 4, 3, low ? RED : CYAN);  // a drop
  }
  int hull = S.easy ? 5 : 3, hx = ROUND ? CX - hull * 5 + 1 : 194 - hull * 10, hy = ROUND ? 21 : 3;
  for (int i = 0; i < hull; i++) {       // little shields
    col k = i < S.hull ? (S.hull == 1 && g_t & 8 ? RED : CYAN) : RGB(1, 1, 1);
    rect(hx + i * 10, hy, 7, 4, k); tri(GPoint(hx + i * 10, hy + 4), GPoint(hx + i * 10 + 6, hy + 4), GPoint(hx + i * 10 + 3, hy + 7), k);
    if (i < S.hull) rect(hx + i * 10 + 1, hy + 1, 2, 2, WHITE);
  }
  for (int i = 0; i < S.people; i++) {   // who is still out there, on board, home
    int x = ROUND ? CX - 80 + i * 16 : 12 + i * 16, yy = ROUND ? 72 : 48;
    if (i >= S.saved + S.aboard) draw_man_shape(x, yy, GREY);
    else draw_man(x, yy, 256, 0, true, false);
    if (i < S.saved) tick_mark(x + 2, yy + 3, true);
  }
  int k = goal_pad();
  int32_t pvx = k >= 0 ? S.pad[k].vx : 0, pvy = k >= 0 ? S.pad[k].vy : 0;
  bool near_ = k >= 0 && labs((long)(S.pad[k].x - S.x)) < 90 * ONE;
  int32_t vy = S.vy - (near_ ? pvy : 0), vx = S.vx - (near_ ? pvx : 0);
  int x0 = ROUND ? CX - 86 : 6;
  int h = (floor_q8(S.x >> 8) - (S.y >> 8)) / 256 - FEET;
  if (near_ && S.pad[k].y > S.y && labs((long)(S.pad[k].x - S.x)) < (S.m->pad[k].w / 2 + 8) * ONE) h = (S.pad[k].y - S.y) / ONE - FEET;
  rect(x0, y + 12, 11, 2, SILVER); arrow_icon(x0 + 5, y + 5, 2, SILVER);
  snprintf(b, sizeof(b), "%d", clamp(h, 0, 999));
  dots(b, x0 + 15, y, 2, WHITE);
  int v = (int)(vy * RATE / ONE) / 2, u = (int)(vx * RATE / ONE) / 2;
  col cv = vy <= S.limit_v ? GREEN : RED, cu = labs((long)vx) <= S.limit_h ? GREEN : RED;
  arrow_icon(x0 + 71, y + 7, v < 0 ? 0 : 2, cv);
  snprintf(b, sizeof(b), "%d", abs(v)); dots(b, x0 + 82, y, 2, cv);
  arrow_icon(x0 + 129, y + 7, u < 0 ? 3 : 1, cu);
  snprintf(b, sizeof(b), "%d", abs(u)); dots(b, x0 + 141, y, 2, cu);
}

// Around the ship: which way it moves, and whether that is slow and straight enough.
static void draw_cue(void) {
  if (S.state == ST_LANDED) {            // on a pad halfway: what now?
    const PadDef *d = &S.m->pad[S.on_pad];
    bool busy = d->kind == PK_RESCUE ? S.pad[S.on_pad].waiting > 0 : d->kind == PK_FUEL && S.fuel < S.fuel_max;
    if (busy || g_t & 8) label(busy ? d->kind == PK_FUEL ? "FILLING UP" : "WAIT..." : "TAKE OFF!", CX, ROUND ? H - 34 : H - 22, 2, WHITE, busy ? CYAN : YELLOW);
    return;
  }
  if (S.state != ST_FLY) return;
  int k = goal_pad();
  if (k < 0 || labs((long)(S.pad[k].x - S.x)) > 90 * ONE || S.pad[k].y - S.y > 100 * ONE || S.pad[k].y < S.y) return;
  bool ok = speed_ok(k);
  int y = ROUND ? H - 34 : H - 22;
  const char *s = ok ? "OK" : S.vy - S.pad[k].vy > S.limit_v ? "SLOW DOWN" : labs((long)(S.vx - S.pad[k].vx)) > S.limit_h ? "STOP DRIFT" : "STRAIGHTEN";
  if (ok || g_t & 8) label(s, CX, y, 2, ok ? WHITE : YELLOW, ok ? GREEN : RED);
}

static void draw_intro(void) {
  char b[24];
  if (G.t < SEC(1.3) || G.classic) {
    int y = ROUND ? 62 : 38;
    if (G.classic) { snprintf(b, sizeof(b), "ROUND %d", G.round + 1); label(b, CX, y, 3, WHITE, CYAN); if (!G.round) label_lines(S.m->hint, CX, y + 34, 2, YELLOW, AMBER); return; }
    snprintf(b, sizeof(b), "MISSION %d", G.mission + 1);
    label(b, CX, y, 2, WHITE, SILVER);
    label(S.m->name, CX, y + 22, 2, CYAN, RGB(0, 2, 3));
    label_lines(S.m->hint, CX, y + 50, 2, YELLOW, AMBER);
  } else if (G.t < SEC(2)) label(G.t & 4 ? "GO!" : "", CX, ROUND ? 72 : 48, 4, WHITE, GREEN);
}

static bool draw_help(void) {            // the first two missions explain the controls
  if (G.classic || G.mission > 1 || g_save.seen > 2 || S.state != ST_FLY || G.hint_t > SEC(9)) return false;
  if (G.hint_t > SEC(3.5) && (floor_q8(S.x >> 8) - (S.y >> 8)) / 256 < 60) return false;
  int y = ROUND ? H - 72 : H - 54, w = sin_s(g_t * 1500, 5);
  if (G.hint_t < SEC(3.5)) {
    if (g_save.buttons) label("UP/DOWN: TURN", CX, y, 2, WHITE, CYAN);
    else {
      label("TILT: TURN", CX + 14, y, 2, WHITE, CYAN);
      int x = CX - 66;
      line(x - 9, y + 7 + w, x + 9, y + 7 - w, 13, BLACK); line(x - 8, y + 7 + w, x + 8, y + 7 - w, 9, SILVER); line(x - 5, y + 7 + w * 2 / 3, x + 5, y + 7 - w * 2 / 3, 5, RGB(0, 1, 2));
    }
  } else { label("HOLD SELECT", CX - 6, y, 2, WHITE, YELLOW); label("ENGINE", CX - 6, y + 20, 2, WHITE, YELLOW); arrow_icon(W - 12 - (g_t / 4 & 3), H / 2, 1, YELLOW); }
  return true;
}

static int pop(int t) { return t <= 0 ? 0 : t < 4 ? t * 6 : t < 8 ? 24 - (t - 4) * 2 : 16; }  // 0..24, rests at 16

static void draw_win(void) {
  int t = G.t - SEC(0.9), y = ROUND ? 62 : 40;
  char b[24];
  if (t < 0) return;
  if (G.classic) {
    snprintf(b, sizeof(b), "+%ld", (long)G.gain);
    label(b, CX, y - 6, 4, YELLOW, AMBER);
    if (t > 12) { snprintf(b, sizeof(b), "%s%s", G.soft ? "SOFT " : "", G.exact ? "CENTER" : ""); if (b[0]) label(b, CX, y + 30, 2, WHITE, GREEN); }
    if (t > 24) { snprintf(b, sizeof(b), "SCORE %ld", (long)G.score); label(b, CX, y + 54, 2, WHITE, CYAN); }
    if (t > SEC(1.8) && g_t & 16) label("SELECT: NEXT", CX, ROUND ? H - 34 : H - 20, 2, WHITE, YELLOW);
    return;
  }
  for (int i = 0; i < 3; i++) {
    int s = pop(t - i * 9);
    int x = CX + (i - 1) * 48, yy = y + 12 - (i == 1 ? 7 : 0);
    big_star(x, yy, i < G.stars ? 20 * (s ? s : 1) / 16 : 16, i < G.stars && s);
  }
  static const char *const N[3] = {"SOFT", "CENTER", "FUEL"};
  bool ok[3] = {G.soft, G.exact, G.thrifty};
  if (t > 30) for (int i = 0; i < 3; i++) {
    int x = CX + (i - 1) * 60;
    tick_mark(x, y + 48, ok[i]);
    label(N[i], x, y + 60, 1, WHITE, WHITE);
  }
  if (t > SEC(1.8) && g_t & 16) label(G.mission + 1 < N_MISSIONS ? "SELECT: NEXT" : "YOU DID IT!", CX, ROUND ? H - 34 : H - 20, 2, WHITE, YELLOW);
}

static void draw_lost(void) {
  if (G.t < 8) return;
  const char *s = S.why == WHY_FUEL ? "NO FUEL" : S.why == WHY_METEOR ? "HIT!" : "CRASH!";
  int y = ROUND ? 74 : 52;
  int d = G.t < 14 ? (14 - G.t) * 6 : 0;
  label(s, CX, y - d, 4, YELLOW, RED);
  if (G.classic) {
    char b[24];
    int left = S.fuel - lost_fuel();
    if (left > 0) snprintf(b, sizeof(b), "-%d FUEL", lost_fuel()); else snprintf(b, sizeof(b), "TANK EMPTY");
    label(b, CX, y + 40, 2, WHITE, AMBER);
  }
  if (G.t > 14 && g_t & 16) label(G.classic ? "SELECT: NEXT" : "SELECT: AGAIN", CX, ROUND ? H - 44 : H - 24, 2, WHITE, GREEN);
}

static void draw_over(void) {
  char b[24];
  darken(0, H);
  int y = H / 2 - 74;
  label("GAME OVER", CX, y, 3, WHITE, CYAN);
  snprintf(b, sizeof(b), "%ld", (long)G.score);
  label(b, CX, y + 42, dots_width(b, 5) > 176 ? 4 : 5, YELLOW, AMBER);
  if (G.new_high) { if (g_t & 8) label("NEW RECORD!", CX, y + 92, 2, WHITE, GREEN); }
  else { snprintf(b, sizeof(b), "BEST %ld", (long)g_save.high[g_save.easy]); label(b, CX, y + 92, 2, WHITE, SILVER); }
  if (G.t > SEC(1)) label("SELECT: AGAIN", CX, y + 128, 2, WHITE, YELLOW);
}

// ---------------------------------------------------------------------------
// Title and options
// ---------------------------------------------------------------------------
#define ROW_H 27
static int row_y0(void) { return G.mode == MO_TITLE ? H * 53 / 100 : H / 2 - N_OPTIONS * ROW_H / 2 + 10; }
int ui_row_at(int y) {
  int r = (y - row_y0() + 5) / ROW_H;
  return y < row_y0() - 5 || r >= (G.mode == MO_TITLE ? N_TITLE : N_OPTIONS) ? -1 : r;
}

static void bar(int y, bool sel) {
  if (!sel) return;
  int w = ROUND ? 196 : 178;
  shadow(CX - w / 2, CX + w / 2, y - 5, ROW_H - 3);
  for (int s = -1; s <= 1; s += 2) { rect(s < 0 ? CX - w / 2 : CX + w / 2 - 2, y - 5, 3, ROW_H - 3, CYAN); hline(CX - w / 2, CX + w / 2, s < 0 ? y - 5 : y + ROW_H - 9, RGB(0, 2, 3)); }
}

static void draw_title(void) {
  static const char *const ROWS[N_TITLE] = {"MISSIONS", "ENDLESS", "OPTIONS"};
  int y = (ROUND ? 24 : 5) + sin_s(g_t * 500, 2);
  spr(&g_logo, 0, 0, g_logo.w, g_logo.h, CX, y + g_logo.h / 2, 256, false, 0);
  if (G.t % 90 < 14) { int x = CX - 70 + (G.t % 90) * 11; for (int i = 0; i < 9; i++) { px(x + i - 4, y + 16, WHITE); px(x, y + 16 + i - 4, WHITE); } }  // a glint
  for (int i = 0; i < N_TITLE; i++) {
    int yy = row_y0() + i * ROW_H;
    bar(yy, i == G.row);
    label(ROWS[i], CX, yy, 2, i == G.row ? WHITE : SILVER, i == G.row ? YELLOW : GREY);
  }
  char b[20];
  int yy = row_y0() + N_TITLE * ROW_H + 1;
  if (G.row == 1) snprintf(b, sizeof(b), "BEST %ld", (long)g_save.high[g_save.easy]);
  else snprintf(b, sizeof(b), "%d/60", star_sum());
  label(b, CX + (G.row == 1 ? 0 : 9), yy - 2, ROUND ? 2 : 2, YELLOW, AMBER);
  if (G.row != 1) big_star(CX + 9 - dots_width(b, 2) / 2 - 13, yy + 5, 8, true);
}

static void draw_options(void) {
  static const char *const VOL[] = {"SOUND: OFF", "SOUND: 1", "SOUND: 2", "SOUND: 3"};
  static const char *const TILT[] = {"TILT: SOFT", "TILT: NORMAL", "TILT: STRONG"};
  const char *t[N_OPTIONS] = {g_save.easy ? "MODE: EASY" : "MODE: NORMAL", g_save.buttons ? "TURN: BUTTONS" : "TURN: TILT", TILT[g_save.tilt % 3], VOL[g_volume & 3], g_vibes ? "BUZZ: ON" : "BUZZ: OFF"};
  darken(0, H);
  label("OPTIONS", CX, row_y0() - (ROUND ? 34 : 38), 3, WHITE, CYAN);
  for (int i = 0; i < N_OPTIONS; i++) {
    int y = row_y0() + i * ROW_H;
    bar(y, i == G.row);
    label(t[i], CX, y, 2, i == G.row ? WHITE : SILVER, i == G.row ? YELLOW : GREY);
  }
}

// ---------------------------------------------------------------------------
// The map: four missions on every world
// ---------------------------------------------------------------------------
int ui_node_x(int i) { return CX + (i * 2 - 3) * 24 + 4; }
static int node_y(int i) { return H * 60 / 100 + (i & 1 ? -13 : 9); }

static void draw_map(void) {
  static int ship_x, ship_y, shown = -1;
  char b[24];
  int place = G.mission / 4, me = G.mission % 4;
  draw_sky(8);
  shadow(0, W, H * 72 / 100, H);
  label(PLACES[place], CX, ROUND ? 26 : 10, 3, WHITE, CYAN);
  snprintf(b, sizeof(b), "%d/60", star_sum());
  label(b, CX + 9, ROUND ? 56 : 40, 2, YELLOW, AMBER);
  big_star(CX + 9 - dots_width(b, 2) / 2 - 13, ROUND ? 62 : 46, 8, true);
  for (int i = 0; i < 3; i++) for (int k = 1; k < 6; k++) {
    int x = ui_node_x(i) + (ui_node_x(i + 1) - ui_node_x(i)) * k / 6, y = node_y(i) + (node_y(i + 1) - node_y(i)) * k / 6;
    rect(x - 2, y - 2, 4, 4, BLACK); rect(x - 1, y - 1, 2, 2, mission_open(place * 4 + i + 1) ? YELLOW : RGB(1, 1, 1));
  }
  for (int i = 0; i < 4; i++) {
    int m = place * 4 + i, x = ui_node_x(i), y = node_y(i), r = i == me ? 17 + (g_t / 6 & 1) : 14;
    bool open = mission_open(m);
    ell(x, y, r + 2, r + 2, BLACK);
    ell(x, y, r, r, i == me ? WHITE : open ? CYAN : RGB(1, 1, 1));
    ell(x, y, r - 3, r - 3, !open ? BLACK : g_save.star[g_save.easy][m] ? RGB(0, 1, 2) : RGB(2, 0, 1));
    if (open) { snprintf(b, sizeof(b), "%d", m + 1); dots_mid(b, x + 1, y - 6, 2, WHITE); }
    else { rect(x - 5, y - 1, 11, 8, SILVER); for (int k = 0; k < 2; k++) { ell(x, y - 2, 4 - k * 2, 5 - k * 2, k ? BLACK : SILVER); } rect(x - 5, y - 1, 11, 8, SILVER); rect(x, y + 1, 1, 3, BLACK); }
    if (open) small_stars(x + 1, y + r + 8, g_save.star[g_save.easy][m], 5);
  }
  int tx = ui_node_x(me) * 16, ty = (node_y(me) - 40) * 16;
  if (shown != place) { ship_x = (me < 2 ? -30 : W + 30) * 16; ship_y = ty - 500; shown = place; }
  int dx = tx - ship_x;
  ship_x += dx / 6; ship_y += (ty - ship_y) / 6;
  if (abs(dx) > 40) for (int k = 0; k < 3; k++) ell(ship_x / 16 - (dx > 0 ? 1 : -1) * (12 + k * 4), ship_y / 16 + 14 + k * 2, 3 - k, 3 - k, k ? AMBER : YELLOW);
  draw_lander(ship_x / 16, ship_y / 16 + sin_s(g_t * 900, 2), 256, clamp(dx * 14, -DEG(30), DEG(30)), 16 - clamp(abs(dx) / 12, 0, 16), 0);
  int y = ROUND ? H * 77 / 100 : H * 84 / 100;
  label(MISSION[G.mission].name, CX, y, 2, WHITE, YELLOW);
  int ax = ROUND ? CX : W - 11, off = g_t / 8 & 1;
  if (ROUND) { if (G.mission + 1 < N_MISSIONS) arrow_icon(ax, H - 22 + off, 2, CYAN); }
  else { if (G.mission) arrow_icon(ax, 60 - off, 0, CYAN); if (G.mission + 1 < N_MISSIONS) arrow_icon(ax, H * 74 / 100 + off, 2, CYAN); }
}

static void draw_pause(void) {
  darken(0, H);
  int y = H / 2 - 54;
  label("PAUSE", CX, y, 4, WHITE, CYAN);
  label("SELECT: GO ON", CX, y + 46, 2, WHITE, GREEN);
  if (!G.classic && G.mode != MO_WIN) label("DOWN: AGAIN", CX, y + 70, 2, WHITE, YELLOW);
  label("BACK: STOP", CX, y + 94, 2, WHITE, RED);
}

void ui_draw(void) {
  switch (G.mode) {
    case MO_TITLE: draw_title(); break;
    case MO_OPTIONS: draw_options(); break;
    case MO_MAP: draw_map(); break;
    case MO_INTRO: draw_hud(); draw_intro(); break;
    case MO_PLAY: draw_goal_arrow(); draw_hud(); if (!draw_help()) draw_cue(); break;
    case MO_WIN: draw_win(); break;
    case MO_LOST: draw_lost(); break;
    case MO_OVER: draw_over(); break;
  }
  if (G.paused) draw_pause();
}
