# Lunar Tilt

Maanlander voor de Pebble Time 2 (en Pebble Round 2). Kantel je horloge om het schip te draaien,
geef gas om te remmen, en zet het zacht neer. Twintig missies op vijf plekken (maan, Mars, ijsmaan,
asteroïde, grotten) en een eindeloos spel met steeds lastiger landschappen.

## Spelen

| Knop | Wat |
| --- | --- |
| **Kantelen** | het schip draait mee; hoe je het horloge bij de start vasthoudt is "recht" |
| **SELECT** of **OMLAAG** (vasthouden) | motor |
| **Scherm aanraken** (vasthouden, eender waar) | motor |
| **OMHOOG** | korte sterke remstoot, kost dubbel zoveel brandstof per duw |
| **TERUG** | pauze; nog eens = stoppen |

Liever zonder kantelen? In OPTIONS: *TURN: BUTTONS*. Dan draaien OMHOOG en OMLAAG het schip en is SELECT de motor
(de remstoot vervalt).

- **Groen is goed**: het platform, de lichtbundels en de cijfers voor daalsnelheid en zijwaartse snelheid
  worden groen als je zo mag landen, en rood als het te snel of te scheef is.
- **Schildjes** rechtsboven: een tikje tegen een rots of een meteoor kost er een. Een harde klap is meteen raak.
- **Sterren**: SOFT (zacht), CENTER (in het midden), FUEL (genoeg over). Twee van de drie = 2 sterren, alle drie = 3.
  Er staan altijd twee onvoltooide missies open, dus een lastige kan even wachten.
- **Passagiers en vracht**: land bij wie zwaait en wacht tot iedereen binnen is. Een kist haakt vanzelf vast als je er
  rustig boven hangt; zet ze tussen de witte bundels neer.
- **ENDLESS**: kleinere platformen geven meer punten (X2, X3, X5) en meer brandstof. Een crash kost brandstof;
  is de tank leeg, dan is het gedaan.
- **EASY**: minder zwaartekracht, trager, meer brandstof, vijf schildjes, zachtere eisen. Eigen sterren en record.

## Voor wie verder kijkt

```
python3 tools/gen_art.py [map]         # alle tekeningen; met een map ook voorbeelden op ware grootte
gcc -O2 -fsanitize=address,undefined -Isrc/c tools/sim.c src/c/world.c src/c/pilot.c -lm -o /tmp/sim
/tmp/sim missions                      # piloot met menselijke grenzen vliegt elke missie 60 keer (kantelen)
/tmp/sim buttons                       # hetzelfde met de knoppen
/tmp/sim classic                       # elk platform van honderden willekeurige landschappen
/tmp/sim fuzz                          # willekeurig gestuur: nooit door een muur
/tmp/sim trace 12                      # missie 12 stap voor stap
GAME_MUTE=1 pebble build               # voor de emulator, die heeft geen luidspreker
GAME_MUTE=1 GAME_TEST=1 GAME_START=5 pebble build   # de piloot speelt vanaf missie 5 (99 = eindeloos)
GAME_PERF=1 pebble build               # logt de tekentijd en het vrije geheugen
GAME_MUTE=1 GAME_HOP=1 pebble build    # springt door alle schermen, om het geheugen te testen
python3 tools/release.py               # build/LunarTilt-release.pbw
```

Missies staan bovenaan `src/c/world.c`; na elke wijziging `sim missions` laten lopen. Kantelgevoeligheid: `FULL` in
`src/c/main.c`.
