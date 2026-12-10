# SPINTRI.EXE: extruded Glide 2 text for Windows 98 and a Voodoo 1.
# GFALL.EXE: Privateer's Hold, mouse look, WASD, Q up, E down.
# RENDERFALL.EXE: ARCH3D model list.
# LEVELFALL.EXE: indoor and outdoor place list. Fly through one.
# DATFALL.EXE: record-file viewer. DATA\MAIN.DAT, or a file you open.
# PONY97.EXE: optional embedded-model turntable; no game data.
# make
# Mount build/spintri.iso and run D:\SPINTRI.EXE, or mount build/gfall.iso
# and run D:\GFALL.EXE. The disc is the executables only.
# ARENA2 stays beside them on the machine. It is not copied onto the disc.
# The guest needs the 3dfx Voodoo Graphics driver (glide2x.dll). Escape quits.
# Do not copy glide2x.dll onto either disc. The system driver is the one
# that draws the 3dfx splash.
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

# Sources by layer (docs/architecture.md). A file includes only its own
# layer and those listed before it: the engine; then Daggerfall's
# formats, tables, places and play (its game and its player); then the
# programs in apps/.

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

# Daggerfall's files, read.
FORMATS_SRC := \
	src/game/dagger/formats/bsa.c \
	src/game/dagger/formats/arch3d.c \
	src/game/dagger/formats/texture.c \
	src/game/dagger/formats/palette.c \
	src/game/dagger/formats/fnt.c \
	src/game/dagger/formats/rdb.c \
	src/game/dagger/formats/rmb.c \
	src/game/dagger/formats/dungeon.c \
	src/game/dagger/formats/bind.c \
	src/game/dagger/formats/worldmap.c \
	src/game/dagger/formats/skyfile.c \
	src/game/dagger/formats/sndfile.c \
	src/game/dagger/formats/hmi.c \
	src/game/dagger/formats/img.c \
	src/game/dagger/formats/cif.c \
	src/game/dagger/formats/smallfont.c \
	src/game/dagger/formats/textrsc.c \
	src/game/dagger/formats/factionfile.c \
	src/game/dagger/formats/faces.c \
	src/game/dagger/formats/biog.c \
	src/game/dagger/formats/classcfg.c \
	src/game/dagger/formats/namegen.c \
	src/game/dagger/formats/spells.c \
	src/game/dagger/formats/vid.c \
	src/game/dagger/formats/flc.c

# Daggerfall's rules for dressing a place.
TABLES_SRC := \
	src/game/dagger/tables/maindat.c \
	src/game/dagger/tables/settings.c \
	src/game/dagger/tables/lists.c \
	src/game/dagger/tables/itemdefs.c \
	src/game/dagger/tables/classic.c \
	src/game/dagger/tables/classic_enemies.c \
	src/game/dagger/tables/classic_careers.c \
	src/game/dagger/tables/classic_items.c \
	src/game/dagger/tables/classic_town.c \
	src/game/dagger/tables/classic_magic.c \
	src/game/dagger/tables/classic_quests.c \
	src/game/dagger/tables/calendar.c \
	src/game/dagger/tables/careers.c \
	src/game/dagger/tables/items.c \
	src/game/dagger/tables/commerce.c \
	src/game/dagger/tables/diseases.c \
	src/game/dagger/tables/guilds.c \
	src/game/dagger/tables/magic.c \
	src/game/dagger/tables/names.c \
	src/game/dagger/tables/quests.c \
	src/game/dagger/tables/swaps.c \
	src/game/dagger/tables/moons.c \
	src/game/dagger/tables/enemies.c \
	src/game/dagger/tables/combatdefs.c \
	src/game/dagger/tables/forecast.c \
	src/game/dagger/tables/traveldefs.c \
	src/game/dagger/tables/sounds.c

