#include "game.h"
#include "glance.h"
#include "player.h"

// ---------------------------------------------------------------------------
// Lunar Tilt - a lander for the Pebble Time 2 (emery) and Pebble Round 2
// (gabbro). Tilt the watch to turn the ship, hold SELECT, DOWN or the glass
// for the engine, UP for a short strong burn.
//
// world.c   the flight model and the missions (runs on a computer too: tools/sim.c)
// pilot.c   a pilot with human limits: flies behind the title and proves the missions
// game.c    rules around a flight        view.c   the world      ui.c   instruments, menus
// main.c    input, tilt sensor, clock, options, saving
// ---------------------------------------------------------------------------
Save g_save;
int g_t;

static Window *s_window;
static Layer *s_layer;
static AppTimer *s_timer;
static int s_idle;
static uint32_t s_last;
static bool s_btn[3], s_touch;           // UP, SELECT, DOWN, a finger

#define PK_SAVE 1
#define SAVE_VER 1

void save_store(void) {
  g_save.volume = g_volume;
  g_save.vibes = g_vibes;
  persist_write_data(PK_SAVE, &g_save, sizeof(g_save));
}
static void save_load(void) {
  if (persist_read_data(PK_SAVE, &g_save, sizeof(g_save)) != (int)sizeof(g_save) || g_save.ver != SAVE_VER) {
    g_save = (Save){.ver = SAVE_VER, .volume = 2, .vibes = 1, .tilt = 1};
  }
  g_save.mission %= N_MISSIONS;
  g_save.easy = g_save.easy != 0;
  g_volume = g_save.volume;
  g_vibes = g_save.vibes;
}

static void option_change(void) {
  switch (G.row) {
    case 0: g_save.easy = !g_save.easy; break;
    case 1: g_save.buttons = !g_save.buttons; break;
    case 2: g_save.tilt = (g_save.tilt + 1) % 3; break;
    case 3: g_volume = (g_volume + 1) % 4; break;
    default: g_vibes = !g_vibes; buzz(60); break;
  }
  sfx(S_OK);
  save_store();
}

// ---------------------------------------------------------------------------
// Tilt. "Level" is how the watch is held when the flight starts, or goes on after
// a pause; it follows very slowly after that. After a crash the old level stays:
// the arm is often still twisted then. x > 0 = right side down.
// ---------------------------------------------------------------------------
static int32_t s_ax, s_level;            // mg, Q4
static bool s_new_level;

static void read_input(void) {
  static const int FULL[3] = {520, 360, 240};  // mg that lay the ship at 45 degrees
  AccelData a;
  if (accel_service_peek(&a) == 0 && !a.did_vibrate) {
    s_ax += (a.x * 16 - s_ax) / 3;
    if (s_new_level) { s_ax = s_level = a.x * 16; s_new_level = false; }
    int follow = G.mode == MO_INTRO ? (G.t < SEC(1.3) ? 5 : 0) : G.mode == MO_PLAY && labs((long)(s_ax - s_level)) < 120 * 16 ? 1200 : 0;
    if (G.mode < MO_INTRO) s_level = s_ax;
    else if (follow) s_level += (s_ax - s_level) / follow;
  }
#ifdef GAME_TEST
  if (!s_btn[0]) return;                 // the pilot flies, UP held = look at the tilt
#endif
  if (G.mode < MO_INTRO) return;
  int x = (s_ax - s_level) / 16;
  x = x > 15 ? x - 15 : x < -15 ? x + 15 : 0;
  In.tilt = !g_save.buttons;
  In.target = clamp(x, -900, 900) * DEG(45) / FULL[g_save.tilt % 3];
  In.rot = g_save.buttons ? s_btn[2] - s_btn[0] : 0;
  In.thrust = s_btn[1] || s_touch || (!g_save.buttons && s_btn[2]);
}

// ---------------------------------------------------------------------------
// The clock: the ship moves by real time, however long drawing takes.
// ---------------------------------------------------------------------------
static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static bool flying(void) { return G.mode == MO_PLAY || G.mode == MO_WIN || G.mode == MO_LOST || G.mode == MO_TITLE || G.mode == MO_OPTIONS; }

