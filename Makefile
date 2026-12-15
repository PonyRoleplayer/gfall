# The gfall engine: a 3D engine for Windows 98 on period hardware (a
# Pentium MMX 233, a Voodoo 1 over Glide 2, an AWE64), built from Linux.
# It has no game: a game is a folder under src/game/ and a program under
# apps/ (docs/architecture.md). Daggerfall, its first game, lives on the
# branch `dagger`; a blank game to start from on the branch `Pony98`.
#
# make                 the checks, the engine's host tests, the engine
#                      cross-built for the target, SPINTRI's disc, and
#                      PONY98, the blank game (docs/pony98.md), and its disc
# make pony98-check    PONY98.EXE built and checked, and the game's host test
# make hostcheck       the engine's tests on the host: no Windows, no Glide
# make engine-check    every engine file built for the target, its code scanned
#
# SPINTRI.EXE is the Glide text demo: mount build/spintri.iso and run
# D:\SPINTRI.EXE. PONY98.EXE is the blank game: build/pony98.iso, D:\PONY98.EXE. The guest needs the 3dfx Voodoo Graphics driver
# (glide2x.dll), loaded at runtime; do not copy it onto a disc. Escape quits.
#
# Tools: sh tools/check-deps
#        i686-w64-mingw32-gcc, i686-w64-mingw32-objdump
#        (gcc-mingw-w64-i686), xorriso, file, and a native gcc for hostcheck.
# glide2x.dll is loaded at runtime. The driver export has no @N suffix,
# and a static import of grBufferClear@12 will not start.

CC := i686-w64-mingw32-gcc
OBJDUMP := i686-w64-mingw32-objdump
XORRISO := xorriso

BUILD_STAMP := $(shell date +%Y-%m-%dT%H:%M:%S)

CFLAGS := -std=gnu90 -Wall -Wextra -O2 \
	-march=pentium-mmx -mfpmath=387 -mno-sse \
	-fno-stack-protector -fno-asynchronous-unwind-tables -mno-stack-arg-probe \
	-DWINVER=0x0400 -D_WIN32_WINNT=0x0400 -D__WIN32__ \
	-Isrc -Ithird_party/glide2/include

LDFLAGS := -nostdlib \
	-Wl,--subsystem,windows:4.0 \
	-Wl,--major-os-version,4,--minor-os-version,0 \
	-Wl,--major-subsystem-version,4,--minor-subsystem-version,0 \
	-Wl,--disable-dynamicbase,--disable-nxcompat \
	-Wl,--disable-stdcall-fixup \
	-Wl,-e,_WinMainCRTStartup \
	-Wl,-s

HOST_CC := gcc
HOST_CFLAGS := -std=gnu90 -Wall -Wextra -O2 -DDF_HOST -Isrc

# The engine that hostcheck runs: plain C, no Win32 or Glide.
ENGINE_HOST_SRC := \
	src/engine/core/cpu.c \
	src/engine/core/view.c \
	src/engine/core/mem.c \
	src/engine/core/log.c \
	src/engine/core/prof.c \
	src/engine/ui/cmd.c \
	src/engine/ui/pic.c \
	src/engine/ui/packview.c \
	src/engine/ui/rpgview.c \
	src/engine/platform/fs.c \
	src/engine/platform/keyname.c \
	src/engine/assets/vfs.c \
	src/engine/assets/loader.c \
	src/engine/assets/recfile.c \
	src/engine/scene/scene.c \
	src/engine/scene/scenecull.c \
	src/engine/scene/sceneocc.c \
	src/engine/scene/sceneface.c \
	src/engine/scene/sceneseam.c \
	src/engine/scene/pack.c \
	src/engine/scene/rpg.c \
	src/engine/scene/light.c \
	src/engine/scene/lightpic.c \
	src/engine/scene/lightcut.c \
	src/engine/scene/lightstream.c \
	src/engine/scene/clock.c \
	src/engine/scene/daylight.c \
	src/engine/scene/weather.c \
	src/engine/scene/collide.c \
	src/engine/scene/body.c \
	src/engine/scene/walker.c \
	src/engine/scene/interact.c \
	src/engine/scene/keep.c \
	src/engine/scene/entity.c \
	src/engine/scene/stream.c \
	src/engine/scene/automap.c \
	src/engine/scene/spawn.c \
	src/engine/scene/ent.c \
	src/engine/world/land.c \
	src/engine/world/picpool.c \
	src/engine/world/world.c \
	src/engine/sound/mixer.c \
	src/engine/sound/audio.c \
	src/engine/sound/sound.c \
	src/engine/sound/music.c \
	src/engine/sound/ambience.c \
	src/engine/gfx/camera.c \
	src/engine/gfx/rig.c \
	src/engine/gfx/mip.c \
	src/engine/gfx/pace.c \
	src/engine/gfx/texres.c \
	src/engine/gfx/drawpics.c