# A place built from the files: a Level the engine draws.
PLACES_SRC := \
	src/game/dagger/places/world.c \
	src/game/dagger/places/worldpics.c \
	src/game/dagger/places/worldblocks.c \
	src/game/dagger/places/worldfoes.c \
	src/game/dagger/places/worldlights.c \
	src/game/dagger/places/doors.c \
	src/game/dagger/places/entbuild.c \
	src/game/dagger/places/wild.c \
	src/game/dagger/places/wildland.c \
	src/game/dagger/places/wildtown.c \
	src/game/dagger/places/props.c \
	src/game/dagger/places/wildflora.c \
	src/game/dagger/places/people.c \
	src/game/dagger/places/peopletalk.c \
	src/game/dagger/places/terrain.c \
	src/game/dagger/places/wres.c \
	src/game/dagger/places/dunstream.c \
	src/game/dagger/places/travel.c \
	src/game/dagger/places/town.c

DAGGER_SRC := $(FORMATS_SRC) $(TABLES_SRC) $(PLACES_SRC)

# What the game borrows of Daggerfall's own presentation: the classic maps, the TEXT.RSC macros and the
# canvas and widgets they draw with. Plain C, drawing nothing and reaching no card.
PLAY_SRC := \
	src/game/dagger/play/ui/canvas.c \
	src/game/dagger/play/ui/ui.c \
	src/game/dagger/play/travel/travelmap.c \
	src/game/dagger/play/travel/townmap.c \
	src/game/dagger/play/travel/dunmap.c \
	src/game/dagger/play/travel/marker.c \
	src/game/dagger/play/ui/words.c