static void tick(void *ctx) {
  uint32_t now = now_ms();
  int ms = clamp((int)(now - s_last), 5, 70);
  s_last = now;
  s_idle++;
  if (!G.paused) {
    static int rest;
    g_t++;
    read_input();
    rest += ms * (S.easy ? RATE * 85 / 100 : RATE);
    bool robot = G.mode == MO_TITLE || G.mode == MO_OPTIONS;
#ifdef GAME_HOP                          // every scene after each other, to see whether the pictures always fit
    if (g_t % 12 == 0) {
      static int n;
      n++;
      if (n % 5 == 0) game_title(); else if (n % 5 == 2) game_classic(); else if (n % 5 == 3) { G.mode = MO_WIN; game_next(); } else { g_save.mission = rnd(N_MISSIONS); if (n % 5 == 1) game_map(); else game_mission(n / 5 % N_MISSIONS, false); }
      if (n % 25 == 0) APP_LOG(APP_LOG_LEVEL_INFO, "%d scenes, heap free %d", n, (int)heap_bytes_free());
      s_idle = 0;
    }
#endif
#ifdef GAME_TEST
    robot = !s_btn[0];
    if ((G.mode == MO_WIN && G.t > SEC(6)) || (G.mode == MO_LOST && G.t > SEC(3)) ) { game_next(); if (G.mode == MO_MAP && G.mission < N_MISSIONS) game_mission(g_save.mission, false); }
    if (G.mode != MO_OVER) s_idle = 0;
#endif
    for (; rest >= 1000; rest -= 1000) {
      if (!flying()) continue;
      if (robot) pilot_step();
      world_step();
    }
    game_tick();
    view_tick();
  }
  if (g_t % 60 == 0 && G.mode >= MO_INTRO && G.mode <= MO_LOST && !G.paused) light_enable_interaction();
  layer_mark_dirty(s_layer);
  if (s_idle > SEC(150)) { window_stack_pop_all(true); return; }  // nobody there: save the battery
  if (s_idle > SEC(40) && G.mode == MO_PLAY && (S.state == ST_LANDED || g_save.buttons)) G.paused = true;
  s_timer = app_timer_register(clamp(TICK_MS - (int)(now_ms() - now), 2, TICK_MS), tick, NULL);
}

static void layer_update(Layer *layer, GContext *ctx) {
#ifdef GAME_PERF
  static int sum, frames;
  static uint32_t since;
  uint32_t t0 = now_ms();
#endif
  if (!gfx_begin(ctx)) return;
  if (G.mode != MO_MAP) view_world();
  ui_draw();
  gfx_end(ctx);
#ifdef GAME_PERF
  sum += now_ms() - t0;
  if (++frames == 100) {
    APP_LOG(APP_LOG_LEVEL_INFO, "mode %d mission %d: %d ms to draw, %d ms per frame, heap free %d", G.mode, G.mission + 1, sum / 100, (int)(t0 - since) / 100, (int)heap_bytes_free());
    sum = frames = 0;
    since = t0;
  }
#endif
}

