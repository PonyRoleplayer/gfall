# Pictures on the screen

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

A game's 2D pictures, such as Daggerfall's IMG and CIF screens, the weapon's swing, the compass and the vitals, drawn into a screen rectangle. Read this before editing `src/engine/ui/pic.c`, the picture calls in `gfx.c` (`pictures_prepare`, `g_pic_ops`, `gfx_prepare(0)`), `draw_screen` in `draw.c`, `glide_tex_take`, `glide_pic_palette` or `glide_level_palette`.

## The calls

- `pic_load(pixels, w, h, rgb, cutout)` returns an id, or 0 when nothing is free. `pixels` is `w × h` palette indices (each side 1..1024), row 0 at the top. `rgb` is the picture's own 768-byte palette. The engine copies both, so the game may free its own.
- `pic_free(id)` and `pic_size(id, &w, &h)`.
- `pic_update(id, pixels)` and `pic_set_palette(id, rgb)`: new pixels, or new colours, for a P_8 picture already loaded (below).
- `pic_draw(id, x, top, w, h)` draws the whole picture into a rectangle `w × h` whose top left is `x, top`.
- `pic_draw_part(id, sx, sy, sw, sh, x, top, w, h, alpha)` draws a part of it, at an opacity of 0..255: a frame of a sheet, a strip of the compass, a fade.
- `pic_stats` gives the pictures loaded, the tiles on the card, their bytes and the room.

Coordinates are `ui_string`'s: screen pixels from the lower left. A Daggerfall screen of 320 × 200 is drawn at 2×, for example `pic_draw(id, 0, 440, 640, 400)`.

