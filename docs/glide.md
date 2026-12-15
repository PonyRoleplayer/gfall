# Glide

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

`src/engine/gfx/glide.c` and its parts (Glide's files, below) are the only files that call Glide. This note is the state it sets, what each choice costs the Pentium and the SST-1, and what a later change has to keep. Read it before editing the glide files, `drawmodel.c`'s submission, or anything that changes a combine, depth, or texture mode. Texture memory is `docs/memory.md`. The clipper and the 1/16-pixel snap are in `docs/culling.md`.

## Where a triangle's time goes

On a Voodoo 1 the card only rasterizes. Glide 2 does the rest on the CPU: it sorts the three vertices, computes a start value and an x and y gradient for every parameter the current state needs, and writes them to the card over PCI. Each parameter is three more register writes and more x87 work, per triangle. So the cheapest triangle is one that needs the fewest parameters, and the cheapest polygon is one whose gradients are computed once.

The scene's triangles carry x and y, and s/w, t/w and 1/w for TMU0. Nothing else. That is why:

- **Models take a constant alpha.** The alpha combine for walls is `GR_COMBINE_FUNCTION_LOCAL` on `GR_COMBINE_LOCAL_CONSTANT`, with the constant colour's alpha at 255. Iterated alpha (`GR_COMBINE_OTHER_ITERATED`) made Glide send alpha gradients with every wall triangle, for an alpha that was always 255 and never blended. Blend opacity for the console wash, the HUD plates, and fading text lives in the constant colour too (`glide_opacity`, `glide_dim`, `glide_plate`). `fill_vertex` writes 255 into each vertex's alpha, and nothing reads it. `gld_alpha_apply` (`glidedraw.c`) is the one place that sets the alpha combine, test, constant, and blend. Do not set them anywhere else, and do not put `GR_COMBINE_OTHER_ITERATED` or `GR_COMBINE_LOCAL_ITERATED` on the alpha path.
- **Colour is the texture alone.** The scene's colour combine is `SCALE_OTHER` by `ONE` of the texture, so no RGB gradients are sent. Overlays (`glide_overlay`, `glide_flat`) use iterated colour and no texture. They are a few quads a frame.
- **Depth is the W-buffer** (below). It reads the 1/w texturing already sends, so ooz is not sent either.
- **Fog is the table.** `GR_FOG_WITH_TABLE` also reads 1/w. No fog parameter is sent.

## Depth

`grDepthBufferMode(GR_DEPTHBUFFER_WBUFFER)` is the default, with `GR_CMP_LESS` and a clear to `GR_WDEPTHVALUE_FARTHEST`. The card stores 1/w as a 16-bit float, so two surfaces stay apart when they are about distance / 4096 apart: 0.25 units at 1000, 2 at 8192.

The Z-buffer is the fallback, `wbuffer off` in the console: `GR_CMP_GREATER` on `camera_project`'s ooz, cleared to `GR_ZDEPTHVALUE_FARTHEST`. ooz is linear in 1/z, so one depth step is z² / 65535 per unit of range. ooz used to be `65535 / z`. With the near plane at 4 its largest value was 16383, so three quarters of the buffer was never used. A step was 15 units at 1000 and about 1000 at 8192, and door frames, floor edges, and the castle at `far 8192` flickered through each other. It is now `65535 * DF_NEAR / z`, which uses all 16 bits: 4 units at 1000, 256 at 8192. The fallback is there to compare on hardware, not to ship.

Every overlay that turns the depth test off (`glide_ui`, `glide_overlay`, `glide_flat_reset`, and the modes built on them) restores `gld_depth_cmp`, not a fixed compare. `glide_flat_reset` keeps the depth write on: it is how `gfx_automap` clears its rectangle's depth (`docs/automap.md`). A new mode that touches `grDepthBufferFunction` must do the same, or the scene draws with the other buffer's compare after the first HUD string.

## Lighting

A lit place draws texture times the constant colour's RGB (`glide_tint`), not iterated colour: still no colour gradients per triangle. White keeps `FACTOR_ONE`. Outdoors the tint changes per face, by its angle to the sun; `glide_tint` sends nothing when the colour is the one already set. Light decals blend `DST_COLOR, ONE` with fog off and clamped addressing, and their colour is texture times the constant colour (`glide_decal`): set the tint before turning it on, white indoors. A tint change during the decal pass keeps the decal combine. `gld_alpha_apply` writes the constant colour, so it carries the tint too. See `docs/lighting.md` and `docs/daylight.md`.

## Sky

The sky's four tiles are P_8 (`glide_upload_p8`), drawn under the sky's own palette, not the level's. The dome above them is RGB 565 (`glide_upload_565`), so the palette does not touch it. `glide_sky(1, rgb, tint)` downloads that palette, turns off the depth test and write and the fog, clamps, and puts `tint` in the constant colour (white: the texture as it is; a game's tint, `docs/daylight.md`); `glide_sky(0, 0, 0xffffff)` downloads the level's palette again, kept from the last `glide_palette`, and restores the depth, fog, and wrap. The palette is one table on TMU0, so every P_8 picture drawn between those two calls is read through the sky's colours. A screen picture (`docs/pictures.md`) swaps the table too: `glide_pic_palette(id, table)` sends a picture's palette only when another is on TMU0, and `glide_level_palette`, called by `draw_frame` after the game's overlays, sends the level's back only when it was replaced. `glide_palette`, `glide_sky` and `glide_glow` keep that record of which table is on, so nothing is sent twice and nothing is left behind. A cutout picture is P_8 too, its palette's entry 0 a key colour: `glide_chroma(1, rgb)` turns on `grChromakeyMode` at it for the draw, and off after. Both calls are optional exports; `glide_chroma_ok` says whether the DLL has them, and without them a cutout goes as 1555, alpha-tested. `glide_replace` sends new texels of the same shape to a picture's place on the card. `glide_sky_color` puts the horizon colour in the clear and the fog in place of the background while an outdoor place draws its sky. See `docs/daylight.md`.