// Drawing takes long: the sound must not run dry meanwhile.
static void layer_paint(Layer *layer, GContext *ctx) {
  player_poll();
  layer_update(layer, ctx);
  player_poll();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void release_all(void) { s_btn[0] = s_btn[1] = s_btn[2] = s_touch = false; }

static void map_move(int d) {
  int i = G.mission + d;
  if (i < 0 || i >= N_MISSIONS || !mission_open(i)) { sfx(S_LOCKED); return; }
  G.mission = i;
  view_place(i / 4, false);
  G.t = 0;
  sfx(S_MENU);
}

static void title_go(void) {
  sfx(S_OK);
  if (G.row == 0) game_map();
  else if (G.row == 1) game_classic();
  else { G.mode = MO_OPTIONS; G.row = 0; }
}

// Anything outside a flight. Returns true when the press is used up.
static bool menu_press(ButtonId b) {
  int d = b == BUTTON_ID_UP ? -1 : b == BUTTON_ID_DOWN ? 1 : 0;
  if (G.paused) {
    if (b == BUTTON_ID_SELECT) { G.paused = false; s_new_level = true; s_last = now_ms(); }
    else if (b == BUTTON_ID_DOWN && !G.classic && G.mode != MO_WIN) { G.paused = false; game_mission(G.mission, true); }
    return true;
  }
  switch (G.mode) {
    case MO_TITLE:
      if (d) { G.row = (G.row + d + N_TITLE) % N_TITLE; sfx(S_MENU); } else title_go();
      return true;
    case MO_OPTIONS:
      if (d) { G.row = (G.row + d + N_OPTIONS) % N_OPTIONS; sfx(S_MENU); } else option_change();
      return true;
    case MO_MAP:
      if (d) map_move(d); else game_mission(G.mission, false);
      return true;
    case MO_WIN:
      if (G.t > SEC(1.2)) { sfx(S_OK); game_next(); }
      return true;
    case MO_LOST:
      if (G.t > SEC(0.45)) game_next();
      return true;
    case MO_OVER:
      if (G.t > SEC(1)) { if (b == BUTTON_ID_SELECT) game_classic(); else game_title(); }
      return true;
    case MO_INTRO:                       // the button may already be down when it starts
      if (G.t < SEC(1.3)) G.t = SEC(1.3);
      return false;
    default: return false;
  }
}

static void raw_down(ClickRecognizerRef r, void *ctx) {
  ButtonId b = click_recognizer_get_button_id(r);
  s_idle = 0;
  if (menu_press(b)) return;
  s_btn[b - BUTTON_ID_UP] = true;
  if (b == BUTTON_ID_UP && !g_save.buttons && G.mode == MO_PLAY && S.state == ST_FLY) In.brake = true;
}
static void raw_up(ClickRecognizerRef r, void *ctx) { s_btn[click_recognizer_get_button_id(r) - BUTTON_ID_UP] = false; }

static void back_click(ClickRecognizerRef r, void *ctx) {
  s_idle = 0;
  release_all();
  if (G.mode == MO_TITLE) { window_stack_pop(true); return; }
  if (G.mode == MO_OPTIONS) { G.mode = MO_TITLE; G.row = 2; sfx(S_BACK); return; }
  if (G.paused || G.mode == MO_WIN || G.mode == MO_LOST) {
    G.paused = false;
    snd_stop();
    if (G.classic) {                     // keep what was reached
      if (G.score > g_save.high[g_save.easy]) g_save.high[g_save.easy] = G.score;
      save_store();
      game_title();
    } else game_map();
    return;
  }
  if (G.mode == MO_MAP || G.mode == MO_OVER) { save_store(); sfx(S_BACK); game_title(); return; }
  G.paused = true;
}

static void click_config(void *ctx) {
  window_raw_click_subscribe(BUTTON_ID_UP, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_SELECT, raw_down, raw_up, NULL);
  window_raw_click_subscribe(BUTTON_ID_DOWN, raw_down, raw_up, NULL);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

// In flight a finger anywhere is the engine. In the menus the left 46 px do nothing:
// some Time 2 panels misread the height there.
static void touch_handler(const TouchEvent *e, void *ctx) {
  s_idle = 0;
  if (e->type == TouchEvent_Liftoff) { s_touch = false; return; }
  if (e->type != TouchEvent_Touchdown) return;
  light_enable_interaction();
  if (G.paused || G.mode == MO_WIN || G.mode == MO_LOST || G.mode == MO_OVER) { menu_press(BUTTON_ID_SELECT); return; }
  if (G.mode == MO_TITLE || G.mode == MO_OPTIONS) {
    int r = e->x < 46 ? -1 : ui_row_at(e->y);
    if (r < 0) return;
    G.row = r;
    menu_press(BUTTON_ID_SELECT);
    return;
  }
  if (G.mode == MO_MAP) {
    if (e->x < 46) return;
    int best = 0;
    for (int i = 1; i < 4; i++) if (abs(e->x - ui_node_x(i)) < abs(e->x - ui_node_x(best))) best = i;
    int i = G.mission / 4 * 4 + best;
    if (i == G.mission) menu_press(BUTTON_ID_SELECT); else map_move(i - G.mission);
    return;
  }
  if (!menu_press(BUTTON_ID_SELECT)) s_touch = true;
}

static void focus_handler(bool in_focus) {
  if (in_focus) { s_last = now_ms(); return; }
  if (G.mode == MO_INTRO || G.mode == MO_PLAY) G.paused = true;
  release_all();
  snd_stop();
}

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------
static void init(void) {
  srand(time(NULL));
  save_load();
#ifdef GAME_START                        // test builds: straight to this mission (or 99 = endless)
  if (GAME_START == 99) game_classic(); else game_mission(GAME_START - 1, false);
#else
  game_title();
  sfx(S_TITLE);
#endif
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, click_config);
  Layer *root = window_get_root_layer(s_window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, layer_paint);
  layer_add_child(root, s_layer);
  accel_data_service_subscribe(0, NULL);  // only for accel_service_peek
  accel_service_set_sampling_rate(ACCEL_SAMPLING_100HZ);
  app_focus_service_subscribe(focus_handler);
  touch_service_subscribe(touch_handler, NULL);
  window_stack_push(s_window, true);
  s_last = now_ms();
  s_timer = app_timer_register(TICK_MS, tick, NULL);
}
// The line under the name in the app menu.
static void glance_update(void) {
  char b[40] = "";
  int stars = 0, left = 0;
  for (int i = 0; i < N_MISSIONS; i++) { stars += g_save.star[g_save.easy][i]; left += !g_save.star[g_save.easy][i]; }
  int32_t high = g_save.high[g_save.easy];
  if (high && (!left || !stars)) snprintf(b, sizeof(b), "Endless: %ld", (long)high);
  else if (stars) snprintf(b, sizeof(b), "%d/%d stars", stars, N_MISSIONS * 3);
  glance_set(b);
}

static void deinit(void) {
  player_end();
  if (s_timer) app_timer_cancel(s_timer);
  touch_service_unsubscribe();
  app_focus_service_unsubscribe();
  accel_data_service_unsubscribe();
  if (G.classic && G.score > g_save.high[g_save.easy]) g_save.high[g_save.easy] = G.score;   // stopped half-way
  save_store();
  glance_update();
  view_deinit();
  layer_destroy(s_layer);
  window_destroy(s_window);
}
int main(void) { init(); app_event_loop(); deinit(); }
