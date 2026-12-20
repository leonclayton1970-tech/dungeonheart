# Dungeonheart

A twin-stick dungeon game for an arcade cabinet, written in C in December 2026.

The deeper you go, the louder it beats. You are the Warden of a keep built over an
imprisoned god. The seal is breaking, so you go down through seven worlds inside the
thing itself, with a living Soulstone called Ash at your side, to stop its heart.

![Title screen](docs/screens/title.png) ![The Forgotten Keep](docs/screens/keep.png)

![The Drowned Temple](docs/screens/temple.png) ![The Infernal Forge](docs/screens/forge.png)

The screens above are from this repository's build.

![Dungeonheart on the cabinet it was written for](docs/screens/cabinet.jpg)

## How it was made

This is a game made by one person and two AIs, in the evenings, for an arcade cabinet at
home.

- **Design.** Leon Clayton wrote the low-level design. It is in `docs/`.
- **Code.** Claude (Anthropic's Claude Code) wrote the game in C: the play code, a
  software renderer that draws 960 x 720, a software sound chip, and the Python tools
  that turn picture sheets, level descriptions and note data into what the game loads.
  There is no game engine and no third-party library in the game. The one file from
  elsewhere is the libretro API header, `native/libretro.h`, which carries its own MIT
  notice from the RetroArch team.
- **Art.** Every sheet in `art/raw` was generated with ChatGPT. The prompts are kept, in
  the order they were sent, in `art/prompts`. Nothing is drawn in code: the tools only
  cut, scale and lay out what came back. One sheet needed more than cutting, the
  Warden's walk, and `tools/walk_sheet.py` says what was done to it and why.
- **Music and sound.** ChatGPT wrote the notes for each world's score as plain note data
  (`art/raw/dh_music_w*.json`). `tools/build_audio.py` arranges them and makes every
  instrument and every effect itself. No recording or sample from anywhere else is used.
- **Testing.** Leon played it on the cabinet and said what was wrong. A bot plays the
  whole game after each change (`harness/bot.py`).

The game began as a program for the first PlayStation, run on the cabinet through an
emulator at 320 x 240. On 20 December 2026 it was rebuilt to run on the cabinet's own
processor at three times the detail, and that build is the game. This repository holds
only that build. `docs/NOTES.md` has the technical decisions worth keeping.

## Playing it

One player, two sticks. Twenty-one floors in seven worlds, each world two floors and a
boss: the Forgotten Keep, the Hollow Crypts, the Fungal Kingdom, the Drowned Temple, the
Infernal Forge, the Living Labyrinth and the Dungeonheart. Three difficulties.

- The left stick walks.
- The right stick fires the way you push it. Hold it.
- Button A sends Ash out to hold a spot and fire where you aim, and calls it back.
- Button B is the pulse, a blast at everything near you. It has to recharge.
- Clear the sealed rooms to win seal fragments. They open the gate to the stair down.
- On the title screen, push left for no music and right to bring it back.

## Building it

Built and tested on Ubuntu 24.04 with GCC 13.3, GNU Make 4.3 and Python 3 with NumPy,
SciPy and Pillow. Linux only: the core uses POSIX threads and `mmap`.

    sudo apt install build-essential python3-numpy python3-scipy python3-pil
    make

About 40 seconds on a desktop PC. The result is two files, and every byte in them is
built from this repository:

    build/dungeonheart_libretro.so   the game, as a libretro core
    build/dungeonheart.dh            its pictures (31 MB)

`make test` runs the checks a machine can run. `make dist` copies the two files to
`dist/`.

## Getting it without building

The [releases page](https://github.com/leonclayton1970-tech/dungeonheart/releases) has the
game built from this repository, for 64-bit Linux PCs and for 32-bit ARM boards with a
Cortex-A7 processor. Each download holds the two files below.

## Running it

The game is a libretro core, so RetroArch gives it the screen, the sound and the sticks.
No console is emulated. Start it with the core and the picture file:

    retroarch -L build/dungeonheart_libretro.so build/dungeonheart.dh

The two files belong together. The core refuses a picture file from another build.

**Sticks and buttons.** The game reads two pads. Pad 1's directions walk and pad 2's
directions aim, which is how a two-stick cabinet panel is wired. On either pad, RetroPad
B, Y or L is the game's Button A, and RetroPad A, X or R2 is its Button B. Start, or any
of those, begins the game. With one gamepad, bind player 2's up, down, left and right to
the right analogue stick in RetroArch's input settings.

**Picture.** The game draws 960 x 720. With `video_scale_integer = "true"` RetroArch
shows it one pixel for one on a 1024 x 768 screen, and at a whole multiple on larger ones.

**On an ARM board.** The cabinet has a four-core Cortex-A7 (32-bit ARM). The simplest
way is to build on a PC, copy the whole folder to the board with `build/` in it, and
compile only the C there:

    rm build/dungeonheart_libretro.so
    make ARCH="-mcpu=cortex-a7 -mfpu=neon-vfpv4"

The board needs GCC and GNU Make (`sudo apt install build-essential`). The picture file
from the PC is used as it is. On the cabinet the game holds 60 frames a
second and spends under 3 ms of each frame working out and drawing it.

**What has been tried.** RetroArch on the cabinet (32-bit ARM Linux), and the headless
host in `harness/` on an x86-64 PC, which loads the same core without RetroArch. The two
builds work out the same game and draw the same picture, checked frame by frame.
RetroArch on a desktop PC, single-gamepad binding, Windows and macOS have not been tried.
If you try one, say how it went.

**Not there yet.** High scores last until the game is closed. There are no save states.

## Test switches

Environment variables, all off unless set. They are read when the game is loaded.

    DH_START_FLOOR=n     begin on floor n, 0 to 20 (floor 2 is the first boss)
    DH_DEMO=1            the game presses its own buttons: through the title, then walks and fires in a slow circle
    DH_TRACE=file        one line a frame with a checksum of the game's state
    DH_SHOT=frame:file   save that frame as a PPM picture
    DH_LOG=file          every ten seconds, how long a frame took and how evenly frames arrived
    DH_THREADS=n         drawing threads (default three on four cores or more)

With `DH_DEMO`, `DH_TRACE` and `DH_SHOT` together, two builds on two kinds of processor
can be shown to work out and draw the same thing. Without RetroArch:

    python3 harness/host.py --frames 600 --shot 300,600 --out build/shots
    python3 harness/bot.py --seed 1        (a newcomer bot plays the whole game)

`make LAST_WORLD=n` builds a game that ends after world n. The title screen's music
switch is remembered in a one-character file beside the picture file.

## What is here

    src        the game: main.c, play.c, boss.c, map.c, snd.c, lib.c, game.h, hw.h
    native     the machine under it: core.c (libretro), gfx.c (renderer), snd.c (sound chip)
    levels     the 21 floors, one Python file a world
    tools      build_assets.py and cut.py (pictures), walk_sheet.py, levels.py, build_audio.py
    harness    host.py (runs the core with no RetroArch), tests.py, bot.py
    art/raw    the picture sheets as generated, and the note data for the seven scores
    art/prompts the prompts, in order
    docs       the low-level design, notes, screenshots

## Licence

The code is MIT (`LICENSE`): everything in `src/`, `native/`, `tools/`, `levels/` and
`harness/`, and the Makefile. The art, the music and the design document are CC BY-NC 4.0
(`LICENSE-ASSETS.md`): share and adapt them, with credit, but not for sale.

## Thanks and notices

The libretro API and RetroArch are the work of the libretro team. The sound chip in
`native/snd.c` and the blending rules in `native/gfx.c` were written from Martin Korth's
public PlayStation specification (psx-spx), because the game's sound and drawing were
first written against that machine.

Dungeonheart is the second game made for this cabinet. The first is
[Cthulhu The Last Thought](https://github.com/leonclayton1970-tech/cthulhu-the-last-thought).
How the cabinet itself was rescued and rebuilt is in
[Cthulhu Arcade](https://github.com/leonclayton1970-tech/cthulhu-arcade).

PlayStation is a trademark of Sony Interactive Entertainment. This is an independent
game. It is not made, licensed or endorsed by Sony, and it contains no code, data or
BIOS from any console.