# GFALL: original gameplay and the streamed world.
GFALL_GAME_SRC := \
	src/game/dagger/formats/formats.c \
	src/game/dagger/formats/qbn.c \
	src/game/dagger/formats/book.c \
	src/game/dagger/formats/lore.c \
	src/game/dagger/formats/interior.c \
	src/game/dagger/tables/tables.c \
	src/game/dagger/tables/shopdefs.c \
	src/game/dagger/tables/datedefs.c \
	src/game/dagger/tables/holidaydefs.c \
	src/game/dagger/tables/doordefs.c \
	src/game/dagger/tables/progressdefs.c \
	src/game/dagger/tables/magicdefs.c \
	src/game/dagger/places/place.c \
	src/game/dagger/play/state.c \
	src/game/dagger/play/gamelists.c \
	src/game/dagger/play/objects.c \
	src/game/dagger/play/people/standing.c \
	src/game/dagger/play/people/trade.c \
	src/game/dagger/play/people/shelf.c \
	src/game/dagger/play/people/market.c \
	src/game/dagger/play/people/bank.c \
	src/game/dagger/play/people/lodging.c \
	src/game/dagger/play/people/law.c \
	src/game/dagger/play/people/guild.c \
	src/game/dagger/play/people/politics.c \
	src/game/dagger/play/people/events.c \
	src/game/dagger/play/people/eventstown.c \
	src/game/dagger/play/people/chatter.c \
	src/game/dagger/play/people/talkevents.c \
	src/game/dagger/play/people/hours.c \
	src/game/dagger/play/people/entry.c \
	src/game/dagger/play/magic/potion.c \
	src/game/dagger/play/magic/spellshop.c \
	src/game/dagger/play/magic/spellmaker.c \
	src/game/dagger/play/magic/itemmaker.c \
	src/game/dagger/play/magic/enchant.c \
	src/game/dagger/play/quests/quest.c \
	src/game/dagger/play/quests/binding.c \
	src/game/dagger/play/quests/resources.c \
	src/game/dagger/play/quests/journal.c \
	src/game/dagger/play/quests/notes.c \
	src/game/dagger/play/quests/machine.c \
	src/game/dagger/play/quests/events.c \
	src/game/dagger/play/quests/persist.c \
	src/game/dagger/play/magic/magicitem.c \
	src/game/dagger/play/people/steal.c \
	src/game/dagger/play/people/names.c \
	src/game/dagger/play/people/talk.c \
	src/game/dagger/play/people/face.c \
	src/game/dagger/play/people/talkwin.c \
	src/game/dagger/play/items/inventory.c \
	src/game/dagger/play/items/describe.c \
	src/game/dagger/play/magic/spellbook.c \
	src/game/dagger/play/items/possessions/possessions.c \
	src/game/dagger/play/items/possessions/services.c \
	src/game/dagger/play/items/possessions/spellbook.c \
	src/game/dagger/play/items/possessions/alchemist.c \
	src/game/dagger/play/items/possessions/makers.c \
	src/game/dagger/play/items/possessions/inventory.c \
	src/game/dagger/play/items/possessions/sheet.c \
	src/game/dagger/play/items/possessions/reading.c \
	src/game/dagger/play/items/possessions/logbook.c \
	src/game/dagger/play/items/possessions/dialogs.c \
	src/game/dagger/play/save/save.c \
	src/game/dagger/play/character/vitals.c \
	src/game/dagger/play/combat/anim.c \
	src/game/dagger/play/combat/combat.c \
	src/game/dagger/play/cheats.c \
	src/game/dagger/play/character/rest.c \
	src/game/dagger/play/combat/foegear.c \
	src/game/dagger/play/combat/weapon.c \
	src/game/dagger/play/combat/dungeon.c \
	src/game/dagger/play/combat/blows.c \
	src/game/dagger/play/combat/motor.c \
	src/game/dagger/play/combat/ai.c \
	src/game/dagger/play/travel/actions.c \
	src/game/dagger/play/character/progress.c \
	src/game/dagger/play/character/survival.c \
	src/game/dagger/play/character/death.c \
	src/game/dagger/play/combat/encounter.c \
	src/game/dagger/play/magic/magic.c \
	src/game/dagger/play/magic/casting.c \
	src/game/dagger/play/travel/travel.c \
	src/game/dagger/play/travel/journey.c \
	src/game/dagger/play/items/ground.c \
	src/game/dagger/play/travel/maps.c \
	src/game/dagger/play/magic/magiccmd.c \
	src/game/dagger/play/character/ailments.c \
	src/game/dagger/play/character/curse.c \
	src/game/dagger/play/travel/doors.c \
	src/game/dagger/play/input/steer.c \
	src/game/dagger/play/ui/hud.c \
	src/game/dagger/play/ui/screen.c \
	src/game/dagger/play/ui/movie.c \
	src/game/dagger/play/ui/msg.c \
	src/game/dagger/play/character/kit.c \
	src/game/dagger/play/config.c \
	src/game/dagger/play/moonsky.c \
	src/game/dagger/play/outdoors.c \
	src/game/dagger/play/input/controls.c \
	src/game/dagger/play/save/files.c \
	src/game/dagger/play/ui/options.c \
	src/game/dagger/play/character/chargen.c \
	src/game/dagger/play/input/move.c \
	src/game/dagger/play/input/steps.c \
	src/game/dagger/play/noises.c \
	src/game/dagger/play/input/activate.c \
	src/game/dagger/play/play.c

GFALL_HEADERS := $(wildcard src/game/dagger/*/*.h src/game/dagger/play/*/*.h src/game/dagger/play/items/possessions/*.h apps/gfall/*.h apps/gfall/*/*.h)

GFALL_APP_SRC := \
	apps/gfall/boot.c \
	apps/gfall/buildings/buildings.c \
	apps/gfall/buildings/hooks.c \
	apps/gfall/people/people.c \
	apps/gfall/people/services.c \
	apps/gfall/people/street.c \
	apps/gfall/people/overheard.c \
	apps/gfall/people/hooks.c \
	apps/gfall/quests/hooks.c \
	apps/gfall/screen/screen.c \
	apps/gfall/screen/screenart.c \
	apps/gfall/screen/chargenpages.c \
	apps/gfall/screen/panels.c \
	apps/gfall/screen/maps.c \
	apps/gfall/screen/overlays.c \
	apps/gfall/screen/possessions.c \
	apps/gfall/screen/pageart.c \
	apps/gfall/screen/doll.c \
	apps/gfall/screen/packpages.c \
	apps/gfall/screen/bookpages.c \
	apps/gfall/screen/talkpages.c \
	apps/gfall/screen/makerpages.c \
	apps/gfall/screen/hudmarks.c \
	apps/gfall/screen/hooks.c \
	apps/gfall/world/world.c \
	apps/gfall/world/eventmood.c \
	apps/gfall/world/art.c \
	apps/gfall/world/piles.c \
	apps/gfall/world/arrows.c \
	apps/gfall/world/summon.c \
	apps/gfall/world/transport.c \
	apps/gfall/world/hooks.c

