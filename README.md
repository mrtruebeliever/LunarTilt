# Lunar Tilt

A moon lander for the Pebble Time 2 (emery) and the round Pebble Round 2 (gabbro).
Tilt your watch to turn the ship, fire the engine to slow down, and put it down
gently. Twenty missions in five places (the Moon, Mars, an ice moon, an asteroid
and caves) and an endless game with harder and harder landscapes.

![Lunar Tilt](store/banner-720x320.png)

## Controls

| Button | What |
|---|---|
| **Tilt** | turns the ship; how you hold the watch at the start is "straight" |
| **SELECT** or **DOWN** (hold) | engine |
| **Touch the screen** (hold, anywhere) | engine |
| **UP** | short strong burn, costs twice the fuel per push |
| **BACK** | pause; once more = stop |

Rather not tilt? Choose *TURN: BUTTONS* in OPTIONS. UP and DOWN then turn the ship
and SELECT is the engine.

## Gameplay

- **Green is good:** the pad, the light beams and the numbers for falling and
  sideways speed turn green when you can land like this, red when it is too fast
  or too crooked.
- **Shields** at the top right: a tap against a rock or meteor costs one. A hard
  hit is the end right away.
- **Stars:** SOFT, CENTER and FUEL. There are always two unfinished missions open,
  so a hard one can wait.
- **Passengers and cargo:** land next to whoever is waving and wait until everyone
  is on board. A crate hooks on by itself when you hang still above it; put it down
  between the white beams.
- **ENDLESS:** smaller pads give more points (X2, X3, X5) and more fuel. A crash
  costs fuel; when the tank is empty it's over.
- **EASY:** less gravity, slower, more fuel, five shields, softer rules. With its
  own stars and record.

The game was tried on a Pebble Time 2. The Pebble Round 2 version has only been
tested in the emulator; that watch has no speaker, so it is silent there.

## Building

```sh
pebble build
python3 tools/release.py               # build/LunarTilt-release.pbw, for the store
GAME_MUTE=1 pebble build               # for the emulator, which has no speaker
GAME_MUTE=1 GAME_TEST=1 GAME_START=5 pebble build   # the autopilot plays from mission 5 (99 = endless)
python3 tools/gen_art.py               # all pictures
gcc -O2 -Isrc/c tools/sim.c src/c/world.c src/c/pilot.c -lm -o /tmp/sim
/tmp/sim missions                      # a pilot with human limits flies every mission 60 times
/tmp/sim classic                       # every pad of hundreds of random landscapes
/tmp/sim fuzz                          # random steering: never through a wall
```

Always build a release without those flags.

The missions are at the top of `src/c/world.c`; run `sim missions` after every
change. Tilt sensitivity: `FULL` in `src/c/main.c`.

More pictures and the store text are in [store/](store/). Dutch version of this
page: [README.nl.md](README.nl.md).

## License

MIT, see [LICENSE](LICENSE).
