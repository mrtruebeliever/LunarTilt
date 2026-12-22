#include "snd.h"

// Pitches stay at A4 (69) and up: a watch speaker barely moves air below
// about 400 Hz. GAME_MUTE=1 pebble build never touches the speaker, for the
// emulator, which has none.

uint8_t g_volume = 2;
bool g_vibes = true;

// speaker_play_tracks() can play several voices at once: see Keitje/src/c/snd.c.

#define SI SpeakerWaveformSine
#define SQ SpeakerWaveformSquare
#define TR SpeakerWaveformTriangle
#define SW SpeakerWaveformSawtooth
#define A(name, ...) static const SpeakerNote name[] = {__VA_ARGS__}

// {midi note, waveform, ms, velocity 0-127 (0 = rest), 0}
#define REST(ms) {0, SI, ms, 0, 0}
// The engine: three rough grains, asked for again and again while it burns. There are
// four of them so it never becomes one steady tone.
A(ENG0, {69, SW, 22, 42, 0}, {74, SQ, 12, 22, 0}, {70, SW, 26, 38, 0}, REST(14));
A(ENG1, {71, SW, 20, 40, 0}, {69, SQ, 14, 24, 0}, {72, SW, 22, 36, 0}, REST(18));
A(ENG2, {70, SW, 24, 42, 0}, {76, SQ, 10, 20, 0}, {69, SW, 26, 40, 0}, REST(14));
A(ENG3, {73, SW, 18, 36, 0}, {70, SQ, 14, 24, 0}, {71, SW, 24, 40, 0}, REST(18));
A(MENU, {84, SQ, 30, 60, 0});
A(OK, {84, SQ, 50, 80, 0}, {91, SQ, 90, 80, 0});
A(BACK_, {84, SQ, 40, 60, 0}, {79, SQ, 60, 60, 0});
A(LOCKED, {72, SQ, 50, 60, 0}, REST(20), {72, SQ, 50, 60, 0});
A(FAST, {88, SQ, 45, 80, 0});
A(FUEL, {81, SQ, 70, 80, 0}, REST(50), {81, SQ, 70, 80, 0});
A(BUMP, {74, SW, 30, 100, 0}, {70, SW, 40, 100, 0}, {69, SQ, 50, 80, 0});
A(BRAKE, {81, SW, 40, 90, 0}, {76, SW, 60, 100, 0}, {73, SW, 80, 90, 0}, {70, SW, 160, 80, 0});
A(CRASH, {86, SW, 30, 110, 0}, {72, SW, 40, 120, 0}, {79, SW, 30, 120, 0}, {70, SW, 60, 120, 0}, {75, SQ, 40, 110, 0}, {69, SW, 90, 110, 0},
  {72, SQ, 50, 80, 0}, {69, SW, 160, 80, 0}, {69, SW, 160, 40, 0});
A(LAND, {72, TR, 60, 100, 0}, {79, TR, 60, 100, 0}, {84, TR, 60, 100, 0}, {88, TR, 220, 100, 0}, {88, TR, 100, 40, 0});
A(WIN, {76, SQ, 110, 85, 0}, {76, SQ, 55, 80, 0}, {76, SQ, 55, 80, 0}, {81, SQ, 220, 90, 0}, {83, SQ, 110, 85, 0}, {85, SQ, 110, 85, 0},
  {88, SQ, 330, 95, 0}, {85, SQ, 110, 85, 0}, {88, SQ, 480, 95, 0}, {88, SQ, 160, 35, 0});