GFALL_SRC := apps/gfall/main.c apps/gfall/screen/ship.c $(GFALL_APP_SRC) $(GFALL_GAME_SRC) $(ENGINE_SRC) $(DAGGER_SRC) $(PLAY_SRC)

# RENDERFALL shows models alone: the readers they need and no place.
RENDER_SRC := apps/renderfall/main.c $(ENGINE_SRC) \
	src/game/dagger/formats/bsa.c \
	src/game/dagger/formats/arch3d.c \
	src/game/dagger/formats/texture.c \
	src/game/dagger/formats/palette.c

# LEVELFALL draws with the engine's own face, not FONT0000.FNT.
LEVEL_SRC := apps/levelfall/main.c $(ENGINE_SRC) \
	$(filter-out src/game/dagger/formats/fnt.c,$(DAGGER_SRC))

# PONY97 embeds its generated model and links the engine alone.
PONY97_SRC := apps/pony97/main.c $(ENGINE_SRC)

HOST_SRC := $(ENGINE_HOST_SRC) \
	$(filter-out src/game/dagger/formats/fnt.c,$(DAGGER_SRC)) $(PLAY_SRC)

# The gfall game and its seam, without the Win32 entry. Hostcheck links these.
GFALL_HOST_SRC := $(GFALL_APP_SRC) $(GFALL_GAME_SRC)

.PHONY: all check clean hostcheck datacheck renderfall-check levelfall-check datfall-check fallkit fallkit-check pony97-check pony97-iso gfall gfall-check gfall-host deps deps-host layers

# A bare make builds everything; deps alone is the first rule below.
.DEFAULT_GOAL := all

# The rules every executable must pass: a PE32 80386 GUI program for
# Windows 4.0 (95, 98, NT4), importing only KERNEL32 and USER32, binding
# glide2x.dll at runtime, with no P6 or SSE instruction.
#
# The last line refuses what a Pentium MMX (P55C) does not have but that
# works on MMX registers, so the xmm test alone misses it: SSE's integer
# additions (pshufw, pavgb ... maskmovq), the fences and prefetch, and
# AMD's 3DNow (femms, pf*, pi2f*, pavgusb, pmulhrw, pswapd). A mnemonic
# is matched only between whitespace, in objdump's instruction column,
# so a symbol such as <_pfadd_x> does not trip it. Proven on a test
# object holding each of them; the P55C's own MMX passes.
# $(call pe_check,EXE,DUMP)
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
	! $(OBJDUMP) -d $(1) | grep -E -i -q '(^|[[:space:]])(cmov|fcmov|fucomi|fcomi|movaps|movss|addps|xmm)[[:digit:]]*'
	! $(OBJDUMP) -d $(1) | grep -E -i -q '[[:space:]](pshufw|pavgb|pavgw|pmaxub|pminub|pmaxsw|pminsw|psadbw|pmulhuw|pextrw|pinsrw|pmovmskb|movntq|maskmovq|sfence|lfence|mfence|prefetch[a-z0-9]*|femms|pf[a-z0-9]+|pi2f[dw]|pavgusb|pmulhrw|pswapd)([[:space:]]|$$)'
endef

deps: layers
	sh tools/check-deps

deps-host: layers
	sh tools/check-deps host

layers:
	sh tools/check-layers

all: deps check build/spintri.iso gfall-check renderfall-check levelfall-check datfall-check fallkit-check build/gfall.iso pony97-iso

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

