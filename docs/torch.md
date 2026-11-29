# A carried torch

An investigation, 2026-11-24: how a torch the player carries could light the dungeon around them on the target machine, at a cost the 233 never notices. Nothing here is built yet. Read this before adding a player light, a Light spell's glow, or anything else that moves a light with the camera.

## What it has to fit

- **The 233.** A frame at 20 fps is 50 ms, and the CPU already spends most of it on transforms, clipping, culling and the game. A torch has to cost tenths of a millisecond at most, with no per-frame allocation, no file reads, and no walk over the world beyond the lights it already walks (`docs/pentium-mmx-performance-audit.md`).
- **The Voodoo 1.**
  - One TMU with 2 MB, so no second texture in the same pass. A second pass costs its whole fill.
  - No triangle setup engine: Glide works out every parameter's gradients on the host and sends each one over PCI. Every parameter added to a triangle (iterated colour, say) costs CPU and bus for every triangle drawn.
  - Fill is the card's tightest budget, and a blended pixel also reads the frame buffer.
- **The look.** Lights far away must stay as they are: the place's own torches, their pools on the walls, their flames. The torch only brightens what is near the player.

## The scene today (what the design leans on)

- **Walls are texture times one colour.** Indoors every model is drawn under one constant colour, the place's ambient (`glide_tint(ambient)` in `draw_frame`, 112 of 255 in a dungeon, `light.c`). Outdoors each face takes its own daylight shade. A triangle carries no colour gradients.
- **Pools are decals.** They are cut at load and drawn with fog off, blended `dst + dst × src` (`docs/lighting.md`). A pool brightens whatever the wall already is.
- **The fog is one 64-entry table.**
  - The card fogs every fogged pixel by its depth (Glide's W, the view-space z in world units, `oow = 1/z` in `drawmodel.c`) through 64 entries at w = 2^(3 + i/4) / (8 - i % 4), four to an octave from 1 to 52,428. Each entry is 8 bits, and the SST-1 blends between the two entries a depth falls between (`df.h`).
  - It fades toward the background colour, black in GFALL.
  - A dungeon at the default far clip of 1400 is clear to 275 units and black at 1100 (`fog_apply`, `df_fog_far`). So the dungeon already darkens with distance from the eye.
- **Sprites are tinted one colour each.**
  - That colour is the ambient raised by the lights around the sprite, worked out at load (`light_sprite_rgb`). Light flats from `TEXTURE.210` are drawn white.
  - Sprites are alpha-tested and write depth, so their order does not change what is drawn: light flats could be drawn as a group of their own.
- **The sky and the pictures.** The sky is drawn with fog off. Pictures are drawn at a W of 1, the table's first entry.

## The ways considered

All costs are estimates from the code and the card's documented behaviour; none is measured on the 233.

| way | per-frame cost | look | verdict |
| --- | --- | --- | --- |
| A pool of decals following the player, cut again each frame | Cutting the faces near the player (30 to 60, an octagon clip each, no shadow rays needed): 0.5 to 1 ms of CPU. A blended pass over much of the near view, perhaps half the screen at 640 × 480: 3 to 6 ms of fill | Right, the same pools as the place's torches | Too dear |
| Per-vertex colour (Gouraud), the torch worked out at each corner | Three more parameters per triangle: their gradients on the host and nine more PCI writes, roughly 2 to 4 ms at 3000 triangles | Wrong on Daggerfall's big faces: a floor quad 512 across with the player in the middle has its corners past the reach, so the floor under the player stays dark | Too dear, and wrong |
| Per-face colour by distance | One distance and one register write a face, 0.1 to 0.3 ms | Blocky: a long floor face is one colour | Only as a hue on top of something else (Colour, below) |
| A second texture or pass, a light map | One more pass, its full fill | Right | Too dear on one TMU |
| Fog to black from the player, the ambient unchanged | Free | Kills lights far away: a pool brightens what the fog left, and black stays black | Rejected (the user's catch) |
| Fog toward a warm colour near the player | Free | Distance stays exact, but near pixels move toward one flat colour: dark texels lift, contrast drops. A glow in the air, not light on a wall | Not a light. Possibly a separate effect |
| **The torch in the fog table, the ambient raised** | **Tens of microseconds** | **Brighter near, exactly as today past the reach** | **Chosen** |

## The way chosen: the torch in the fog table

Fog toward black is not only a darkening. Each pixel comes out as its colour times (1 − f), with f the table's value at that depth: a brightness scale by depth, per pixel, for free. So the torch can be:
1. **The models' ambient raised** to the torch's brightness near the player: A_t = gain × A_n, with A_n the place's ambient (112). The tint register holds at most 255, so the gain is at most 255 / 112, about 2.3.
2. **A table carrying the torch's falloff** on top of the place's own distance fog. At depth w it keeps the share (1 + (gain − 1) × T(w / reach)) / gain of A_t, times today's (1 − f_dist(w)). T is the place's torches' own falloff, `LIGHT_GAIN × (1 − d)²` capped at 1 (`falloff` in `light_internal.h`).
   - At the eye the table keeps all of A_t.
   - Past the reach it keeps A_n / A_t of it, which is A_n: **a wall there is exactly what it is today.**
   - In between it follows the torch's curve.

Everything else follows from that:
- **Pools stay right.** Decals are drawn with fog off and multiply what is on the wall. Past the reach the wall is as today, so its pool is too. Near the player the pool brightens a brighter wall, as two lights do.
- **Sprites draw under the place's own table, not the torch's.** Under the torch's table a sprite's one tint would be raised to A_t and then scaled back with distance. But a lit sprite's tint already sits near the top, so A_t × (1 + light) clips at 255, and far away it would come out darker than today. Flames, drawn white, would come out at A_n / A_t of their brightness.
  - So the sprite pass swaps back to the place's own table (one table upload), and each sprite keeps today's tint plus the torch's term at its own distance from the eye. That is one distance and one falloff per visible sprite within the reach.
  - A sprite is small, so one value per sprite is right, and it can even be warm (Colour, below). Entities and people are sprites here too.
- **The hand** (`gfx_eye_light`) gets the torch at distance 0: its full gain.
- **The sky** is drawn with fog off, so it is untouched. **Pictures** are drawn at a W of 1, where the torch's table keeps everything, so they are untouched too.
- **Flicker** is the gain and the reach moved by value noise, as the place's flames do (`light_flicker`). That means building the table again each frame: 64 entries, microseconds.

### The numbers

`tools/torch-fog-model.c` emulates the card's table: the same 64 depths, 8-bit entries, the blend between two entries, fog to black. It models a dungeon at the default far clip with a torch of gain 2 (the ambient from 112 to 224) and a reach of 320 units:

| depth | today | torch | ratio |
| --- | --- | --- | --- |
| 4 to 32 | 112 | 224 | 2.00 |
| 100 | 112 | 191.5 | 1.71 |
| 200 | 112 | 135.6 | 1.21 |
| 250 | 112 | 120.3 | 1.07 |
| 300 | 108.7 | 109.5 | 1.01 |
| 400 to 1000 | as today | as today, within half a step | 1.00 |

- **Past the reach** the torch's walls are within 0.44 of 255 of today's.
- **Resolution:** 34 of the 64 entries lie within the reach, so the curve is followed closely. Inside the reach the card stays within a fraction of a step of the ideal curve.
- **The worst point** (5 of 255) is where the place's own fog goes solid, at 1100: an 8-bit step of today's table, shared exactly by the torch's.

### Its limits

- **Colour.** The fog blends one amount toward one colour, so it scales red, green and blue alike. Glide's fog modifiers (`GR_FOG_MULT2`, `GR_FOG_ADD2`) are undocumented in the header, and no mode of a single fog colour tints each channel apart.
  - With one constant tint and one scalar fog, a far wall can only be exactly as today if the tint is neutral. A warm A_t scaled back stays warm.
  - A torch of (1, 0.85, 0.65) leaves a far wall at 128, 109, 83 where today is 112, 112, 112. A milder (1, 0.92, 0.80) leaves 120, 111, 96.
- **Depth, not distance.** The card fogs by depth along the view, not by distance from the eye.
  - A wall at the edge of a 75-degree view is lit as if 21% nearer, and 28% at the corners. A wall 200 away comes out at 135.6 in the middle of the view and 154.7 at its edge.
  - Turning, a wall a little brighter at the edge settles as it comes to the middle. A gentler falloff or a shorter reach makes it less visible. Whether it shows is a target check.
- **The fog's colour must be black.** Indoors in GFALL it is. Outdoors the fog fades to the sky's colour.
  - By night that is near black, and the error is small. By day the torch should give nothing anyway: its gain goes to 1 when the lamps are out (`light_set_lamps`).
  - Under water the fog is the water's colour (`docs/water.md`), so the torch's table is off there. LEVELFALL's grey background would need it off too.
- **Movers** (doors, levers) are models, drawn under the torch's table with their own tint (`light_model_rgb`). A strongly lit mover can clip as a sprite would. They are few, and rarely lit.

### The cost

| what | when | cost |
| --- | --- | --- |
| Building the torch's table and the place's (64 entries each) | When the torch changes or flickers: every frame while it flickers | A few microseconds |
| Two table uploads (`grFogTable`), the torch's before the models and the place's before the sprites | Every frame the torch is lit | 64 entries each, tens of register writes: a few microseconds |
| The models' ambient | Once a frame | One register |
| Each visible sprite within the reach: a distance and a falloff | Every frame | Tens of microseconds; under 0.15 ms at a few hundred sprites, less with a falloff looked up by squared distance (no square root) |
| Fill, vertices, passes | — | None added |

So under 0.2 ms a frame at worst: under half a percent of a 50 ms frame.

## Colour: the choice left

The hardware's limit leaves three ways, for the user to choose between on the VM:
1. **Neutral on the walls, warm on sprites and the hand.** Exact far away. The walls brighten without a hue, while the sprites' and the hand's own tints take the torch's warmth. Free.
2. **A mild warm cast.** The torch's colour in A_t, at the price of a faint warm cast on everything past the reach while it burns: 120, 111, 96 for (1, 0.92, 0.80). Free.
3. **Neutral by fog, plus a warm hue per face** by its distance from the eye: brightness per pixel from the fog, the hue per face. A big face takes one hue across, but brightness is what the eye reads. About 0.1 to 0.3 ms a frame.

The first is the place to start: it is exact, and the place's own pools are warm already.

## What building it takes

- **Engine.** `gfx_set_torch(reach, gain, warmth)`, 0 for none, from the game when the player lights or drops a torch. Then in `draw_frame`, when lit, with black fog and not under water:
  1. Build the torch's table and upload it.
  2. Raise the models' ambient.
  3. Draw the models and the decals.
  4. Upload the place's table before the sprites.
  5. Add the torch's term to each sprite's tint in reach.
  6. Feed it to the eye's light.
  The table math is plain C beside `gld_fog_upload` in `glide.c` (or in `light.c`), so hostcheck can hold it to the model's numbers: far equal to today within 1/255, the gain at the eye, the curve in between.
- **Game.** Lighting a torch, its burn time, which items give light (the decomp's light items: torch, lantern, candle), and the Light spell. Only the brightness and the reach reach the engine.
- **On the VM:**
  - the look, neutral against warm;
  - the brightening at the screen's edge when turning;
  - that the card blends between table entries as `df.h` says and the model assumes;
  - the cost in `prof`.

## Tests when built

- The table: past the reach within 1/255 of the place's own; at the eye the gain; flicker moving only the near part.
- A sprite's torch term: equal to the eye's light at the sprite's distance.
- The hand: `gfx_eye_light` at full gain with the torch lit, as now without.
- The model, `tools/torch-fog-model.c`, stays the reference for the numbers above.
