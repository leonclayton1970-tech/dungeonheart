# Notes

The technical decisions worth keeping, written up after the fact. Figures were measured
in December 2026 on the arcade cabinet the game was made for (four-core Cortex-A7,
1024 x 768 screen) or on an x86-64 PC, as each line says.

## Why it is its own core

The game was first a PlayStation program, run on the cabinet through an emulator and
stretched from 320 x 240 to the screen. The generated art holds far more detail than
that: the Warden is drawn in a 256 pixel cell and was shown 24 pixels tall. The console
could not show more. Its video memory had no room for art at twice the detail, and the
emulator's higher resolution setting does not sharpen 2D pictures.

So the game was compiled for the cabinet's own processor as a libretro core. RetroArch
loads it where it would load an emulator and gives it the screen, the sound and the
sticks. Nothing is emulated.

## Shape

- The play code (`src/`) still thinks in 320 x 240 with 8.8 fixed-point positions, at 60
  frames a second. It calls a small set of drawing and sound functions declared in
  `src/hw.h`.
- `native/gfx.c` is those drawing calls in software. Calls are noted in a list, then the
  list is drawn into a 16-bit frame of 960 x 720 in horizontal bands, one band a thread.
- `native/snd.c` is the 24-voice sound chip the game's sound code drives, written from
  the public description of it: ADPCM samples, 4.12 pitch, ADSR envelopes.
- `native/core.c` is the libretro side. The game's own loop runs on a thread of its own
  and is let through once for each frame RetroArch asks for.

Three times 320 x 240, not the 3.2 that would fill a 1024 x 768 screen, because a tile
has to be a whole number of pixels (48).

## Pictures

`tools/build_assets.py` cuts every sheet in `art/raw` at three times the game's own
scale: 2,113 pictures, 16 bits a pixel, 0 for see-through, written back to back into one
file that the core maps into memory. The file carries a stamp, and the core refuses a
file that does not match the table it was compiled with.

The image AI does not keep to a grid exactly. The cutter finds each figure in its cell,
and for sheets where rows drift it first moves each row back to the pitch that was asked
for. Characters are cut at 0.7 of the size they were first drawn at, so rooms feel
larger; things that mark where something is in play (nests, pickups, bosses, hazards)
keep their size, because the play code measures in pixels.

## The Warden's walk

The first walk sheet drew half a stride twice in the three side views: the near leg was
never behind him. A second sheet, asked for with each column's legs spelt out, had the
full stride but came back with a magenta cast over the whole figure.
`tools/walk_sheet.py` keeps the new drawing and moves its colours back. The two standing
columns are the same drawing in both sheets, so they give about 150,000 pairs of tinted
and true colour, pixel for pixel. A smooth colour map is fitted to the pairs and applied
to the figure. No pixel is drawn by the script.

The walk pictures follow the ground covered, six every 38 pixels, and not a clock. On a
clock he slid.

## Smooth movement

Positions always carried eight fraction bits that a 320 x 240 picture could not show, so
things moved three screen pixels at a time. The fraction now reaches the renderer, which
places each picture at `x * 3 + fraction * 3 / 256`. The camera used for drawing follows
the Warden's full position, while the camera the play code reads stays in whole pixels,
so play is unchanged.

## Things that bit

- **Signed char.** Plain `char` is signed on the machine the play code was first written
  for and unsigned on 32-bit ARM. The build sets `-fsigned-char`, with `-fwrapv` and
  `-fno-strict-aliasing`, so the arithmetic is the same everywhere.
- **A 16-bit walk counter.** It was never reset and turned negative nine minutes into a
  game. The remainder then picked pictures from before the walk row, and walking up read
  memory before the picture table. The renderer now refuses any picture number outside
  the table and names it.
- **Loudness.** The emulator the sound was first judged through played the chip at three
  quarters. Without the same factor the native build was 1.34 times as loud and clipped.
- **Do not rebuild the core while something is running it.** The linker rewrites the
  file under the running process.

## How it is checked

- `harness/tests.py`: eight-way movement and aim in all 64 pairs, equal speed in every
  direction, walls, the same seed giving the same game twice, and every floor proved
  finishable by the level tool.
- `harness/bot.py`: a newcomer bot. Seed 1 at skill 0.4 clears all 21 floors and seven
  bosses in 81,541 frames with four deaths.
- Same game on two processors. With `DH_DEMO`, `DH_TRACE` and `DH_SHOT` the ARM build on
  the cabinet and the x86-64 build give the same checksum on every frame and the same
  picture, byte for byte.
- Against the earlier PlayStation build, before it was retired: the bot played that
  build and the same stick movements were fed to this one, compared after every loop of
  the game. 83,575 loops from thirteen starts across all seven worlds, none differ.

## Speed

The worst frame the design allows (64 enemies, a boss, 12 nests, 160 shots, every tile
redrawn) took 14 ms on one core of the cabinet and 5.9 ms on three, which is why drawing
is in three bands. The real game there runs at 60 frames a second and spends 2.5 to
2.8 ms of each frame on the game and the drawing. The first ten seconds hold one pause
of about a quarter of a second while the pictures are first read.