build/hostcheck: tests/hostcheck.c tests/check_engine.c tests/check_dagger.c tests/check_maps.c tests/check_game.c tests/check_state.c tests/check_standing.c tests/check_events.c tests/check_chatter.c tests/check_talkevents.c tests/check_trade.c tests/check_shelf.c tests/check_market.c tests/check_bank.c tests/check_lodging.c tests/check_law.c tests/check_talk.c tests/check_steal.c tests/check_names.c tests/check_guild.c tests/check_potion.c tests/check_spellshop.c tests/check_magicitem.c tests/check_quest.c tests/check_entry.c tests/check_talkwin.c tests/check_ui.c tests/check_combat.c tests/check_doors.c tests/check_actions.c tests/check_progress.c tests/check_survival.c tests/check_encounter.c tests/check_magic.c tests/check_curse.c tests/check_world.c tests/check_streetlife.c tests/check_util.c tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC) $(GFALL_HEADERS) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ tests/hostcheck.c tests/check_engine.c tests/check_dagger.c tests/check_maps.c tests/check_game.c tests/check_state.c tests/check_standing.c tests/check_events.c tests/check_chatter.c tests/check_talkevents.c tests/check_trade.c tests/check_shelf.c tests/check_market.c tests/check_bank.c tests/check_lodging.c tests/check_law.c tests/check_talk.c tests/check_steal.c tests/check_names.c tests/check_guild.c tests/check_potion.c tests/check_spellshop.c tests/check_magicitem.c tests/check_quest.c tests/check_entry.c tests/check_talkwin.c tests/check_ui.c tests/check_combat.c tests/check_doors.c tests/check_actions.c tests/check_progress.c tests/check_survival.c tests/check_encounter.c tests/check_magic.c tests/check_curse.c tests/check_world.c tests/check_streetlife.c tests/check_util.c tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC)

# The gfall sums and one walk in the hold, without the rest of hostcheck.
build/gfall-host: tests/check_game.c tests/check_state.c tests/check_standing.c tests/check_events.c tests/check_chatter.c tests/check_talkevents.c tests/check_trade.c tests/check_shelf.c tests/check_market.c tests/check_bank.c tests/check_lodging.c tests/check_law.c tests/check_talk.c tests/check_steal.c tests/check_names.c tests/check_guild.c tests/check_potion.c tests/check_spellshop.c tests/check_magicitem.c tests/check_quest.c tests/check_entry.c tests/check_talkwin.c tests/check_ui.c tests/check_combat.c tests/check_doors.c tests/check_actions.c tests/check_progress.c tests/check_survival.c tests/check_encounter.c tests/check_magic.c tests/check_curse.c tests/check_world.c tests/check_streetlife.c tests/check_util.c tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC) $(GFALL_HEADERS) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -DGFALL_HOST_MAIN -o $@ tests/check_game.c tests/check_state.c tests/check_standing.c tests/check_events.c tests/check_chatter.c tests/check_talkevents.c tests/check_trade.c tests/check_shelf.c tests/check_market.c tests/check_bank.c tests/check_lodging.c tests/check_law.c tests/check_talk.c tests/check_steal.c tests/check_names.c tests/check_guild.c tests/check_potion.c tests/check_spellshop.c tests/check_magicitem.c tests/check_quest.c tests/check_entry.c tests/check_talkwin.c tests/check_ui.c tests/check_combat.c tests/check_doors.c tests/check_actions.c tests/check_progress.c tests/check_survival.c tests/check_encounter.c tests/check_magic.c tests/check_curse.c tests/check_world.c tests/check_streetlife.c tests/check_util.c tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC)

gfall-host: build/gfall-host
	./build/gfall-host

hostcheck: build/hostcheck datacheck
	./build/hostcheck

# dfrec, the .DAT tool (docs/data.md): native, from the same code as hostcheck.
build/dfrec: apps/dfrec/main.c tests/host_card.c $(HOST_SRC) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ apps/dfrec/main.c tests/host_card.c $(HOST_SRC)