# The rest of the engine: the window, the card, the screen.
ENGINE_SRC := $(ENGINE_HOST_SRC) \
	src/engine/platform/win32.c \
	src/engine/platform/input.c \
	src/engine/platform/winmm.c \
	src/engine/gfx/glide.c \
	src/engine/gfx/glideopen.c \
	src/engine/gfx/glidetex.c \
	src/engine/gfx/glidedraw.c \
	src/engine/gfx/texcache.c \
	src/engine/gfx/draw.c \
	src/engine/gfx/drawmodel.c \
	src/engine/gfx/drawflat.c \
	src/engine/gfx/drawlight.c \
	src/engine/gfx/drawsky.c \
	src/engine/gfx/drawdiag.c \
	src/engine/gfx/drawuse.c \
	src/engine/gfx/sky.c \
	src/engine/gfx/gfx.c \
	src/engine/ui/hud.c \
	src/engine/ui/font.c \
	src/engine/ui/console.c \
	src/engine/ui/concmds.c \
	src/engine/ui/conworld.c \
	src/engine/ui/shot.c \
	src/engine/ui/build.c

ENGINE_HEADERS := $(wildcard src/engine/*/*.h)

# The engine built for the target, a file at a time (engine-check). A game's
# program links these sources itself; this proves each one builds for the
# 233 and scans its code. libgcc's stack probe on, as a program's entry needs
# (Win98 commits 4 KB of stack at a time).
ENGINE_OBJ := $(patsubst src/engine/%.c,build/engine/%.o,$(ENGINE_SRC))

# The engine's host tests (docs/architecture.md, Tests).
HOSTCHECK_SRC := tests/hostcheck.c tests/check_engine.c tests/check_openworld.c tests/check_util.c tests/host_card.c

.PHONY: all check clean hostcheck engine-check pony98 pony98-check deps deps-host layers

# A bare make builds everything; deps alone is the first rule below.
.DEFAULT_GOAL := all

# The instructions a P55C lacks: SSE, the P6's cmov and fcomi, and the Athlon's and the P3's MMX extensions.
define insn_check
	! $(OBJDUMP) -d $(1) | grep -E -i -q '(^|[[:space:]])(cmov|fcmov|fucomi|fcomi|movaps|movss|addps|xmm)[[:digit:]]*'
	! $(OBJDUMP) -d $(1) | grep -E -i -q '[[:space:]](pshufw|pavgb|pavgw|pmaxub|pminub|pmaxsw|pminsw|psadbw|pmulhuw|pextrw|pinsrw|pmovmskb|movntq|maskmovq|sfence|lfence|mfence|prefetch[a-z0-9]*|femms|pf[a-z0-9]+|pi2f[dw]|pavgusb|pmulhrw|pswapd)([[:space:]]|$$)'
endef

# A Windows 98 program: PE32, an 80386 GUI, subsystem 4.0, KERNEL32 and
# USER32 alone, Glide loaded at runtime, and no instruction a P55C lacks.
define pe_check
	file $(1) | grep -q 'PE32'
	file $(1) | grep -q '80386'
	file $(1) | grep -q 'GUI'
	$(OBJDUMP) -p $(1) > $(2)
	grep -q 'MajorOSystemVersion[[:space:]]*4' $(2)
	grep -q 'MinorOSystemVersion[[:space:]]*0' $(2)
	grep -q 'MajorSubsystemVersion[[:space:]]*4' $(2)
	grep -q 'MinorSubsystemVersion[[:space:]]*0' $(2)
	grep -q 'Subsystem[[:space:]]*00000002' $(2)
	awk 'BEGIN{bad=0} /^[[:space:]]*DLL Name:/{name=$$3; if (name!="KERNEL32.dll" && name!="USER32.dll") {print "unexpected import", name; bad=1}} END{exit bad}' $(2)
	grep -q 'LoadLibraryA' $(2)
	grep -q 'GetProcAddress' $(2)
	! grep -q 'glide2x.dll' $(2)
	$(call insn_check,$(1))
endef

deps: layers
	sh tools/check-deps

deps-host: layers
	sh tools/check-deps host

layers:
	sh tools/check-layers

all: deps check build/spintri.iso hostcheck engine-check pony98-check build/pony98.iso

build/SPINTRI.EXE: apps/spintri/main.c third_party/glide2/include/glide.h | deps
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ apps/spintri/main.c -luser32 -lkernel32 -lgcc

check: build/SPINTRI.EXE
	$(call pe_check,build/SPINTRI.EXE,build/spintri.dump)

build/cdroot/SPINTRI.EXE: build/SPINTRI.EXE
	mkdir -p build/cdroot
	cp build/SPINTRI.EXE $@

build/spintri.iso: build/cdroot/SPINTRI.EXE | deps
	$(XORRISO) -as mkisofs -o $@ -V SPINTRI -J -iso-level 1 build/cdroot

build/hostcheck: $(HOSTCHECK_SRC) tests/check_util.h $(ENGINE_HOST_SRC) $(ENGINE_HEADERS) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ $(HOSTCHECK_SRC) $(ENGINE_HOST_SRC)

# The real input.c against a small Win32 stand-in (docs/input.md): hostcheck proper does not build input.c.
build/input-check: tests/check_input.c tests/input_win32/windows.h src/engine/platform/input.c src/engine/platform/keyname.c src/engine/core/view.c | deps-host
	mkdir -p build
	$(HOST_CC) -std=gnu90 -Wall -Wextra -Werror -DDF_HOST -Itests/input_win32 -Isrc -o $@ tests/check_input.c src/engine/platform/input.c src/engine/platform/keyname.c src/engine/core/view.c

hostcheck: build/hostcheck build/input-check
	./build/hostcheck
	./build/input-check

build/engine/%.o: src/engine/%.c $(ENGINE_HEADERS) Makefile | deps
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -mstack-arg-probe -DBUILD_STAMP='"$(BUILD_STAMP)"' -c -o $@ $<

engine-check: $(ENGINE_OBJ)
	$(call insn_check,$(ENGINE_OBJ))
	$(OBJDUMP) -d $(ENGINE_OBJ) > build/engine.code
	sh tools/check-stack-probes build/engine.code

# Pony98, the blank game (docs/pony98.md): its folder and its program, on the engine whole.
PONY98_SRC := src/game/pony98/places/plain.c src/game/pony98/play/game.c
PONY98_HEADERS := $(wildcard src/game/pony98/*/*.h)