## Polygons

`drawmodel.c` sends each ARCH3D face as one polygon through `glide_polygon`:

- The loader fans a plane from its first corner. `face_fan` checks once per face that the triangles are an exact fan of one polygon, with the same positions, texels, and picture on the shared corners, and keeps the answer in `Face.fan`. In the hold and the castle every face of two or more triangles passes, about nine in ten faces. The rest are single triangles.
- Each corner is transformed and projected once. A quad is 4 corner transforms, not 6. Corner transforms in the hold and the castle are 68% and 69% of what triangle-by-triangle submission took.
- The polygon is clipped once, by the same planes and the same inside-first cuts as before, so a face's outline on the glass is what its triangles' union was. The occlusion pass in `sceneface.c` clips its outlines as whole polygons too.
- A sprite is one quad, clipped and sent the same way. So is each glyph of text and each bar of the `covers` wash. LEVELFALL's panels are about 700 glyphs, more triangles than the whole scene in a corridor, so with them up the frame rate there measures the panels as much as the cull; F1 hides them.
- `glide_polygon` converts each corner to a `GrVertex` once, then calls `grDrawPlanarPolygonVertexList`. That computes the gradients from the first three vertices and sends only start values for the other triangles. On a plane, s/w, t/w and 1/w are exactly linear on the glass, so the gradients hold across the polygon. The polygon is rotated to start at the corner whose triangle with its two successors is largest, so the 1/16-pixel snap moves the gradients least.
- The walk round a polygon's corners wraps with a compare, never `% n`: an integer divide is 46 cycles on the Pentium, and `polygon` in `glidedraw.c` did three a corner (12 for a quad, about 550 cycles a face before anything reached the card), `clip_plane` and the occlusion outlines one more each. The compiled `polygon` has no `idiv` now. The corners are converted once into `g[0..n)`; the ones before the chosen start are copied again after the end and Glide is handed `g[start..start + n)`, so the whole polygon is no longer copied a second time to rotate it.
- The entry is optional. A DLL without it, or `planar off` in the console, gets a fan of `grDrawTriangle` from the same converted vertices. A face of more than `FACE_MAX` (26) corners, or one that is not an exact fan, goes triangle by triangle as before. `GLIDE_POLY_MAX` is 32: the loader's faces reach 32 corners once T-junctions are welded (`docs/culling.md`).

Shared edges between faces are unchanged: both faces cut a shared edge from the same endpoints with the same arithmetic, and the snap makes them meet. Inside a polygon the diagonals are Glide's, from vertices already snapped, so they are shared exactly too.

## Textures