# MAIN.DAT cooked, dumped to text, built again from the text and merged
# to the same records; the example mods built (finery.txt is the extension
# system's: a setting by name, an id as a product, a declared table), its
# dump built again to the same records; a misspelled field fails with its line.
datacheck: build/dfrec
	mkdir -p build/data
	./build/dfrec import daggerfall/DAGGER/ARENA2 build/data/MAIN.DAT
	./build/dfrec dump build/data/MAIN.DAT > build/data/main.txt
	./build/dfrec build build/data/main.txt build/data/MAIN2.DAT
	./build/dfrec same build/data/MAIN.DAT build/data/MAIN2.DAT
	./build/dfrec build tests/data/goblins.txt build/data/GOBLINS.DAT
	./build/dfrec build tests/data/finery.txt build/data/FINERY.DAT
	./build/dfrec dump build/data/FINERY.DAT > build/data/finery.txt
	grep -q '^\[setting dye_keep_chance\]' build/data/finery.txt
	grep -q '^\[itemgroup 1577\]' build/data/finery.txt
	grep -q '^\[table NOTE NOTE\]' build/data/finery.txt
	./build/dfrec build build/data/finery.txt build/data/FINERY2.DAT
	./build/dfrec dump build/data/FINERY2.DAT > build/data/finery2.txt
	tail -n +2 build/data/finery.txt > build/data/finery.body
	tail -n +2 build/data/finery2.txt | cmp - build/data/finery.body
	! ./build/dfrec build tests/data/misspelled.txt build/data/BAD.DAT 2> build/data/bad.log
	grep -q 'misspelled.txt:4: no such field' build/data/bad.log
	test ! -e build/data/BAD.DAT

# This entry has no CRT to pre-touch the stack. Let GCC's libgcc probe
# grow it a page at a time for large frames (Win98 starts with 4 KB committed).
build/GFALL.EXE: $(GFALL_SRC) Makefile third_party/glide2/include/glide.h $(GFALL_HEADERS) | deps
	mkdir -p build
	$(CC) $(CFLAGS) -mstack-arg-probe -DBUILD_STAMP='"$(BUILD_STAMP)"' $(LDFLAGS) -o $@ $(GFALL_SRC) -luser32 -lkernel32 -lgcc

gfall-check: build/GFALL.EXE
	$(call pe_check,build/GFALL.EXE,build/gfall.dump)
	$(OBJDUMP) -d build/GFALL.EXE > build/gfall.code
	sh tools/check-stack-probes build/gfall.code

# The exe alone. gfall-check still runs the PE rules; all is not retargeted.
gfall: build/GFALL.EXE

build/RENDERFALL.EXE: $(RENDER_SRC) third_party/glide2/include/glide.h | deps
	mkdir -p build
	$(CC) $(CFLAGS) -DBUILD_STAMP='"$(BUILD_STAMP)"' $(LDFLAGS) -o $@ $(RENDER_SRC) -luser32 -lkernel32 -lgcc

renderfall-check: build/RENDERFALL.EXE
	$(call pe_check,build/RENDERFALL.EXE,build/renderfall.dump)

build/LEVELFALL.EXE: $(LEVEL_SRC) third_party/glide2/include/glide.h | deps
	mkdir -p build
	$(CC) $(CFLAGS) -DBUILD_STAMP='"$(BUILD_STAMP)"' $(LDFLAGS) -o $@ $(LEVEL_SRC) -luser32 -lkernel32 -lgcc

levelfall-check: build/LEVELFALL.EXE
	$(call pe_check,build/LEVELFALL.EXE,build/levelfall.dump)

# Standalone demo: intentionally bypass deps, whose game-data checks
# belong to GFALL. The default all includes the standalone ISO.
# The compiler/objdump are the same P55C/Win98 tools as the main viewers.
build/PONY97.EXE: $(PONY97_SRC) apps/pony97/pony_model.h third_party/glide2/include/glide.h | layers
	mkdir -p build
	$(CC) $(CFLAGS) -DBUILD_STAMP='"$(BUILD_STAMP)"' $(LDFLAGS) -o $@ $(PONY97_SRC) -luser32 -lkernel32 -lgcc