A(STAR, {91, SQ, 45, 80, 0}, {96, SQ, 110, 80, 0});
A(BOARD, {79, TR, 50, 90, 0}, {84, TR, 50, 90, 0}, {91, TR, 90, 90, 0});
A(HOME, {84, SQ, 70, 80, 0}, {88, SQ, 70, 80, 0}, {91, SQ, 70, 80, 0}, {96, SQ, 180, 85, 0});
A(HOOK, {76, SQ, 30, 90, 0}, REST(20), {83, SQ, 60, 90, 0});
A(DROP_, {83, SQ, 50, 90, 0}, {76, SQ, 50, 90, 0}, {88, SQ, 160, 85, 0});
A(FULL, {79, TR, 60, 90, 0}, {83, TR, 60, 90, 0}, {86, TR, 60, 90, 0}, {91, TR, 140, 90, 0});
A(METEOR, {76, SW, 30, 80, 0}, {71, SW, 50, 90, 0}, {69, SW, 80, 70, 0});
A(GEYSER, {93, SW, 30, 40, 0}, {96, SW, 30, 50, 0}, {98, SW, 40, 50, 0}, {95, SW, 60, 40, 0}, {97, SW, 80, 25, 0});
// the two beeps around every word from mission control
A(RADIO_ON, {99, SI, 240, 70, 0});
A(RADIO_OFF, {98, SI, 240, 60, 0});
A(OVER, {81, TR, 150, 90, 0}, {79, TR, 150, 90, 0}, {76, TR, 150, 90, 0}, {72, TR, 420, 90, 0}, {72, TR, 150, 30, 0});
A(HIGH, {84, SQ, 80, 85, 0}, {88, SQ, 80, 85, 0}, {91, SQ, 80, 85, 0}, {96, SQ, 80, 90, 0}, {91, SQ, 80, 85, 0}, {96, SQ, 360, 95, 0});
A(TITLE, {76, TR, 180, 80, 0}, {83, TR, 180, 80, 0}, {88, TR, 360, 90, 0}, {87, TR, 90, 80, 0}, {85, TR, 90, 80, 0}, {83, TR, 420, 85, 0}, {83, TR, 200, 30, 0});

typedef struct { const SpeakerNote *n; uint8_t count, level; } Def;
#define D(a, level) {a, ARRAY_LENGTH(a), level}
// level: a sound with a lower level never cuts off one with a higher level
static const Def DEFS[S_COUNT] = {
  [S_ENGINE] = D(ENG0, 0), [S_MENU] = D(MENU, 1), [S_OK] = D(OK, 1), [S_BACK] = D(BACK_, 1), [S_LOCKED] = D(LOCKED, 1), [S_FAST] = D(FAST, 2), [S_FUEL] = D(FUEL, 2),
  [S_BUMP] = D(BUMP, 3), [S_BRAKE] = D(BRAKE, 1), [S_CRASH] = D(CRASH, 5), [S_LAND] = D(LAND, 4), [S_WIN] = D(WIN, 5), [S_STAR] = D(STAR, 3),
  [S_BOARD] = D(BOARD, 3), [S_HOME] = D(HOME, 4), [S_HOOK] = D(HOOK, 3), [S_DROP] = D(DROP_, 4), [S_FULL] = D(FULL, 3), [S_METEOR] = D(METEOR, 1),
  [S_GEYSER] = D(GEYSER, 1), [S_RADIO_ON] = D(RADIO_ON, 2), [S_RADIO_OFF] = D(RADIO_OFF, 2), [S_OVER] = D(OVER, 5), [S_HIGH] = D(HIGH, 5), [S_TITLE] = D(TITLE, 1),
};
static const SpeakerNote *const ENG[4] = {ENG0, ENG1, ENG2, ENG3};

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static uint32_t s_until;
static uint8_t s_level;

static bool enabled(void) {
#ifdef GAME_MUTE
  return false;
#else
  return g_volume && !quiet_time_is_active() && !speaker_is_muted();
#endif
}

void sfx(Sfx s) {
  static const uint8_t V[4] = {0, 28, 56, 80};
  const Def *d = &DEFS[s];
  const SpeakerNote *notes = d->n;
  uint32_t now = now_ms();
  if (!enabled()) return;
  if (s == S_ENGINE) {
    if ((int32_t)(s_until - now) > 0) return;  // the last grain still sounds
    notes = ENG[rand() & 3];
  }
  if ((int32_t)(s_until - now) > 0 && d->level < s_level) return;
  uint32_t len = 0;
  for (int i = 0; i < d->count; i++) len += d->n[i].duration_ms;
  s_until = now + len;
  s_level = d->level;
  speaker_play_notes(notes, d->count, V[g_volume & 3]);
}

void snd_stop(void) {
  s_until = now_ms();
#ifndef GAME_MUTE
  speaker_stop();
#endif
}

void buzz(int ms) {
  if (!g_vibes || quiet_time_is_active()) return;
  static uint32_t seg[1];
  seg[0] = ms;
  vibes_enqueue_custom_pattern((VibePattern){.durations = seg, .num_segments = 1});
}

void buzz_crash(void) {
  static const uint32_t SEG[] = {90, 40, 160};
  if (!g_vibes || quiet_time_is_active()) return;
  vibes_enqueue_custom_pattern((VibePattern){.durations = SEG, .num_segments = 3});
}
