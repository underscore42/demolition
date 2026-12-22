# DEMOLITION!

A giant-monster city smasher for the Neo Geo Pocket Color, from **Studio So Not Kansai**.

![play](screenshots/play.gif)

Pick a monster and level ten cities, from a small town to a packed downtown, with a big
red bridge on the way. Climb buildings, punch holes in them, pull people out of windows
and eat them, swat helicopters out of the sky and stomp jeeps and tanks. Lose, and you
shrink back into a person and wander off in your shorts.

A homage to the 1986 arcade classic of the genre. **Original IP:** BRUTUS, SCALEY and
HOWLER, the cities, the people and the army are all our own designs. Free ROM, not for sale.

## The monsters

| | |
|---|---|
| **BRUTUS** | A hunched giant ape with long arms |
| **SCALEY** | An upright lizard with a long tail and yellow spines |
| **HOWLER** | A lean werewolf with pointed ears |

You pick one at the start of a run and keep it. When your HP runs out you shrink back to
a person. Continue (A) and you come back as the same monster, with the city as you left
it.

## Controls

| Input | |
|---|---|
| Left / Right | Walk. The first press the other way turns you round. On a building: shuffle across it |
| Up / Down | Climb a building you're standing in front of. Down on a roof climbs back down |
| A | Punch: holes in walls, grab whoever's in that window, hit a jeep or tank |
| Up + A | Punch up: helicopters |
| Down + A | Grab someone off the street (or punch the ground floor) |
| B | Jump; on a building, let go |
| Option | Pause, with FPS and CPU readings |

Eating people heals you. Soldiers in windows and on the street shoot, jeeps and choppers
fire bullets, and tanks fire shells. Knock enough of a building's walls out and it sinks
into the ground in a cloud of dust. Flatten everything to clear the city.

## The cities

| # | City | | Time | Army |
|---|---|---|---|---|
| 1 | Maple Falls | Small town | Day | Soldiers |
| 2 | Cedar Grove | Town | Day | + jeep |
| 3 | Riverton | Suburbs | Dusk | + helicopter |
| 4 | Port Lyall | Harbour | Day | |
| 5 | Kings Cross | Downtown | Night | + tank |
| 6 | Ironside | Industrial | Dusk | |
| 7 | Midtown | City | Day | |
| 8 | North Shore | City | Night | |
| 9 | The Bay | The big red bridge | Dusk | Choppers. The deck falls with its towers |
| 10 | Metropolis | Dense downtown | Night | Everything |

Then round again, harder.

![screens](screenshots/screens.png)

## How it's built

- **Monsters:** flat-shaded polygon models on a skeleton (the Generic Polygon Boxing
  pipeline), pre-rendered at 48 × 56 into 15 frames each. Defeat uses three shrinking
  renders. All three monsters are in ROM; the one you play streams through a 23-sprite
  double buffer.
- **People:** hand-drawn at 8 × 16, with palettes for shirts and skin. A person in a
  window shows the top half.
- **Vehicles:** jeeps, tanks and helicopters are small polygon renders.
- **Buildings:** tile maps on plane 1. A cell goes from intact to cracked to a hole with
  one tile swap. A collapsing building is redrawn a row lower every 8 frames.
- **Background:** sky, distant skyline and street on plane 2, with day, dusk and night
  palettes.

`tools/mkdemolition.py` builds `src/dm_data.c`; `tools/mkmonster_dry.py` holds the
models and the dry-run sheets.

## Building

```sh
mkdir -p lib && cp /path/to/system.lib lib/   # the SNK SDK library: never committed
make                                          # -> bin/demolition.ngp
```

## Testing on the PC

```sh
tools/sim/build.sh
cd /tmp/dm-sim && AUTO=1 GOD=1 SECS=600 LOGN=600 ./sim       # a bot levels all ten cities
AUTO=1 MON=2 LEVEL=9 SECS=120 EVERY=30 ./sim                # HOWLER on the bridge
```

## Status

Played in the PC sim:
- A bot levels all ten cities with god mode on.
- Without god mode, it gets through 3–4 cities with each monster.
- Peak sprite use is 55 of 64.
- It doesn't drop frames, by the sim's cost estimates. Check the pause screen's CPU
  reading on the emulator; the sim was too optimistic for REDXEHT.

Not yet run on hardware or in an emulator.
