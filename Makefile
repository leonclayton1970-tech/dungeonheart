# Dungeonheart: `make` builds the game as a libretro core and its picture file.
#   build/dungeonheart_libretro.so   the game
#   build/dungeonheart.dh            every picture, cut from the sheets in art/raw
# Needs a C compiler, GNU make 4.3 or later, and python3 with numpy, scipy and Pillow. Nothing is downloaded.
#   make test    the acceptance checks a machine can run (harness/tests.py)
#   make dist    the two files copied to dist/, ready to hand to RetroArch
# On a 32-bit ARM board whose plain char is unsigned the code still needs -fsigned-char (set below): the play code
# was first written for a machine where char is signed. ARCH passes processor flags, for example
#   make ARCH="-mcpu=cortex-a7 -mfpu=neon-vfpv4"
CC    ?= cc
ARCH  ?=
GEN   := build/native
LAST_WORLD  ?= 7
START_FLOOR ?= 0
CFLAGS := -DLAST_WORLD=$(LAST_WORLD) -DSTART_FLOOR=$(START_FLOOR) $(ARCH) -O2 -Wall -Wno-misleading-indentation -fPIC -fsigned-char \
          -fno-strict-aliasing -fwrapv -fvisibility=hidden -DNATIVE -Dmain=game_main -I$(GEN) -Isrc -Inative
GAME  := src/main.c src/play.c src/boss.c src/map.c src/lib.c src/snd.c
MADE  := $(GEN)/assets_tab.c build/floors.c build/snd_tab.c
SRC   := $(GAME) $(MADE) native/gfx.c native/snd.c native/core.c native/snd_bin.S

all: build/dungeonheart_libretro.so build/dungeonheart.dh

# pictures: every sheet in art/raw cut, scaled and written as one file, with the table of frames the game reads
$(GEN)/assets_tab.c $(GEN)/assets.h $(GEN)/art.bin &: tools/build_assets.py tools/cut.py $(wildcard art/raw/*.png)
	DH_SCALE=3 python3 -W ignore tools/build_assets.py
build/dungeonheart.dh: $(GEN)/art.bin ; cp $< $@
# floors: levels/*.py carve the rooms; the tool also proves every floor can be finished
build/floors.c: tools/levels.py $(wildcard levels/*.py) ; mkdir -p build && python3 tools/levels.py
# sound: effects, instruments and the seven scores, all made by the tool
build/snd_tab.c build/snd.bin &: tools/build_audio.py $(wildcard art/raw/*.json) ; mkdir -p build && python3 tools/build_audio.py

build/dungeonheart_libretro.so: $(SRC) $(wildcard src/*.h) $(GEN)/assets.h native/libretro.h build/snd.bin
	$(CC) $(CFLAGS) -shared -o $@ $(SRC) -lpthread -Wl,--no-undefined -Wl,-Map,build/dungeonheart.map

test: all ; python3 harness/tests.py
dist: all ; mkdir -p dist && cp build/dungeonheart_libretro.so build/dungeonheart.dh dist/
clean: ; rm -rf build dist
.PHONY: all test dist clean