Draw from `gfx_set_under` (under the HUD's text) or `gfx_set_extra` (over it). The order of the calls is the order on the screen.

## A screen before any place

A game's menu comes before any place is loaded. `gfx_prepare(0)` is no place:
- The card is emptied.
- The font goes up in white ink, since there is no level palette. A game sheet installed with `font_set` draws white too until a place comes.
- The pictures' room is taken, and nothing else.

`gfx_frame(cam, 0)` draws a screen frame:
- It clears to the background and runs `gfx_set_under` then `gfx_set_extra`.
- There is no HUD, no world and no clock.
- Notes, the build stamp and a fade in still draw.
- The console still opens over it, and the sound goes on (`ambience_idle`).
- `cam` is only for the console and must not be null.

A menu is `pic_set_room(kb)`, `gfx_prepare(0)`, `pic_load` its pictures, then `gfx_frame(&cam, 0)` a frame with the game's overlay drawing them, the pointer read through `input_set_pointer(1)` and `input_pointer` (`docs/input.md`).

Leaving it for a place is as between places:
1. `gfx_hold("Loading...")` holds the menu's last frame.
2. The game loads the place, then calls `gfx_prepare(level)`. The pictures it keeps go back on the card in the new room.
3. It sets the camera, then calls `gfx_prime` and `gfx_fade_in`.

## The game's fade

`gfx_set_fade(amount)` washes the whole frame toward black: 0 (default) none, 1 black, clamped to 0..1.
- **One quad, drawn last.** It is the passage's fade-in's wash (`wash_glass` in `draw.c`), black at the alpha of the amount, over the world, the HUD, the game's pictures (`gfx_set_under`, `gfx_set_extra`), the counter, the notes and the build stamp. The console's frame is apart and never under it.
- **Held.** It stays until the game sets it again, on a place's frames and on a screen's (`gfx_frame(cam, 0)`) alike. A game ramping it to black, a death before the funeral movie, sets it back to 0 before the next thing is to be seen.
- **With a fade-in.** When a passage's fade-in (`gfx_fade_in`) runs as well, the darker of the two is drawn.
- **Cost.** A full screen of blended fill, 307,200 pixels at 640 × 480, only while it is above 0.
- **Not on the host.** `draw.c` is the target's alone; the target check is the death's checklist row.

## On the card

- **Opaque pictures** go on the card as P_8, 1 byte a texel, read through their own palette.
  - `pic.c` keeps up to 16 palettes. Pictures with the same colours share one slot.
  - `glide_pic_palette` sends a slot's palette only when another is on TMU0, so a run of pictures under one palette costs one download.
  - `draw_frame` puts the level's palette back once, after `g_extra`, and only if a picture replaced it (`glide_level_palette`).
  - The sky and the window glow track the palette the same way, so a picture after them sends its own again.
- **Cutout pictures** go as P_8 too, 1 byte a texel, under a palette of their own whose entry 0 is the key colour, magenta (`PIC_KEY`, 0xFF00FF).
  - The draw turns on Glide's chroma key at that colour (`glide_chroma`), so their clear pixels are never written.
  - Any other entry that would land on magenta, in 24 bits or in the card's 565 (red and blue at 0xF8 or more, green under 0x04), gets a step of green, a 64th, so it stays drawn.
  - The key compares the colour out of the colour combine. A picture is drawn point sampled with the tint white (`FACTOR_ONE`, the texel passed through) and no light, so the key reaches the test unchanged and no texel is blended into it. The UI's 1/w of 1 puts fog at its nearest, none.
  - A cutout's palette is not an opaque one's, even for the same colours.
  - On a card whose DLL has no `grChromakeyMode` and `grChromakeyValue` (`glide_chroma_ok`), a cutout goes as ARGB 1555 instead, 2 bytes a texel: index 0 clear (0x0000), the rest with the alpha bit set, alpha-tested as sprites and text are, and drawn with no palette.
  - `pic.c` keeps every tile as P_8 in memory and chooses at upload (`PicOps.chroma`, set from the card at each prepare). A picture loaded before any place therefore goes on in the right format once the card is known.
  - The weapon's largest swing frame takes 39 KB keyed where it took 78 KB as 1555 (`docs/game.md`). The game still keeps one frame on the card at a time: the bow's 7 would be 196 KB.
  - Verified on the 233's Voodoo 1: the weapon and the compass draw keyed, with no magenta.
- **Full colour pictures** (`pic_load_565`: a save's snapshot) go as RGB 565, 2 bytes a texel, opaque, drawn with no palette. Their tiles are kept in memory as 565 already and sent as they are (`PIC_FMT_565`, `glide_upload_565_at`), in the same tiles and room as any picture. A 160 × 120 snapshot is 29 tiles and 40 KB of the room (2 of 64, 7 of 32, 20 of 16 for its last 24 rows). A game that shows one at a time keeps 40 KB of `pic_set_room` for it.
- **The draw state** is `glide_ui`: point sampled, over the frame with no depth test or write, tint white. An opacity under 255 blends with `glide_opacity`.

### Batching

A settings page is some 1,500 `pic_draw_part` calls, a glyph each plus panel pieces and bevels. Setting the draw state on and back off for each one was about 25 Glide calls a draw, tens of thousands a frame: 20 frames a second on the 233 for a page that drew at 187 as one picture. So the state is left on after a draw (`glide_hold(pic_release)` in `gfx.c`):
- The next picture draw of the same kind (opaque, keyed or alpha; the same opacity) finds it still on (`glide_held`) and sets nothing. Its quads go through `glide_pic_quad`, a bind and a polygon.
- A draw of another kind puts the card back first (`glide_settle`) and sets its own.
- Anything else that reaches the card first, any public call in the glide files (a model, a rectangle, the engine's text, a tint, a query, the swap), settles first: `SETTLE` opens each of them, and calls `pic_release`, which puts back the tint, the chroma key, the alpha test, the opacity and the scene's filter and depth as they were. Only `glide_pic_quad`, `glide_pic_palette`, `glide_held` and `glide_hold` do not settle.

The game's calls stay as they were. A new public call in the glide files must open with `SETTLE;` (`glide_internal.h`), or it runs with the pictures' state still on. The win on the 233 is not measured yet.

### Updating a picture

`pic_update(id, pixels)` takes new pixels for a P_8 picture, its size, palette and cutout as loaded. Each tile's rows are compared straight with the new pixels' (`tile_same`, `mem_same`: a 32-bit word at a time), nothing cut. Only the part of a tile inside the picture is compared: past the edge a tile holds 0 (a cutout) or the edge's texel again, and that edge is the tile's own last row or column inside, so the padding is the same when the inside is. Only a tile that differs is cut again, straight into its texels (the padding with it), and sent again into its own room: its old handle is given back first, so the record is reused. A tile off the card just keeps the new texels for when it goes up. A screen composed in memory that changes in a few places (an inventory scrolled, a shop's coin turning) costs the tiles those places touch, not `pic_free` and `pic_load` of the whole screen. It answers the tiles sent, 0 when nothing changed, and -1 for no such picture or a full colour one. The compare is 64000 bytes for a full screen, 16000 words: 4.2 µs on the host for an unchanged 320 × 200 page (it was 44 µs when every tile was cut before it was compared), 12 µs with one pixel changed (that 128 × 128 tile cut and sent). A game may call it at every repaint.

### A new palette

`pic_set_palette(id, rgb)` gives a P_8 picture new colours, its pixels as they are: a movie's palette chunk between frames (`docs/video.md`). For an opaque picture only the table changes. The card gets it at the picture's next draw, one 256-entry download, and no tile is sent. `pic_update` goes on working after it. A cutout keeps the key rules (entry 0 the key, nothing else on it). A cutout on a card without the chroma key is the exception: it carries its colours in its 1555 texels, so each of its tiles on the card is widened again and sent into its own room. The call answers the tiles sent (0 but for that cutout), and -1 for no such P_8 picture or no palette slot free (the old colours are kept).

Palette slots are shared by pictures of the same colours. A picture alone in its slot takes a slot again for its new colours (the same one, or one already holding them). A picture sharing one leaves it to the others and takes another, and two pictures whose colours meet again share one. So a movie in two pictures under one palette needs at most one more slot while it changes.

The card sends a picture's palette only when the one it holds differs (`glide_pic_palette`), and knows them by a key, not by the slot alone: the slot and a stamp bumped whenever the slot's table changes (a free slot taken, a new palette), `slot + PIC_PALETTES * stamp`. The same key is the same colours, so a run of pictures under one palette still sends it once, and a slot whose colours changed is sent again even inside one frame. Before the stamp the key was the slot, and a slot freed and taken by other colours within one frame would have drawn under the old ones. `draw_frame` puts the level's palette back at the end of each frame, which hid that.

### Order

Each `pic_draw` sends its quads when it is called, over the frame with no depth test, so the calls land in their order: a later picture covers an earlier one. A save screen draws the snapshot first and its composed canvas over it as a cutout, clear where the snapshot shows.

### A snapshot of the frame

`gfx_thumbnail(w, h, out)` shrinks the frame on the glass to w × h, RGB 565, row 0 at the top, for `pic_load_565`. It reads the whole front buffer (`shot_grab`, the screenshot's buffer, kept for the process) and averages each box of it (`pic_box_565`: the box edges at `x * sw / w`, so 512 × 384 into 160 × 120 covers every source pixel once with boxes of 3 and 4; the mean rounded to the nearest). It must be called while the play view is still on the glass, before a menu draws over it: GFALL takes it when Escape opens the menu. It answers 0 when the front buffer cannot be read.

What it costs on the 233 is not measured. A linear frame buffer read crosses the PCI bus uncached, and a Voodoo 1 is slow to answer reads: 600 KB at 640 × 480 may take tens of milliseconds or more. The box sums are about 300000 pixels of integer work. Each call logs its time (`thumbnail: 160x120 from 640x480 in N ms`), so the first run on the target answers it. Once per menu, it is a hitch, not a frame rate.

### Tiles

The card takes only squares of a power of two, 256 at most (AGENTS.md), so a picture is cut into tiles:
- A region is covered by a grid of the largest power of two that fits its shorter side (256 at most).
- The strip to the right of that grid and the strip under it are covered the same way, in turn.
- A strip thinner than 16 is covered by 16 × 16 tiles, padded past the picture's edge. A cutout's padding is clear, and an opaque one's repeats the edge.

A 320 × 200 screen becomes 29 tiles: 2 of 128, 7 of 64 and 20 of 16 for its last 8 rows. As P_8 that is 66560 bytes (64000 texels), not the 128 KB of one padded 256 square or 160 KB at 16 bits.

Each tile is a quad of its own. Every quad edge is computed from an integer pixel by the same sum, so tiles that meet share their screen edge exactly: there are no gaps or overlaps under any scale. Bilinear filtering would show seams at tile edges, which is why the draw is point sampled.

### The room

`pic_set_room(kb)` sets the card room for pictures, 0 (the default) to 1024 KB. The viewers draw no pictures and leave it at 0, so the place gets all the card.
- **Where it is taken:** at each `gfx_prepare`, after the sky, the light falloff and the font, and before the place's own pictures. Both the whole-place and stream paths do this (`pictures_prepare`, `glide_tex_take`). So the place's budget, or the stream's residency, sees exactly what is left, as it does for the font.
- **Its limits:** the room never crosses a 2 MB edge. A change of size takes effect at the next place.
- **Inside the room:** each tile has its own space, in a first-fit list of free extents. Extents are 8-byte aligned and joined when they meet. Tiles go up with `glide_upload_chain` and leave with `glide_release`.
- **When it is full:** a picture whose tiles do not all fit is kept in memory but not drawn at all, never drawn with a hole, and one warning is logged. It goes on the card at the next place, when the room may be bigger.

### Across places

`pic.c` keeps every tile's texels, in card format, in a heap of its own (`mem_heap_new`), not a place's heap. Freeing a picture frees them. Every `gfx_prepare` empties the card (`glide_tex_reset`), and `pic_begin` then sends every loaded picture again into the new room. A picture loaded before any place waits for the first one. `gfx_shutdown` calls `pic_end`.

The RAM cost is a byte a texel, cutouts included: 65 KB for a full screen. A full colour picture takes 2 bytes a texel. On a card without the key, a cutout is widened to 1555 as it is sent, in a static buffer of one tile.

## A model in a screen

A game's screen may show a 3D model in a rectangle: the bank's ship turning in FALL.EXE's ship list (BANK01I0, ARCH3D 41506 and 41511), later a house. `gfx_model_view` draws one (`draw_model_view` in `drawmodel.c`).

- **Its pictures are screen pictures.** Each picture the mesh's faces use is loaded with `pic_load` as one opaque square of a power of two, at most `PIC_TILE_MAX`, the picture stretched or tiled to it as the level's are sent: the `Image` the game would hand the texture cache, its pixels and its palette. Such a picture is one tile, so one texture a face can repeat across; `pic_texture` gives its handle and sends its palette. So the model's pictures sit in the game's own room (`pic_set_room`), taken before the place's pictures at every `gfx_prepare`. A screen can show the model whatever place is loaded under it, and nothing the place or the stream's residency owns is touched. The game sizes the room for them; a ship's few pictures at 64 × 64 are some 4 KB each.
- **The faces' pictures.** A `ModelPicture` is a `pic_load` id and the scale that takes a face's u, v, in the source picture's texels, onto the square: span / (power of two × width), as `image_inv` computes it. `gfx_model_picture` makes it from the `Image`. Tri.slot is the index into the game's array of them. A face whose slot has no picture, or whose picture is not a texture now (`pic_texture` 0: a cutout, two tiles, not on the card), is not drawn.
- **The view.** The mesh turns `yaw` radians about its up axis at its origin. The eye stands `height` up and `distance` back along -z, looking along +z. FALL.EXE's camera (0, -100, -D) has y down, so its -100 is a height of 100 here. FALL.EXE's distance D starts at 1500, and its - and = keys move it by 8 a frame within 100..2000; that is the game's to pass as `distance`. The projection is the world's focal length (`camera_focal`), its axis through the rectangle's middle (`dr_proj_cx`, `dr_proj_cy`, moved for the call and put back), and faces are cut exactly at the rectangle's edges, so nothing spills onto the screen round it.
- **The clip.** The model is cut to the rectangle and to `MODEL_VIEW_DEPTH`, not to the world's view: `draw_model_view` sets the frame's clip values for its faces and puts them back, the four the clipper reads (`dr_clip_x`, `dr_clip_y`, `dr_limit`, `dr_focal`) and the corner test's own copy of them (`dr_view_clip`, which `corners_out` reads). Both, always: with only the first set, a ship past the room's far clip (the fog is solid at 1170 in a room, the ships stand at 1500 and 2300) had every corner beyond the far plane and was not drawn.
- **Depth.** The rectangle's depth is cleared first, its colour kept: a quad over it at alpha 0, the depth test off and the depth written as far as W goes (`MODEL_VIEW_DEPTH`, gfx_automap's ground's). So the model stands over the screen's picture there and never behind a world drawn under the screen.
- **Light.** Full bright, white tint: FALL.EXE's ambient 16128 (`bank_draw_preview`'s `xn_light_ambient`) is 63 << 8, the top of its 64 shade rows. No fog. Back faces are dropped by the world's rule (`modelview_faces`), except a face of a single triangle, which shows from both sides.
- **When.** In the frame after the pictures under it (`gfx_set_under` or `gfx_set_extra`), once a frame. It ends with the card's state as it found it but for the palette, which the next picture or the level sends again by its key.
- **Cost.** A ship is a few hundred triangles, each turned, tested and sent as one polygon: well under a millisecond of the 233. The fill is the model's pixels inside the rectangle, a fraction of 102 × 90 classic pixels scaled to the view, plus the rectangle's clear.

## The 233

- **Uploading:** a full screen is 29 downloads, about 66 KB over PCI, a millisecond or two. Load a screen when it opens, not every frame.
- **Updating:** an unchanged screen's `pic_update` is the compare alone, 16000 words at about 3 to 4 cycles each (a load, a compare, the loop), some 0.3 ms by count, not measured on the 233. A changed tile adds its cut and its download.
- **Drawing:** a screen is 29 textured quads with a bind each. A weapon frame is a handful. The fill is the Voodoo's: a 640 × 400 screen is 256000 pixels, about a third of the frame's fill at 640 × 480.
- **Budget:** the game sets the room from what its screens and the HUD need at once. Every KB of it comes out of the place's pictures.

## Tests

`check_pictures` (engine) runs on a fake card:
- a 320 × 200 screen in its 29 tiles and 66560 bytes, covering exactly 640 × 400 when drawn at 2×, with every texel coordinate inside 0..256;
- a part landing on its rectangle;
- two pictures under one palette sharing a slot;
- a cutout on a keyed card drawn keyed under its own palette, entry 0 the key and a near-magenta entry nudged off it, its clear texel index 0; on a card with no key, 1555 at twice the bytes, alpha-tested with no palette, its clear texel 0x0000;
- freed pictures leaving nothing on the card;
- a picture short of room not drawn, then drawn once the next place's room is bigger;
- freed tiles joined so that one 64 KB tile fits where a screen's 29 were;
- a 160 × 120 full colour picture in its 29 tiles of 565 and 40 KB, drawn opaque and whole with no palette, its texels little-endian;
- `pic_update`: one pixel changed sends its one tile again, its texel the new one, with the room and the tiles on the card unchanged; the same pixels again send nothing; two pixels in two of the bottom strip's tiles send two; a pixel of the last row sends its 16 × 16 tile cut whole, the rows past the picture repeating it, and the same pixels again send nothing; a cutout's unchanged pixels send nothing, and its last pixel changed sends its tile with the texels past the picture still clear; a bad id or no pixels is refused;
- `pic_set_palette`: new colours drawn under a new key with nothing uploaded; the same colours again keep the key; `pic_update` works after it; a picture sharing a slot that changes leaves the other its colours and key, and the two share again once their colours meet; a bad id or no colours is refused; a 1555 cutout on a card with no key sends each of its tiles again, in the same room;
- `check_pic_box`: a box's mean rounded to the nearest, a size that does not divide covering every source pixel once, a larger output or a short stride refused;
- `pic_texture`: a 64 × 64 opaque square is one texture, its handle given and its palette sent; a 128 × 64 picture (two tiles), a cutout and no picture are not textures. `gfx_model_view`'s drawing is Glide's and is not run on the host: its target check is a checklist row.

## Not yet

- A console line or LEVELFALL panel for `pic_stats`.
- Colour tinting of a picture (the HUD's vitals may want it). Today the tint is white.
- Daggerfall's readers for IMG and CIF are the game's (`formats/`). The engine takes plain indices and a palette.
