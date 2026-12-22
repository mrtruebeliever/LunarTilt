#include "pilot.h"
#include <stdlib.h>
#include <string.h>

int pilot_pad = -1;
bool pilot_buttons;
static struct { int32_t x, y, vx, vy; } s_seen[PILOT_LATE];
static int s_n, s_think, s_duty, s_unsteady, s_hold;
static int32_t s_shake;
static uint32_t s_rng;

static int32_t clampl(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int rnd_(int n) { s_rng = s_rng * 1103515245u + 12345u; return (s_rng >> 16) % n; }

void pilot_reset(uint32_t seed, int unsteady) {
  s_n = s_think = s_duty = s_hold = 0;
  s_shake = 0;
  s_rng = seed;
  s_unsteady = unsteady;
}

// angle whose tangent is a / b, b > 0
static int32_t atan_q(int32_t a, int32_t b) {
  int32_t lo = DEG(-88), hi = DEG(88);
  while (hi - lo > 40) {
    int32_t m = (lo + hi) / 2;
    if ((int64_t)sin_q12(m) * b < (int64_t)a * cos_q12(m)) lo = m; else hi = m;
  }
  return lo;
}

// Everything below is in units and units/s, Q4.
#define U(q16) ((int)((q16) >> 12))
#define V(q16) ((int)((q16) * (RATE / 4) >> 10))
#define A16(a) ((a) * 16)

static void fly(void) {
  // remember what it looks like now, use what it looked like 250 ms ago
  int i = s_n % PILOT_LATE;
  int32_t ox = s_seen[i].x, oy = s_seen[i].y, ovx = s_seen[i].vx, ovy = s_seen[i].vy;
  s_seen[i].x = S.x; s_seen[i].y = S.y; s_seen[i].vx = S.vx; s_seen[i].vy = S.vy;
  In.tilt = true;
  if (S.state != ST_FLY) s_n = 0;
  if (s_n++ < PILOT_LATE) { ox = S.x; oy = S.y; ovx = S.vx; ovy = S.vy; }
  if (S.state == ST_LANDED) {            // on the way again when everybody is in and the tank is full
    const PadDef *d = &S.m->pad[S.on_pad];
    bool wait = (d->kind == PK_RESCUE && S.pad[S.on_pad].waiting) || (d->kind == PK_FUEL && S.fuel < S.fuel_max * 95 / 100);
    In.target = 0;
    In.thrust = !wait && S.land_t > RATE / 2;
    s_think = 0;
    s_hold = RATE * 6 / 10;
    return;
  }
  if (S.state != ST_FLY) { In.thrust = false; return; }
  if (s_hold) { s_hold--; In.thrust = true; In.target = 0; return; }
  if (s_think-- > 0) return;
  s_think = PILOT_THINK - 1;

  int x = U(ox) + V(ovx) / 4, y = U(oy) + V(ovy) / 4, vx = V(ovx), vy = V(ovy);   // guess where it is by now
  int tx, ty, tvx = 0, tvy = 0, close = 26 * 16, hover = 0;
  int k = pilot_pad >= 0 ? pilot_pad : goal_pad();
  bool pad = k >= 0;
  // nearly empty and there is a pump on this side of the goal: go there first
  if (pad && S.m->pad[k].kind != PK_SCORE) for (int j = 0; j < S.n_pads; j++) {
    if (S.m->pad[j].kind != PK_FUEL || S.fuel > S.fuel_max * 6 / 10) continue;
    int32_t a = (S.pad[j].x - S.x) / ONE, b = (S.pad[k].x - S.x) / ONE;
    if ((a > 0) == (b > 0) && labs((long)a) < labs((long)b)) k = j;
  }
  if (pad) {
    const Pad *p = &S.pad[k];
    int move = S.m->pad[k].move;
    tvx = V(p->vx); tvy = V(p->vy);
    tx = U(p->x) + tvx / 4;
    ty = U(p->y) - A16(FEET) + tvy / 4;
    close = A16(S.m->pad[k].w) * 4 / 10;
    if (move == MV_ROCK) {
      // hang above it until it is nearly level
      int per = S.m->pad[k].period * RATE, ahead = (S.t + RATE * 8 / 10) % per;
      int32_t later = sin_q12(ahead * 65536 / per) * S.m->pad[k].amp / 4096;
      if (labs((long)later) > 11 && ty - y > A16(6)) hover = A16(16);
    }
  } else {
    int32_t gx, gy;
    if (!goal_pos(&gx, &gy)) { In.thrust = false; In.target = 0; return; }
    tx = U(gx);
    ty = U(gy) - A16(S.hooked ? CABLE + 2 : CABLE - 4);
    close = A16(10);
  }
  int dx = tx - x, side = dx > 0 ? 1 : -1, want_x, want_y;
  int soft = S.easy ? 13 : 11;
  bool cave = has_ceil(), far = abs(dx) > (S.hooked ? close : close + A16(8)) || (abs(dx) > close && ty - y > A16(40)) || abs(vx - tvx) > A16(20);
  int top_v = A16(S.hooked ? 34 : cave ? 34 : S.m->place == PL_ROCK ? 42 : 58);
  want_x = clampl(dx * 6 / 10, -top_v, top_v) + tvx;
  if (far) {                             // along the ground, over what is ahead
    int from = x / 16 - side * 14, look = clampl(abs(dx) / 16 + 24, cave ? 20 : 30, cave ? 46 : 130), lowest = 9999, roof = -9999;
    for (int d = 0; d <= look; d += 8) {
      int px = (from + side * d) * 256, f = floor_q8(px) >> 8, c = cave ? ceil_q8(px) >> 8 : -9999;
      if (f < lowest) lowest = f;
      if (c > roof) roof = c;
    }
    int hang = S.hooked ? CABLE + 14 : 0;
    int goal_y = cave ? (lowest + roof - (S.hooked ? CABLE - 6 : 0)) / 2 : lowest - 46 - hang;
    if (!cave && goal_y * 16 > ty - A16(30)) goal_y = ty / 16 - 30;
    want_y = clampl((goal_y * 16 - y) * 9 / 10, -A16(cave ? 26 : 45), A16(S.m->place == PL_ROCK ? 26 : 45));
    int high = y - goal_y * 16;          // still too low to cross: climb first
    if (high > A16(cave ? 14 : 24)) want_x = want_x * A16(cave ? 14 : 24) / high;
  } else {
    int h = ty - hover - y;              // coming down: the lower the slower
    want_y = tvy + (h > 0 ? clampl(A16(soft) * 8 / 10 + h * 4 / 10, 0, A16(S.m->place == PL_ROCK ? 24 : 44)) : pad && !hover ? A16(soft) : clampl(h, -A16(20), 0));
    if (hover) want_y = clampl(h, -A16(20), A16(20));
    if (!pad) want_y = clampl(h, -A16(24), A16(24));
  }
  // a meteor on its way here: step aside
  for (int j = 0; j < MAX_METEORS; j++) {
    const Meteor *o = &S.met[j];
    if (!o->on || !o->vy) continue;
    int dy = y - U(o->y), t = V(o->vy) - vy > 16 ? dy * 16 / (V(o->vy) - vy) : 0;  // in 1/16 s
    if (t < 4 || t > 28) continue;
    int miss = U(o->x) + (V(o->vx) - vx) * t / 16 - x;
    if (abs(miss) < A16(26)) want_x = vx + (miss > 0 ? -A16(26) : A16(26));
  }
  int g = S.gravity * 225 / 4096 * 16, wind = S.wind * 225 / 4096 * 16, power = S.power * 225 / 4096 * 16;
  int ax = clampl((want_x - vx) * 18 / 10, -A16(60), A16(60)) - wind, up = g - (want_y - vy) * 22 / 10;
  if (S.m->place == PL_ROCK || cave) ax = clampl(ax, -A16(26), A16(26));
  int low = pad && !far && ty - y < A16(30);
  if (up < g / 3) up = g / 3;
  int32_t a = atan_q(ax, up), most = low ? DEG(11) : DEG(38);
  if (up <= g / 2 && abs(ax) < A16(14)) a = a / 2;
  if (s_unsteady) s_shake = (s_shake * 7 + (rnd_(2 * s_unsteady * 100 + 1) - s_unsteady * 100) * 4) / 8;
  if (low && pad && labs((long)(ty - y)) < A16(8)) a = clampl(a, -DEG(6), DEG(6)) + S.pad[k].ang * 7 / 10;
  In.target = clampl(a, -most, most) + s_shake * DEG(1) / 100;
  // how much of the engine that takes, along the way the ship points now
  int need = (up * cos_q12(S.ang) / 4096 + ax * sin_q12(S.ang) / 4096) * 100 / power;
  if (up <= g / 3 && abs(ax) < A16(14)) need = 0;
  s_duty += clampl(need, 0, 100);
  In.thrust = s_duty >= 50;
  if (In.thrust) s_duty -= 100;
  s_duty = clampl(s_duty, -100, 100);
}

void pilot_step(void) {
  static int keep;
  fly();
  if (!pilot_buttons) return;
  In.tilt = false;                       // short taps: a new decision every tenth of a second
  if (keep-- > 0) return;
  keep = 5;
  int32_t off = In.target - S.ang - S.spin * 4;
  In.rot = off > DEG(4) ? 1 : off < -DEG(4) ? -1 : 0;
}