pony97-check: build/PONY97.EXE
	$(call pe_check,build/PONY97.EXE,build/pony97.dump)

pony97-iso: build/pony97.iso

# A graft with exactly two files prevents other demos, game data or a
# locally installed driver from leaking into this standalone disc.
# The order-only check also validates an existing EXE before packaging.
build/pony97.iso: build/PONY97.EXE docs/pony97.md | pony97-check
	$(XORRISO) -as mkisofs -o $@ -V PONY97 -J -iso-level 1 \
		-graft-points \
		/PONY97.EXE=build/PONY97.EXE \
		/README.TXT=docs/pony97.md

# DATFALL browses MAIN.DAT (docs/data.md). It does not link Glide.
# GDI and comctl32 are LoadLibrary'd, so the import table stays
# KERNEL32 and USER32. The host half lists every chunk's fields, then
# checks a Breton body pixel, the rat's front frame and a dwarven
# weapon colour, without a window.
DAT_SRC := \
	apps/datfall/view.c \
	apps/datfall/books.c \
	apps/datfall/edit.c \
	apps/datfall/pics.c \
	apps/datfall/paper.c \
	apps/datfall/beast.c \
	apps/datfall/made.c \
	apps/datfall/atlas.c \
	apps/datfall/look.c \
	apps/datfall/means.c \
	src/game/dagger/formats/dungeon.c \
	src/game/dagger/formats/worldmap.c \
	src/engine/core/cpu.c \
	src/engine/core/mem.c \
	src/engine/core/log.c \
	src/engine/assets/recfile.c \
	src/engine/assets/vfs.c \
	src/engine/platform/fs.c \
	src/engine/scene/clock.c \
	src/engine/scene/weather.c \
	src/game/dagger/formats/classcfg.c \
	src/game/dagger/formats/namegen.c \
	src/game/dagger/formats/spells.c \
	src/game/dagger/formats/bsa.c \
	src/game/dagger/tables/maindat.c \
	src/game/dagger/tables/settings.c \
	src/game/dagger/tables/lists.c \
	src/game/dagger/tables/itemdefs.c \
	src/game/dagger/tables/classic.c \
	src/game/dagger/tables/classic_enemies.c \
	src/game/dagger/tables/classic_careers.c \
	src/game/dagger/tables/classic_items.c \
	src/game/dagger/tables/classic_town.c \
	src/game/dagger/tables/classic_magic.c \
	src/game/dagger/tables/classic_quests.c \
	src/game/dagger/tables/calendar.c \
	src/game/dagger/tables/careers.c \
	src/game/dagger/tables/items.c \
	src/game/dagger/tables/commerce.c \
	src/game/dagger/tables/diseases.c \
	src/game/dagger/tables/guilds.c \
	src/game/dagger/tables/magic.c \
	src/game/dagger/tables/names.c \
	src/game/dagger/tables/quests.c \
	src/game/dagger/tables/enemies.c \
	src/game/dagger/tables/combatdefs.c \
	src/game/dagger/tables/forecast.c \
	src/game/dagger/formats/texture.c \
	src/game/dagger/formats/palette.c \
	src/game/dagger/formats/img.c \
	src/game/dagger/formats/cif.c \
	src/engine/gfx/mip.c

build/DATFALL.EXE: apps/datfall/main.c $(DAT_SRC) | deps
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ apps/datfall/main.c $(DAT_SRC) -luser32 -lkernel32 -lgcc

build/datfall-host: apps/datfall/check.c $(DAT_SRC) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ apps/datfall/check.c $(DAT_SRC)

datfall-check: build/DATFALL.EXE build/datfall-host
	$(call pe_check,build/DATFALL.EXE,build/datfall.dump)
	./build/datfall-host

