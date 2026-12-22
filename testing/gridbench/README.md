# gridbench: G-WARS without an Amiga

Runs the real game code on the real NovaMesa rasteriser, with SDL, the sound
and the network stubbed out, to see what a change looks like and what it
costs. Nothing here is part of the Amiga build.

The cost comes from NovaMesa's `test/emu68model`: the 68k code runs on the
Musashi emulator and is priced as Emu68 would run it on a PiStorm 4. Trust
the comparison between two builds more than the times themselves, and confirm
on the real machine. It does not count the copy to the screen, sound, or
cache misses.

## Setting up

On Ubuntu: `gcc-m68k-linux-gnu`, `g++-m68k-linux-gnu`, `libsdl1.2-dev` and
`libsdl-mixer1.2-dev` (headers only), a NovaMesa checkout, and the game's data
folder from the Aminet release (`G-WARS.yaml` and `G-WARS.scn`).

    $NOVAMESA/test/emu68model/setup.sh
    NOVAMESA=/path/to/NovaMesa ./build.sh                     # this tree
    NOVAMESA=/path/to/NovaMesa ./build.sh /other/tree old     # one to compare it with

## Running

From the data folder:

    out/bench_new bomb 60 /tmp/shot 6                         # on the host, a PPM every 6 frames
    $NOVAMESA/test/emu68model/work/harness out/bench_new_m060 bomb 60     # what it costs
    GRIDONLY=1 ...                                            # just the grid

| Scene | What |
|---|---|
| `idle` | an empty play field |
| `one`, `corner` | one explosion, in the middle and next to the borders |
| `busy` | six explosions a second |
| `ring`, `bomb` | the smart bomb alone, and with ten aliens going up with it |
| `zoom` | the smart bomb with the whole play field on the screen |
| `hole` | an explosion next to a black hole |
| `play` | `busy` with the player, the aliens and the nuggets |

## The grid: 20 unit squares against the 10 unit lattice

Modelled ms a frame (55 frames, a frame every 20 ms):

| Scene | Grid only, before | after | Whole game, before | after |
|---|---|---|---|---|
| `idle` | 0.91 | 0.75 | 1.47 | 1.30 |
| `one` | 0.95 | 0.92 | | |
| `busy` | 1.01 | 1.02 | | |
| `play` | | | 3.68 | 3.70 |
| `ring` | 1.04 | 1.10 | | |
| `bomb` | 1.22 | 1.23 | 5.15 | 5.15 |
| `zoom` | | | 1.75 | 1.79 |

About 0.3 ms of each is clearing the screen. With nothing lit or moving the
two draw the same pixels.