- **Binding is a handle.** `glide_upload` returns the index of its upload record, and `glide_bind` takes it. It used to return the card address, and `glide_bind` searched up to 768 records for it on every texture change. `glide_bind` also skips a bind of the texture already on TMU0, so `texcache` keeps no cache of its own, and text binding its sheet no longer needs a `texcache_forget` afterwards: the next model bind sees a different handle and sends it. `glide_rewind` clears the remembered handle when it drops that record.
- **Cutouts bleed their colour.** A sprite is `GR_TEXFMT_ARGB_1555` with index 0 transparent. The card filters colour and alpha together. A transparent texel used to be black, so at every edge the bilinear filter pulled the sprite's colour halfway to black, and the alpha test let that pixel through: a dark outline around every sprite. Each transparent texel now takes the mean colour of its opaque neighbours (8 around it, wrapping like the texture), and keeps alpha 0. A texel with no opaque neighbour stays black; no filter tap from the sprite reaches it.
- **The cutout test is half.** Sprites and text keep a pixel whose filtered alpha is above 127 (`CUT_REF`), the outline a point-sampled sprite would have, not the half-texel-fatter one that `> 0` gave. A fade multiplies the alpha down, so while `glide_opacity` is fading text the reference is 0.
- **Sprites are padded, not stretched.** The loader used to stretch every picture to powers of two by repeating texels, so a 36 x 77 sprite became 64 x 128 with uneven doubled columns and rows, then repeated it until square. Every sprite in the hold, the castle, and Daggerfall was stretched like that. A picture only sprites use is now its own size in the top-left corner of the square, with index 0, transparent, around it (`texture_pad`, called from `worldpics.c` once each picture's use is known). Its texels are exact, and at every mip level the texels next to its edges are clear, not the next copy's opposite edge. The square's side, and so its memory, is unchanged. A picture both a wall and a sprite use stays a repeating square, because the wall needs it to tile; none of the three places has one.
- **Walls are stretched smoothly.** A wall has to tile, so one whose sides are not powers of two is still stretched to them. `texture_smooth` redoes that stretch bilinearly, wrapping at the edges as the wall does, and maps each blended colour to the nearest palette entry through `mip_nearest`. A texel that lands on a source texel keeps its index. The hold has 16 such walls, the castle 26, Daggerfall 5.
- **Sprites are inset half a card texel.** `draw_flat` maps a sprite from half a card texel inside each edge. The picture was rescaled to a power of two, so that is `width / span_w / 2` source texels. The texture wraps, so bilinear filtering at the very edge of a picture at the corner of the square read the far side of the square. Padding makes that clear texels, and the inset keeps the full level's edge texels whole under the half alpha test. Walls keep their UVs: they are meant to repeat.
- **Mipmaps, budgeted.** `grTexMipMapMode` is `GR_MIPMAP_NEAREST`: the card picks the level per pixel and does not blend two, so it costs no fill rate. Without levels a far wall sampled a 256 picture several texels apart per pixel and sparkled as the camera moved. The font is uploaded as one level, and the card clamps a texture to the levels it has, so text is untouched. See Mipmaps below.

## Mipmaps

`src/engine/gfx/mip.c` builds every upload, with no Glide in it, so hostcheck tests it:

- Levels are laid out largest first with no gap between them, the layout `grTexDownloadMipMap` reads. A chain runs down to 1 x 1.
- An 8-bit picture keeps its full level exactly as loaded. Each smaller level is the 2 x 2 mean colour of the one above, mapped back to the nearest palette entry. The search is remembered per 5-bit colour cell and per palette, so a level asks a few thousand searches, not 32768. Squares come from a table: `imul` is 10 cycles on a Pentium and does not pair.
- A cutout carries alpha as a mean down the chain and is opaque where at least half of a texel's area was. The colour bleed (below) happens on the full level, so every level is bled.
- The card's sizes come from `glide_texture_bytes`: the larger of `grTexCalcMemRequired` and `grTexTextureMemRequired`, plus the 8-byte pad.

`texcache_upload` budgets the level before it sends anything (`mip_budget`). The room is what TMU0 has free once the sky, the light falloff and the font are on it (`texcap` can hold it to a smaller card's, `docs/memory.md`). Starting from full size, the walls give first: the wall that takes the most bytes of those that have lost fewer than two levels (`MIP_WALL_GRACE`) loses its top level, again and again; once every wall has given two, the picture that takes the most bytes, wall or sprite, until the total fits, never below 8 x 8. Each loss saves three quarters of that picture. A blurry wall reads as distance; a blurry hand-drawn sprite reads as a fault, so the sprites keep their detail longest, but no wall is ruined for them: past the grace it is the largest again. Then each picture is uploaded with its chosen `drop`. If a 4 MB TMU's 2 MB edge wastes a gap and one does not fit, that picture alone loses another level. A dropped picture keeps its UVs: Glide maps s, t across 0..256 whatever the largest level is.

What it does to real places (host estimate, 1856 KB of room; the cities measured before towns took their climate's pictures, which takes Daggerfall from 235 to 216):

| Place | Pictures | All full size, one level | All full size, chains | Chains after the budget |
|---|---|---|---|---|
| Privateer's Hold | 114 | 1148 KB | 1531 KB | all full size |
| Daggerfall's castle | 216 | 3334 KB | 4446 KB | 43 at half, 8 at a quarter |
| Daggerfall | 235 | 2910 KB | 3881 KB | 67 at half, 3 at a quarter |
| Wayrest | 273 | 3875 KB | 5167 KB | 110 at half, 6 at a quarter |

Building every chain is load time, never frame time. On the development host it takes 4 ms for the hold and 12 ms for Wayrest; a 233 is perhaps 30 to 60 times slower, so roughly half a second for a city. That has not been measured on the target.

Before the budget the castle and the cities sent full single levels in table order until the card was full, and every picture after that drew with whatever texture was bound last. Now every picture is on the card; the largest ones are softer close up. A cutout costs twice an 8-bit picture of the same side, so the largest-first rule alone took the sprites' detail first; the walls' grace (above) turned that round.

`mipmap off` in the console uploads single levels, still budgeted, and `mipmap on` chains again. Either change sends the whole level again on the next frame (`gfx_set_mipmap`, through `gfx_prepare`, which starts the card from empty with `glide_tex_reset`). A chain was tried once before, early on, and the ground came out in bands and the font in the wrong glyphs. The cause was never found; `docs/memory.md` has what is known. If that comes back on hardware, `mipmap off` is the comparison.

### Runtime mip averaging

`mip_halve_rgba` shrinks the RGBA work buffer in place. Both implementations preserve exactly `(a + b + c + d + 2) >> 2` in each byte, including alpha. Round only after all four contributors have been added: rounded pair averages can differ by one, changing a cutout or window's half-coverage test. Averaging does not change bleeding, palette lookup, the alpha threshold, budgets or uploads. Cutout packing has its own independent selection below.

The default selects original Pentium MMX when `cpu_has_mmx` reports it. This shared core helper also serves the sound mixer: on 32-bit x86 it first tests whether EFLAGS.ID can change, restores the flags, then checks the highest basic CPUID leaf before asking leaf 1 for EDX bit 23. Its answer is cached. Non-x86 hosts return false and compile only the scalar mip kernel; a CPU without CPUID or MMX always uses scalar. No compiler MMX or SSE option is needed to enable the optional kernel.

The MMX loop writes two RGBA outputs per iteration. It unpacks bytes to words, sums four values, adds 2, shifts by 2 and packs the results; `1022` is the largest intermediate word. All eight source texels are loaded before each output pair is stored, so overlapping input/output and buffers aligned to four bytes are safe. Squares of side 4..256 have an even output width and need no tail; side 2 uses scalar for its sole output. There are no reads outside either source row and no extra work buffer.

One level is one MMX batch. The integer-only row loop makes no calls and does no floating-point work while MMX owns the x87 register file. The assembly declares all eight x87 registers clobbered, and a single `EMMS` releases them before the non-inlined kernel returns. Keep that boundary if the kernel is changed: the engine's next work may be x87.

`mipmmx 0` forces scalar averaging; `mipmmx 1` permits MMX only when supported. The getter reports effective availability, so it stays zero on an unsupported CPU. This changes later chain builds, including streamed rebuilds; it does not invalidate stored chains or upload pictures again. To compare a whole place's rebuild, set `mipmmx`, then change `mipmap` off and on across frames. The result should be byte-identical. No target speedup has been measured for this implementation.

The authored host checks compare scalar and auto output against an independent raw-RGBA byte oracle, covering all sums 0..1020 in each channel, zero/full/random values, rounding ties, alpha near half coverage, both word alignments modulo eight, untouched buffer guards and repeated in-place levels. An x87 `FSQRT` immediately after each batch checks the return state. Integration checks compare single levels and every dropped chain with the scalar full chain, for both cutouts and indexed pictures, including glass. hostcheck runs them; on an MMX host it prints `mip averaging: MMX found; scalar/auto compared with byte oracle`. The work buffer `g_rgba` and the rounding constant are eight-byte aligned: the kernel would be correct at four, but a Pentium MMX pays extra cycles for an eight-byte access that crosses an eight-byte boundary.

### Runtime cutout packing

`emit` sends cutout RGBA through `mip_pack_1555`: each colour loses its low three bits, R occupies bits 10..14, G bits 5..9, B bits 0..4, and bit 15 is set exactly when alpha is at least 128. Transparent RGB is retained; it carries the colour bled into a cutout's edge. The two output bytes are little-endian. The indexed full-level-only `cutout_top` shortcut still uses its prepacked palette and does not create an RGBA buffer or enter this packer.

The default permits original Pentium MMX through the same guarded, cached `cpu_has_mmx` as averaging and sound. `mippackmmx 0` forces scalar packing; `mippackmmx 1` permits MMX when available. This preference is independent of `mipmmx` and reports zero on an unsupported CPU. It affects later builds without replacing stored pictures. For a whole-place comparison, change the preference, then toggle `mipmap` off and on across rendered frames so the pictures are rebuilt.

The bulk kernel reads four RGBA texels (16 bytes) and writes four 1555 words (8 bytes) per iteration. Each MMX register holds two 32-bit lanes; colour fields are shifted, masked and joined. For alpha, arithmetic shift right 16 followed by mask `0xffff8000` keeps the original alpha sign bit and its extension. OR in RGB, and the dword is the signed representation of the desired 16-bit word. `PACKSSDW` then narrows it exactly. Zero-extending opaque output before this signed pack would saturate words `0x8000..0xffff` to `0x7fff`, losing alpha and colour.

Four masks are loaded once per batch. `MOVQ` permits any byte alignment for both input and output. The loop handles only complete groups of four; zero to three trailing texels use the unchanged scalar formula after the batch returns. There is no vector read past the given count and no output padding. Input/output buffers must not overlap; null pointers or count zero do nothing. No extra allocation, compiler MMX/SSE options, or newer instructions are required. The non-inlined batch has no calls or floating-point work, declares every x87 register clobbered and ends with one `EMMS` before C tails or the caller resume.

Authored host checks use an independent byte-channel oracle with division and multiplication. They cover all 65536 output words (including opaque black/white), all alpha/red byte pairs, discarded colour bits, transparent RGB, alpha 127/128, empty/small/bulk inputs, all three tail lengths, source and output byte alignments modulo eight, unchanged source bytes and untouched output guards. `FSQRT` follows the packing call to check x87 availability. The chain comparison forces both kernels scalar for its reference, then exercises all four combinations of scalar/auto averaging and packing, including the full-level palette shortcut. hostcheck runs them and prints `cutout packing: MMX found; scalar/auto compared with byte oracle`. The masks are eight-byte aligned, as the averaging constant is. The target speedup is unmeasured.

### Runtime indexed box reduction

`mip_box_rgb` reduces an indexed image to a grid of raw RGB means without a full-image RGBA conversion. It preserves fixed `width/cols` by `height/rows` source boxes, ignores right/bottom remainders and truncates the sum once. This differs deliberately from rounded 2×2 mip halving. The shared palette keeps 2 KB of word tuples for scalar/MMX gathers. `mipboxmmx` independently permits original MMX for boxes of at least 64 samples with width at least two, using the same CPU guard as the other kernels. All of one picture's rectangles are one MMX batch with one `EMMS` at its end (`box_grid_mmx`): an `EMMS` and the switch back to the x87 cost a Pentium MMX about what one 8×8 rectangle's sums do, so one per rectangle gave the gain away. Smaller boxes and unsupported CPUs use scalar. The far-ground caller, cache lifetime, overflow proof, authored parity/integration tests and unmeasured performance limits are documented in `docs/streaming.md`, Far ground / Indexed block averaging. hostcheck runs its checks.

### What a Pentium MMX lacks

The kernels use only the P55C's own MMX: `movq`, `movd`, the unpacks and packs, `paddw`, `pmulhw`, the shifts and logic, and `emms`. Later chips run instructions on the same MMX registers that a P55C would fault on: SSE's integer additions (`pshufw`, `pavgb`, `pmaxub`, `psadbw`, `pmulhuw`, `pextrw`, `pinsrw`, `pmovmskb`, `movntq`, `maskmovq`), the fences and `prefetch`, and AMD's 3DNow (`femms`, `pf*`, `pavgusb`). The xmm test in `pe_check` does not see them, so a second line in the Makefile refuses each by mnemonic, matched only in objdump's instruction column so a symbol named like one does not trip it. Do not remove it when adding a kernel: it is the only check that runs on what the build really emitted.

## The FPU

The Pentium's x87 divides in 19 cycles at 24-bit precision, 33 at 53, 39 at 64; Windows starts a program at 53. Every vertex takes one divide (1/z), and a clipped edge more. `draw_frame` sets the precision control to 24 bits for the render passes (sky, cull, models, decals, windows, sprites, precipitation: `df_fpu_single`) and gives the old word back before the overlay (`df_fpu_restore`), as Quake did around its renderer. Their arithmetic is float throughout, so nothing they compute changes but the time; rounding is untouched (`df_iround`'s `fistp`, `df_snap16`'s store to a float). Kept at the full precision: the walker and collision (the sim stage, tuned at it), the sound, and the overlay, where a viewer's panel prints doubles (a stream's world position: 32 million units needs 25 bits). Never put a double inside the passes. `fpu24 0` in the console runs them at the full precision, to compare in the profile panel.

A vertex's projection is done in place in `project_vert` (`camera_project`'s arithmetic on the draw files' own copy of the focal length, `dr_focal`): a call of seven arguments a vertex was some twenty cycles of pushes. The model's view transform is inline too (`modelview_point`).

### The model's transform

A corner of a model went model to world to view: the instance's matrix and place, less the camera, then the camera's yaw and pitch, 17 multiplies through three pointers, for every corner of every face. The two steps are one affine map, so `draw_frame` multiplies them together once for each visible instance (`modelview_build`, `gfx/modelview.h`: about 40 multiplies) and a corner is `m * local + t`, 9 multiplies (`modelview_point`). The camera is taken from the instance's place before anything is multiplied, so a town 30,000 units from the stream's origin loses no bits to it. Two faces of one model that share a corner do the same arithmetic on the same numbers, so they still meet exactly; two models never shared a matrix.

The same build keeps the camera's place in the model's frame. A face shows its front when the camera is in front of its plane, and there that is one dot product of the local normal with (corner - camera): 3 subtractions and 3 multiplies (`modelview_faces`), where `instance_faces` turned the normal and a corner to the view, 37 multiplies a face, for a face that is then dropped half the time. It leans on the instance's matrix being a rotation (columns unit and square: `instance_set_rotation` and `rdb.c` build them, `instance_ray` leans on the same). **A scaled or sheared instance would need the real inverse here**, and `instance_faces`, still what the automap calls, is the reference: `check_modelview` holds the two to the same answer over 400 turns of model and camera, and a corner within 0.02 units of the two-step one. A face within rounding of edge-on can fall either way; it covers no pixel.

### Corners against the view

`emit_poly` asks once which of the view's six planes each corner is beyond (`corners_out`: a bit a plane, OR-ed and AND-ed over the polygon). No bit: the polygon is on the glass and is projected as it is, as before. A bit every corner has: it is wholly past that plane and is dropped there; it used to be copied into the clipper and cut to nothing, plane by plane, and most faces of a building that only pokes into the view are such. Otherwise it is cut against the planes in the OR alone (`clip_view`'s `crossed`); a cut only makes corners on the polygon's own edges, inside whatever the old corners were inside. The cuts themselves, their order and the inside-first walk along a shared edge are as they were. The first cut reads the caller's corners where they are and each cut writes the other of two buffers the caller gives, the result handed back where the last cut left it: the corners were copied into the clipper first and out of it last, a `memcpy` each way a polygon. A cut's inside tests and the clipper's "already inside" walk are signs too (below), and the bar under which two distances cut no edge (`CLIP_FLAT_DENOM`) compares bits.

The six tests a corner are signs read as integers (`df_negative` in `df.h`: a float stored, its top bit shifted down), not compares: the x87 on this chip has no compare that sets the flags (`fcomi` is a P6's, and `pe_check` refuses it), so each `<` was `fcom`, `fnstsw`, `sahf` and a jump the Pentium guesses wrong about half the time on a wall crossing the screen's edge. The loop has no branch but its own. `-0.0` counts as negative there, which `< 0` does not; the tests are sums and differences, which give `+0` when they give zero.

The same goes for the draw's other compares done a face or a corner at a time. `modelview_faces` tests the sign of its sum with 0 added (a `-0` becomes `+0`, so the bit is exactly `< 0`); `project_vert` tests a depth against `DF_NEAR` and the screen bound `DRAW_SCREEN_LIMIT` either side by the floats' bits (`df_bits`: non-negative floats order as their bits do, a negative one reads as negative, and the bits less the sign are `|x|`'s); `polygon`'s choice of the fan's start compares the areas' bits after `fabs`. A corner's texels are `u * su * oow` and `v * sv * oow`, where `su` and `sv` (`texel_scales`) are the picture's scales with `GLIDE_TEXEL` and `TEX_V_SIGN` in them, made once a polygon: a power of two and a sign scale a product without changing its rounding, so the card gets the same bits with two multiplies a corner fewer (no change on the host; unmeasured on the Pentium). The picture a polygon was last bound with is kept (`g_pick` in `drawmodel.c`: the slot asked, the frame `wall_frame` gave, the image and its scales): a land chunk's triangles and a model's walls come in runs of one picture, and the next polygon on the same slot takes it, where each looked it up, animated it, bound it and scaled it again. It is forgotten at every model and at the file's other binds, so it only ever stands for the texture still bound; nothing it caches changes during a frame. The card the same; on the host the model pass 60.5 to 57 us over the streamed town's standpoints, 22 to 21 on the walk east. Each gives the compare's answer for every float the render pass makes (at 24 bits a float stored is its register's value). In `tools/drawbench` the model pass in Daggerfall's streets at 4096 went from 69 us to 63 on the host; the card checksum (`BENCH_CELLS=1`, every vertex sent) is the same for every pass whose animation does not follow the real clock.

MMX does integers only on this chip: the frame's geometry is x87 float, so MMX has nothing to do there. It mixes the sound (`mixer.c`) and can average mip levels, pack cutouts and sum indexed ground boxes (`mip.c`, above). The CRT replacements copy and fill a 32-bit word at a time (`rep movsd`, `rep stosd` in `mem_copy`, `mem_fill`, `memcpy`, `memset`), where they were byte loops. In the frame GCC calls `memcpy` for a struct or array copied in a loop: the clipper's corners and `occ_face`'s outline into its slot were such, and now are built where they are used (`clip_view` above; `occ_face` writes its slot, which a face turned down leaves to the next); the seam pass's piece copies remain. Together, in `tools/drawbench` on the host, the model pass in the streamed town 67 to 64 us, its standpoints 60 to 58.5, the castle's cull 57 to 53.5; the card and the cells the same.

### Corners once a model

A corner of an ARCH3D model is on 2.9 faces on average over every model in ARCH3D.BSA (837,101 face corners, 288,304 distinct), and the draw worked it out again for each: the transform, the six tests against the view, and the divide that puts it on the glass. Now each is worked out once a model.

- **The index.** A mesh keeps its triangles as they were, positions and texels a corner, and gains a number for each triangle corner (`Mesh.vid`, `mesh_index` in `scene.c`): corners at one place share a number, `Mesh.nverts` of them. The loader builds it once the triangles are final (`arch3d_load`, the land's two meshes in `terrain.c`), on the heap they are on, by hashing the positions' bits; places are matched exactly, so only corners that turn to the same point share. A mesh of more than 4096 triangles or 4096 places, or one a loader did not index, has no `vid` and is drawn as before. Two bytes a triangle corner: 56 KB for Privateer's Hold, whose 27,945 triangle corners are 7,172 places.
- **The cache.** `gfx/viewvert.h`: one table of 4096 entries for whichever model is being drawn (`g_vert` in `drawmodel.c`, 128 KB, an entry one 32-byte cache line). `model_view` starts a model with its `ModelView` and moves a stamp on; an entry is good only when it carries the stamp, so nothing is cleared between models (when the 16-bit stamp comes round, the table is). An entry is filled when a face first asks for it (`view_corner`): a corner only back faces have costs nothing, and the divide is made only for a corner of a face wholly on the glass (`view_project`).
- **A face.** `emit_cached` takes the face's corners from the cache, ORs and ANDs their planes, and then does what `emit_poly` does: wholly beyond one plane, nothing, before its picture is even looked up; wholly on the glass, each corner's cached place on it goes into a `DrawVert` with the face's own texels; otherwise the corners are copied out and cut as any polygon. The texels stay the face's: two faces that share a corner need not share its texel.
- **The same picture.** The sums are `modelview_point`'s, `view_out`'s and `project_vert`'s own on the same numbers, so what reaches the card is what the uncached path sends, to the bit, and two faces still meet exactly on a shared edge. `check_corner_cache` holds the cache to the transform and the projection, exactly, and to working a shared corner out once a model and again the next.

`vertcache 0` in the console draws every face from its own corners as before, to compare; `stats` prints the frame's `corners N drawn, M worked out`. The decals, the sprites and the sky do not use it. Not measured on the 233: the cache saves the corner's arithmetic, not Glide's own triangle setup, which is the larger part of a face.

## The screen's mode

The game picks the mode before the card opens (`gfx_set_mode(w, h)` before `gfx_startup`); a change shows at the next start. The modes are listed by `gfx_mode_count` and `gfx_mode` (`g_modes` in `glideopen.c`), from the board `grSstQueryHardware` found: 512 × 384 and 640 × 480 on every board, 800 × 600 on one with 4 MB of frame buffer, and 320 × 240 and 400 × 300 only on a board that is neither an SST-1 (Voodoo Graphics) nor a Voodoo 2. Those two have no video timing below 512 × 384 (512 × 256 is an arcade timing; Glide 2.46's SST-1 settings offer 512 × 384, 640 × 480 and 800 × 600): on the user's 86Box Voodoo 1, 512 × 384 and 640 × 480 opened, 320 × 240 and 400 × 300 did not and fell back. Before `gfx_startup` the board is unknown and only 512 × 384 and 640 × 480 are listed. A Voodoo 1 keeps two colour buffers and the depth buffer in its frame buffer, 2 bytes a pixel each: 640 × 480 is 1.8 MB of a 2 MB board, 800 × 600 is 2.7 MB. The listed modes are all square pixels on a 4:3 screen, so one focal length serves both axes; 640 × 400 has pixels 1.2 times taller than wide (the probe below). `glide_open` asks for the mode; a size not in the list, or one the board still refuses, opens 640 × 480 instead and logs it. `gfx_mode_opened` reports what opened. The viewers never ask, and stay at 640 × 480.

The opened mode is the view (`df_set_view`, `core/view.c`): `df_view_w()` and `df_view_h()` its size, `df_view_cx()` and `df_view_cy()` its centre as floats, each a read of a global so the projection pays no call per vertex. It is 640 × 480 before the card opens. `gfx_startup` then sets the field of view again, so the focal length follows the width: at 512 wide it is 0.8 of 640's, about 334 at 75 degrees (208 at 320 on a board that has it), and the residency asks for smaller levels in the same ratio (`docs/streaming.md`). The frame buffer is apart from the TMU: a smaller mode gives the card's 2 MB of textures nothing directly. A buffer sized by the view is either made at the opened size (the console's grab, a screenshot's) or holds the largest, `DF_VIEW_MAX_W` × `DF_VIEW_MAX_H` (the occlusion grid, a screenshot's row). `DF_VIEW_W` and `DF_VIEW_H` are now those calls under the old names, for the code not yet moved to them.

640 × 400 is a probe, not a mode yet. `gfx_set_mode(640, 400)` opens it, but `gfx_mode` never lists it: a game asks for it only when the player writes it by hand (GFALL: `resolution=640x400` in `gfall.cfg` beside the exe). It is asked for at 70 Hz: the SST-1's init code is remembered, not checked, to time 640 × 400 at 70, 75, 85 and 120 Hz and not at 60, which every other mode uses. Its pixels are 1.2 times taller than wide on a 4:3 screen and nothing corrects that yet, so the picture is stretched up and down; a vertical focal length of its own waits for the probe's answer. The log answers in one line: `glide: 640x400 at 70 Hz opened`, or `glide: the card refused 640x400, 640x480 instead`. In GFALL, any Apply on the Graphics tab writes `resolution=` from the selector's listed modes and so drops the probe. 320 × 200, below the SST-1's 512 × 384, is not tried.

What is fixed in pixels stays so: the engine's text (the 8 × 8 face, a game's glyph sheet), the fps line's and the notes' margins, the occlusion cells' 16 pixels. At 512 × 384 text is a quarter larger on the glass, at 320 × 240 twice; the console covers half the view's height (`CON_H`), 64 columns of the 8 × 8 face at 512 wide. The game's 320 × 200 screens are scaled by the game.

## The frame's pace

`pace.c` sits at the swap: `glide_swap` calls `pace_swap` just before `grBufferSwap`, for every swap there is (a world frame, a menu's `gfx_frame(cam, 0)`, the console, a hold between places).

- **The count.** Each swap is counted on the performance counter, and twice a second the frames over the time since give `pace_fps`. It counts pictures shown, not draws, so with vsync on it reads the retrace's rate (see `docs/console.md` on reading it). The HUD's fps corner and the game's counter (`gfx_set_fps_counter`, `hud_counter_draw` from both of `draw.c`'s frame paths, after the game's overlay) draw that number in the same box, bottom right; with both on it is drawn once. The counter is in the installed text: the game's glyph sheet when one is installed, the engine's face before.
- **The limit.** `gfx_set_fps_limit(fps)`: 0 is off and the default; anything else is held to 20..240. A swap waits until a period after the last one's time, asleep for all but the last 2 ms (`Sleep`), the rest read off the counter, so the card and the CPU idle instead of drawing frames nobody needs. WINMM's `timeBeginPeriod(1)`, found by `GetProcAddress`, is held while a limit is set so `Sleep` is good to a millisecond, and given back at `pace_close` (`gfx_shutdown`) or when the limit goes off; a WINMM without it leaves the limit sleeping by the default tick and logs it. The beat is steady: a quick frame waits for its time, a frame late by less than a period keeps the beat, one later than that starts it again from now and nothing is paid back. With vsync on and a limit at or above the mode's refresh (60 Hz, 70 for 640 × 400), the retrace already holds the swap and the limit waits for nothing; under it, the limit paces and the swap then waits for the next retrace.
- **The sound.** Sound is refilled from the frame with no thread (`docs/sound.md`); its lead follows the frame time, so a steady 20 a second (50 ms) is fed. 20 is the floor for that reason.

The sums (`pace_plan`, `pace_count`) are plain C on counter readings; hostcheck runs them (`check_pace`): the clamp, the beat after quick, half-late and very late frames, vsync at and over the limit, the counter's wrap, and 30 swaps in 510 ms reading 59. The sleep's accuracy on Windows 98 and the 233 has not been measured.

## Frames queued

The driver lets the CPU run swaps ahead of the picture: each frame queued is one more frame between the mouse and the glass, and the user found mouse look mushy where the frame rate swings. After each swap `glide_swap` waits while `grBufferNumPending()` says more than `swapahead` swaps are queued (`glide_set_swap_ahead`, the console's `swapahead`, 0..3). 1, the default, lets the CPU make the next frame while the card draws this one, and no more. 0 waits for every frame to finish. 3 is the driver's own depth, with no wait. The wait spins on the card's register and shows in the profile's `swap` stage, where the card's time already does. A `glide2x.dll` without `grBufferNumPending` waits for nothing, and `glinfo` says so.

With vsync on, a frame that takes a little over 16.7 ms shows at 30, and one over 33.3 ms at 20 or 15. So a place that costs about 33 ms swings between 30 and 15, which also reads as mushy mouse look. A limit of 30 (`fps_limit`) holds such a place at a steady 30.

## Alt-Tab

A Voodoo 1 or 2 is a second card behind a pass-through cable, and Glide owns the monitor while it is open. `gfx_startup` sets the window's focus hook (`win_focus_hook(glide_activate)`):
- On `WM_ACTIVATEAPP` going away, `glide_activate(0)` calls `grSstControl(GR_CONTROL_DEACTIVATE)`, which gives the monitor back to the desktop's card. The window is minimized to the taskbar, and `win_pump` sleeps in `WaitMessage` until it comes back. No frame is drawn and no input is read meanwhile. The sound runs out into quiet (`docs/sound.md`), and the music's stream plays on.
- On coming back, the window is restored and `grSstControl(GR_CONTROL_ACTIVATE)` takes the monitor again. The card's memory and state were never touched, so nothing is sent again. The first frame's long interval is dropped as after any hitch, and the frame limit starts its beat again.

`gfx_shutdown` clears the hook, so LEVELFALL's list is a plain window. A DLL without `grSstControl` keeps the monitor on the Voodoo, as before. Not yet tried on the target.

## Kept as they are

- Bilinear filtering costs the SST-1 nothing over point sampling. Text is point sampled so glyph edges stay hard, and so are sprites by default (`spritepoint`, `glide_point_sample` around the sprite pass): up close a sprite is magnified three times, and bilinear smeared its hand-drawn texels.
- The SST-1 has no early depth rejection, so drawing front to back should save little on the card. The occlusion cells are what remove hidden models.
- `grBufferClear` clears colour and depth every frame. Its cost has not been measured. Skipping it needs a frame where every pixel is drawn, which dungeons with open void do not have.
- `grSstQueryHardware` comes after `grGlideInit`, as the Glide 2 samples do. LEVELFALL shuts Glide down and starts it again for each place; that works on the boards tried so far, but not every Glide 2 driver promises it.

## Console

`wbuffer`, `planar`, `mipmap`, `mipmmx`, `mippackmmx`, and `mipboxmmx` switch the choices above at run time. `texmem` reports the chains and how many pictures the budget shrank. `vsync`, `stats`, and `glinfo` show what they cost. `fps` shows the counter, `hudfps` the HUD's corner, and `fps_limit` sets the limit. `swapahead` sets the frames queued. `glinfo` names the mode and whether swaps are capped. `glinfo` names the depth buffer and whether planar polygons are in use. See `docs/console.md`.

## Water

`glide_water` is the water's surface (`docs/water.md`): the constant colour's RGB and alpha alone (no texel fetched, no vertex colour), blended source alpha over the frame, depth tested but not written so what is under it still shows, fog left as the scene's. Off restores the depth write, the alpha state (`gld_alpha_apply`) and the textured colour path.

## The view's roll

A game can roll the view any angle (`gfx_set_roll`, radians; positive rolls the camera right, so the picture turns counter-clockwise). Daggerfall's slow sway while wading or swimming is about a degree either way. A player who dies falls a full quarter turn onto their side, and can lie there looking about.

The roll is part of the camera's transform. `draw_frame` rolls the frame's basis (`camera_roll`: the roll's cosine and sine, `Basis.cr` and `.sr`, 1 and 0 from `camera_basis`). Everything built on that basis turns with it:
- `camera_view` turns a point's view x and y last (`camera_turn`), after the yaw and pitch.
- `modelview_build` turns a model's x and y rows and its origin the same way, once a model, so a corner costs nothing more and lands where `camera_view` puts the same point.
- `camera_rows` is the rotation as nine numbers: the decals' pull (`drawlight.c`), the cull's planes and the occlusion cells' view. With a roll, the right row has a y part, which `draw_lights` now multiplies.
- The flats' axes (`flat_view_axes`, `docs/sprites.md`): up and right both turn, so a card stays upright in the world and only its picture turns on the glass.
- The sky's panels and bodies, rain and snow go through `camera_view` and turn with the world. A snowflake is a square a few pixels across about its turned centre.

The clip still cuts to the picture plus `CLIP_MARGIN`, its slopes as before: the view space it cuts in is the rolled one, so that is the screen itself, and nothing off the glass is sent at any angle.

The cull and the cells take the same roll (`scene_set_roll`, set by `draw_frame` with the basis; `sc_basis` in `scenecull.c`). The frustum's side planes are the turned screen's own edges, not a box round it (`docs/culling.md`, Planes). The occlusion cells are filled and read in the rolled view, which is where the card puts the pixels.

`instance_faces` takes the dot product of the face's normal and the point from the eye in the world. A rotation keeps that dot product, so the answer is the same at any roll, and the automap's own basis, with no roll, gets the same answer.

What never turns: the overlay after the 3D passes takes no basis. That covers the saying, the HUD, the game's pictures (`gfx_set_under`, `gfx_set_extra`), a model in a rectangle (`gfx_model_view`, its own transform), the fade, the notes and the console. A basis anyone else builds (`camera_basis`: movement, the use ray, the automap, a game's pointer) has no roll: forward and right are the same at any roll. A game that picks with the pointer under a roll would need the roll in its own basis.

- **Cost.** At any angle, per frame:
  - about a dozen multiplies a model (`modelview_build`) and four a `camera_view` (each flat, sky corner, drop);
  - nothing more a corner;
  - the cull and the cells as tight as unrolled.

  It was a turn in `fill_vertex` before, four multiplies a corner, held under three degrees. Turning the finished picture cannot fill the glass past the clip's margin, and turning only at the card leaves the clip, the cull and the cells in the unturned screen.
- **Tests.**
  - `check_modelview`: 200 of its 400 models rolled any way round, each corner against `camera_view` and `camera_rows`, and the faces against `instance_faces`; a quarter roll right takes a point on the right to the top.
  - `check_flat_anchor`: rolled 0, 1.23, -35, 90 and 180 degrees, a card's corners are the upright picture's world points.
  - `check_cull`: a model above the screen kept at a quarter roll either way, one at the right dropped by it, one off the turned screen's corner at 45 degrees dropped.

## Draw's files

`draw.c` was one file of 128 KB until 2026-11-29. It is now seven, sharing `draw_internal.h`: the clip polygon's corner (`Vtx`), a frame's `ModelPass`, the view state `draw_frame` sets and the passes read (`dr_focal`, `dr_proj_cx`, `dr_limit`, ...), and the calls between them. Only these files include it; `draw.h` is the interface.

| File | What it holds |
|---|---|
| `draw.c` | The frame: the far clip, the fog and the clip slopes, the counters and the frame time, the use key and the pause, the fade and the hold, the models' order (`order_near_first`), `draw_frame`, `draw_screen`, the covers. |
| `drawmodel.c` | The models: the clipper and the projection, a model's corners cached (`viewvert.h`), `draw_tris`, `draw_face`, `draw_model`, the lit windows (`draw_windows`), RENDERFALL's one model (`draw_model_view`). |
| `drawflat.c` | Flats (`draw_flat`) and entities (`draw_entities`), the entities' blob shadows (`draw_entity_shadows`, `glide_shadow`: the frame times the disc), and `draw_prime`. |
| `drawlight.c` | The light decals (`draw_lights`) and the water's surface (`draw_water_pass`, its ripple through `glide_water_tex`). |
| `drawpics.c` | The pictures the passes make by code, plain C the host links: the water's ripple and the shadow disc (2026-12-03). |
| `drawsky.c` | The sky's tiles and bodies, rain and snow, lightning's flash, the weather's light. |
| `drawdiag.c` | `lightview` and `sndview`. |
| `drawuse.c` | `useview` and `trigview`. |

What the 233 runs per face stays in one file. Every per-face and per-corner helper is a static in `drawmodel.c`, so the faces keep them inlined and their arguments in registers as in one file. The other parts send their polygons through `dr_emit_poly`, a wrapper round the static `emit_poly`, at a few pushes a polygon (a sprite, a decal, a sky tile, a water quad); `dr_image_scale` and `dr_level_image` are the same for the flats. Compiled, the per-face functions are the instructions they were but for `emit_poly`'s red, which every caller passes as 255 and GCC used to fold into a constant: `draw_face` is 469 instructions where it was 462, `submit` 159 where it was 155, `clip_view` and `draw_model` the same. `plane_side` and `lerp_vtx`, which the rain's clip shares with the faces, are statics in the header, a copy in each file that uses them. A new pass that sends polygons calls `dr_emit_poly`; a new per-face helper goes in `drawmodel.c` beside its callers, never in another part.

## Glide's files

`glide.c` was one file of 65 KB until 2026-11-29. It is now four, sharing `glide_internal.h`: Glide's entry points as `load_glide` found them (`gld_api`, a `GlideApi`), the card's state the parts read and set, `settle` and `SETTLE`, and the calls between them. Every public call in the four opens with `SETTLE;` (`docs/pictures.md`, Batching).

| File | What it holds |
|---|---|
| `glide.c` | The hold, depth and the W-buffer, planar polygons, vsync, the background and the sky's colour, the fog table, the clear, the swap and the frames queued, Alt-Tab, the frame buffer read and written. |
| `glideopen.c` | `glide2x.dll` loaded and its exports found, the board's query and the modes, `glide_open`, `glide_report`, `glide_close`. |
| `glidetex.c` | The palettes, the texture slots and their addresses on TMU0, the mark and the rewind, every upload. |
| `glidedraw.c` | The vertex (`fill_vertex`, with the 1/16-pixel snap), triangles, polygons and lines, the blend and alpha states (`gld_alpha_apply`), the constant colour and its tints, each pass's state, the bind. |

`polygon` and `glide_polygon`, the call every face makes, compile to the instructions they were.