build/PONY98.EXE: apps/pony98/main.c $(PONY98_SRC) $(PONY98_HEADERS) $(ENGINE_SRC) $(ENGINE_HEADERS) Makefile third_party/glide2/include/glide.h | deps
	mkdir -p build
	$(CC) $(CFLAGS) -mstack-arg-probe -DBUILD_STAMP='"$(BUILD_STAMP)"' $(LDFLAGS) -o $@ apps/pony98/main.c $(PONY98_SRC) $(ENGINE_SRC) -luser32 -lkernel32 -lgcc

build/pony98-host: tests/check_pony98.c tests/check_util.c tests/host_card.c $(PONY98_SRC) $(PONY98_HEADERS) $(ENGINE_HOST_SRC) $(ENGINE_HEADERS) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ tests/check_pony98.c tests/check_util.c tests/host_card.c $(PONY98_SRC) $(ENGINE_HOST_SRC)

pony98: build/PONY98.EXE

pony98-check: build/PONY98.EXE build/pony98-host
	$(call pe_check,build/PONY98.EXE,build/pony98.dump)
	$(OBJDUMP) -d build/PONY98.EXE > build/pony98.code
	sh tools/check-stack-probes build/pony98.code
	./build/pony98-host

build/pony98root/PONY98.EXE: build/PONY98.EXE
	mkdir -p build/pony98root
	cp build/PONY98.EXE $@

build/pony98.iso: build/pony98root/PONY98.EXE | deps
	$(XORRISO) -as mkisofs -o $@ -V PONY98 -J -iso-level 1 build/pony98root

clean:
	rm -rf build