# FALLKIT, the construction kit (docs/fallkit.md): a native Linux program over GTK 3, never on a
# disc. Its model (kit*.c, with DATFALL's windowless view.c, books.c, beast.c and made.c) is host C
# like dfrec and is tested with no window on a game folder made under build/fallkit-data with no
# MAIN.DAT, so the cook in memory is tested too. The window is built when GTK 3's development files
# are here (pkg-config gtk+-3.0), else skipped with a note: GTK is optional for make all.
FALLKIT_MODEL := apps/fallkit/kit.c apps/fallkit/kitref.c apps/fallkit/kitpic.c \
	apps/datfall/view.c apps/datfall/books.c apps/datfall/beast.c apps/datfall/made.c
FALLKIT_GUI := apps/fallkit/main.c apps/fallkit/form.c apps/fallkit/wins.c
FALLKIT_HEADERS := apps/fallkit/kit.h apps/fallkit/kitref.h apps/fallkit/kitpic.h
FALLKIT_GTK := $(shell pkg-config --exists gtk+-3.0 2>/dev/null && echo yes)
# GLib's headers need C99; the window files call only the model, which keeps the project's gnu90.
FALLKIT_GTK_CFLAGS := -std=gnu99 -Wall -Wextra -Wno-unused-parameter -O2 -DDF_HOST -Isrc

build/fallkit-host: apps/fallkit/check.c $(FALLKIT_MODEL) $(FALLKIT_HEADERS) tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC) | deps-host
	mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ apps/fallkit/check.c $(FALLKIT_MODEL) tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC)

build/fallkit: $(FALLKIT_GUI) apps/fallkit/gui.h $(FALLKIT_MODEL) $(FALLKIT_HEADERS) tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC) | deps-host
	mkdir -p build
	$(HOST_CC) $(FALLKIT_GTK_CFLAGS) $$(pkg-config --cflags gtk+-3.0) -o $@ $(FALLKIT_GUI) $(FALLKIT_MODEL) tests/host_card.c $(GFALL_HOST_SRC) $(HOST_SRC) $$(pkg-config --libs gtk+-3.0) -lm

fallkit: build/fallkit

# The plugin the test saves, exported as text and built again by dfrec, gives the same records
# (the dumps compared without their # lines and the kit's own picture table, which the text leaves out).
FALLKIT_DUMP_FILTER := grep -v -e '^\#' -e 'KITP' -e '^field = ' -e '^records = '

fallkit-check: build/fallkit-host build/dfrec $(if $(FALLKIT_GTK),build/fallkit)
	rm -rf build/fallkit-data
	mkdir -p build/fallkit-data
	ln -s $(CURDIR)/daggerfall/DAGGER/ARENA2 build/fallkit-data/ARENA2
	./build/fallkit-host
	./build/dfrec build build/fallkit-data/SWORDS.TXT build/fallkit-data/SWORDS2.DAT
	./build/dfrec dump build/fallkit-data/DATA/SWORDS.DAT | $(FALLKIT_DUMP_FILTER) > build/fallkit-data/swords.dump
	./build/dfrec dump build/fallkit-data/SWORDS2.DAT | $(FALLKIT_DUMP_FILTER) > build/fallkit-data/swords2.dump
	cmp build/fallkit-data/swords.dump build/fallkit-data/swords2.dump
	$(if $(FALLKIT_GTK),,@echo "fallkit: GTK 3's development files are not here; the window was not built")

build/gfall.iso: build/GFALL.EXE build/RENDERFALL.EXE build/LEVELFALL.EXE build/DATFALL.EXE build/hostcheck | deps
	./build/hostcheck
	$(XORRISO) -as mkisofs -o $@ -V GFALL -J -relaxed-filenames \
		-graft-points \
		/GFALL.EXE=build/GFALL.EXE \
		/RENDERFALL.EXE=build/RENDERFALL.EXE \
		/LEVELFALL.EXE=build/LEVELFALL.EXE \
		/DATFALL.EXE=build/DATFALL.EXE

clean:
	rm -rf build
