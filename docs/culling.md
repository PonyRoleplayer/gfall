# Culling

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

`draw_frame` does not walk the scene. It draws the index list from `scene_visible_models` and `scene_visible_sprites`. Those two calls are the cull. Read this before editing `scene.c` or its parts (The scene's files, below), the far clip, or fog.

A null camera lists every stored entity, in storage order. `check_engine` uses that. With a camera, a model or sprite is dropped when its box is wholly outside the view, and then when it is wholly behind nearer walls. Survivors come out in storage order; `draw_frame` then puts the models nearest first (The order they are drawn in, below). `VIS_MAX` (2048, exported as `DRAW_VIS_MAX` in `draw.h`) still truncates the list. A city holds more models than that, so `cull off` there drops the tail; LEVELFALL marks a count at the cap `CAP`. A model with no triangles is omitted, so an empty slot does not consume the cap.

The rule for every step: the cull may keep something that turns out to be hidden, and the Z buffer sorts that out. It never drops something that has a pixel on the glass.

## What the camera is looking at

Once per call, the yaw and pitch become six inward planes:

- near, at `DF_NEAR` (4)
- far, at the distance below
- left, right, top, bottom, through the eye

The side slopes are the picture. `camera_project` is `sx = df_view_cx() + x * focal / z`, the view's centre, 320 at 640 × 480 (`docs/glide.md`, The screen's mode). The focal length is `camera_focal()`, from the horizontal field of view and the view's width. The default is 75 degrees, focal about 417 at 640 wide (208 at 320), so a point is on the left or right edge when `|x| / z` is about 0.77, and on the top or bottom when `|y| / z` is about 0.58. `fov` in the console changes this on the next world frame, clamped to 45..120. The triangle clipper uses the same picture, plus 16 pixels, which stays far inside the SST-1 range of about +/-2048. `scene_set_cull(0)` lists every entity and skips these planes and the occlusion step.

A plane rejects the box when the nearest corner is outside: `dot(normal, center) + d + radius < 0`. The radius is `ex*|nx| + ey*|ny| + ez*|nz|`. Far is tested first.

## How far

`scene_set_limits(clip_far, fog)` is the limit. Defaults are fog on and `DF_FAR` (1400), the same as a fresh device. `gfx_set_far` and `gfx_set_fog` are the callers. `draw_set_far` moves the fog's range and this limit with the clip itself, so there is no way to set the clip and leave the cull at the old distance.

The fog table is uploaded to go solid at `df_fog_far(clip_far)`: `clip_far * (DF_FOG_FAR / DF_FAR)`, 1100 out of 1400, never closer than `DF_FOG_NEAR + 1`, because `glide_fog_range` will not put solid fog in front of the fog start. The card does not reach solid there. Its 64 entries sit at w = 2^(3 + i/4) / (8 - i % 4), and it blends between two, so fog is 255 only from the first entry at or past that distance: `df_fog_solid`, 8192 / 7 = 1170 for 1100. At 1100 itself it is about 95%. The cull limit is `df_fog_solid(df_fog_far(clip_far))`, and so is `draw.c`'s far clip plane when fog is on. They used to differ: the cull dropped boxes from 1100, where a model was still about 5% visible and popped, and the clipper kept polygons out to 1400, filling pixels the fog had already turned to the clear colour. At LEVELFALL's 8192 the solid entry is 6553, a fifth of the range nearer than the clip. The clear colour is the fog colour, so a box entirely past the limit is invisible. With fog off, the limit is the far clip itself. A box that only straddles the limit is kept, and the clipper cuts it.

Outdoors the weather can bring the fog nearer than `df_fog_far(clip_far)`: `draw.c`'s `fog_apply` uploads that distance and hands it to the cull with `scene_set_fog_far`, and the clip follows it too, so all three stay one distance and a fog draws less (`docs/weather.md`). 0 gives the cull back to the far clip's own. Under `weathersim` the weather also sets the far clip itself, at or under the far setting; `draw_frame` hands it to `scene_set_limits` every frame, since `gfx_set_far` and `gfx_set_fog` set it too.

## Blocks, then models

`world` stores a `Span` per block: the first model index, the count, and the union of those models' boxes. The frame tests that box with the same six planes. A block that misses is not read. Survivors are still in storage order, block after block.

The block's test also says which planes its box crosses (`box_crosses`: -1 out, else a bit a plane). A plane the block is wholly inside of cannot cut any model in it, whose boxes lie in the block's, so its models are asked only about the planes the block crosses: one or two for most blocks in view, and none for a block in the middle of the glass, whose models are taken untested. A streamed world's sprites, listed by chunk, are asked the same way. A model that pokes past its block's box (there should be none) is kept, not dropped: the mask only ever skips a test that could have dropped something.

Inside a block, each instance has a `Bound` filled once, in `append_block`, after `shift_block` has written the final position. The cull reads that array and does not touch `m[]` or the mesh. `mesh_measure` runs at load (`arch3d_load`, ground patches). `bound_n` is the triangle count that produced the local box. A shared mesh is measured once.

The world box is the local box through the instance. The half-size is the local half-size times the absolute columns of `m[]`, so a rotated or scaled model stays inside. The box is larger than the triangles. It can keep a model that is actually just off screen. It does not drop a model that still has a vertex in view.

A sprite faces yaw and stands upright at any pitch (`docs/sprites.md`, Upright). Its box is half the width on X and Z and half the height on Y, centered on the flat. With the lean on (`flatlean 1`, off by default) it tilts with the view by at most `FLAT_LEAN_MAX` (50 degrees, `flat_facing`), and the box is widened to `h/2 * sin(FLAT_LEAN_MAX)` on X and Z when that is wider. A flat with `w` or `h` below 1 is omitted. `draw_flat` already skips those. Sprites are not blocked by spans.

With no spans and no bounds (a single renderfall model, or a null camera), the old path remains: measure from the triangles if needed, and list everything when the camera is null.

A model that moves (`docs/interact.md`) has the box of its whole sweep baked in its place, and its block's span grown to hold it, so neither drops it wherever it has swung to.

## The order they are drawn in

The cull's list is in the place's storage order, which is no order on the glass: a far house was drawn, then the near one over it, and every pixel of the far one was read, textured and written, then written again. `draw_frame` sorts the list nearest first before the model pass (`order_near_first` in `draw.c`), so the far house's pixels fail the depth test and the card writes nothing for them. The Voodoo 1 has no early reject, it still walks those pixels, but a failed pixel skips the colour and depth writes.

- Near is the distance from the camera to the model's box, 0 inside it: the room the camera stands in goes first.
- The ground (mesh id 0) goes last whatever its distance. It lies under everything, the camera stands on it, and what stands on it hides much of it.
- A counting sort into 64 steps of the far clip: two walks of the list, no compares, and models at one step keep the place's order. One square root a model.
- The window pass reads the same list. The light decals, the sprites and the automap do not depend on the order.

`nearfirst 0` in the console draws in the place's order again, to compare the frame time on the card. What it saves depends on the overdraw the occlusion step left: little in a dungeon corridor, more in a town, where occlusion drops only about one model in seven. It is not measured on the 233.

## Occlusion

The frustum is a pyramid, so a wall in front of the eye still leaves every box behind it inside the view, out to the fog. The occlusion step removes those. It is a coarse depth picture built on the Pentium, after the frustum and before anything goes to the card.

1. The picture is cut into cells of 16 x 16 pixels (`OCC_CELL`), 40 x 30 at 640 x 480. Each cell holds one float: 1/z of a cover, or 0 for none. The grid is sized for the largest view (50 x 38 at 800 x 600, `OCC_W` its row stride); a smaller view uses its top left, its cells found from pixels clamped to the view, and the rest never written. A height that is not a whole number of cells (300, 600) leaves a last row partly off the glass, which stays open.
2. The nearest models in the frustum list put their front faces into the cells. A face that covers all of a cell writes it, with 1/z of the farthest point that face can have in the cell. A face that covers only part of a cell lists itself on that cell instead.
3. A cell that no one face covers can still be covered by the faces listed on it together: a wall and its floor, two panels, a door leaf in its frame. The seam pass cuts those faces out of the cell. If nothing a pixel could land in is left, the cell is covered, at the farthest bound of the faces that took part.
4. A model or sprite is dropped when its screen rectangle lands only on covered cells, and every one of them is nearer than the nearest point of its box.

`scene_visible_sprites` reads the cells that `scene_visible_models` wrote in the same frame, so call the model list first, as `draw_frame` does. Sprites never hide anything: a flat has see-through texels.

`scene_box_visible` tests any world box against the planes, view, and cells that the last `scene_visible_models` call left, the same frustum and occlusion test a model gets. `scene_box_ask` is the same test asked only about the planes named (`SCENE_PLANES_ALL` for all six), and gives back the ones the box crosses, as a block's box does for its models: a box inside one already wholly inside a plane need not be asked about it. The light pass asks each light's decal box about all six and each decal only about the planes the light's box crossed, none for a light wholly in view, whose decals then go to the cells alone (`docs/lighting.md`). Call either only after the model list of the same frame.

### Why it never drops a visible model

Each rule errs toward drawing:

- A face is a cover only when `draw_frame` draws it. A plane of two or more triangles has to pass the same normal test, now the model pass's own to the bit: `modelview_faces`' sum, in mesh space, on the eye in mesh space that `xf_build` works out with `modelview_build`'s sums (`Xf.e`), before any corner is turned. It turned the face's normal and first corner to the view first, 33 multiplies and adds a face where this is 8, and about half a model's faces are backs; the cells the same to the bit in every bench pass, the cull 61 to 58 us in the streamed town, 53 to 51 in the hold. A single triangle is drawn from both sides, so it counts from both sides. Every triangle needs a texture slot; slot `0xffff` is never drawn, so that face covers nothing.
- The outline has to be convex. A notched face would cover its notch. The loader fans a plane from corner 0 (triangle k is corners 0, k+1, k+2), so the polygon is rebuilt exactly from the fan. A face whose triangles are not such a fan is not used. After clipping and projection, every corner must turn the same way (to within `OCC_BEND`), and x may reverse direction only twice on the way round, which refuses a polygon that crosses itself.
- Outline corners are where the card puts them: `camera_project`'s sums, then `df_snap16`, the same 1/16-pixel snap `glidedraw.c` applies (see the clipper below). The clip walks an edge from its inside end, as `drawmodel.c` does.
- A cell is written whole only when the outline holds the cell grown by `OCC_EDGE` (1/16 pixel) on every side. A corner the clip made can land one snap step from the one `drawmodel.c` sends, so an edge may sit 1/32 pixel off; the margin covers that and the fill rule. Each row's run of cells is solved per edge, and the two end cells are then checked edge by edge, so rounding in that division cannot let in a cell the outline misses.
- The depth is a lower bound on 1/z. It is the larger of two bounds: the farthest clipped corner, and the face's plane at the cell corner where that plane is farthest. The plane uses Newell's normal and is pushed back to the face's farthest corner, so a slightly bent face is never nearer than its plane. Over a pixel, the plane gives `1/z = -(n . ray) / d` for the ray `((sx - 320) / focal, (sy - 240) / focal, 1)`, which is linear in the pixel. A seam cell takes the farthest bound of the faces that covered it.
- The box test uses the view-space box around the world box: the center plus half-sizes through the absolute camera rows, the same trick as `instance_world_box`. Its nearest depth and its screen rectangle hold every corner. A box that reaches nearer than the near plane is never hidden. The rectangle is clamped to the glass, because a part off the glass has no pixels.
- A box has to be `OCC_SLACK` (0.1% of 1/z) farther than a cell, so a sign or a door flush with its wall stays.
- A model that a nearer cover already hides adds no faces of its own. That is safe: anything it would hide is farther, behind the same nearer cover. This check runs while faces are still going in, so it reads whole cells only, never a seam.

### The seam pass

Interiors are made of junctions. A room is one model whose walls, floor and ceiling meet along lines, and a door sits in a frame. With one face per cell, every junction was a staircase of empty cells, and any room box behind crossed one. In Daggerfall's castle at far 8192, facing a closed door, the frustum kept 473 models, 176 were drawn, and 4 had a pixel on the glass.

- While a face fills its cells, every cell it touches but does not hold is listed: up to `OCC_PART` (8) faces per cell, the nearest kept.
- A listed cell is resolved by cutting. It starts as the cell, grown by `OCC_EDGE`. Each face, nearest first, is cut out of it: what is left of a convex piece outside a convex face is one convex piece per edge, outside that edge and inside the ones before it. An edge with the whole piece on one side cuts nothing. At most `OCC_PIECES` (8) pieces are kept, or the cell stays open.
- A piece left over is closed only when the card cannot put a pixel in it. Either it is thinner than `OCC_NOISE` (1/4096 pixel), which is only rounding from the cuts, the trace of an edge two faces share: both were snapped to the same 1/16 pixel, and the card's fill rule puts every sample on a shared edge in one of them. Or no sample point lies within `OCC_SNAP` (1/16 pixel) of it. Every half pixel is tried, so this holds whether the SST-1 samples pixel centres or corners. The test walks each half-pixel row of the piece and solves its x run, so a long sliver costs one step per half pixel of its height.
- A T-junction stays open. Where a wall ends partway along the floor's longer edge, the wall's corner snaps a hair off the floor's line, and the wedge between them is a crack the card leaves, a pixel here and there. Anything behind can show through it. The ARCH3D loader now welds them inside a model (see T-junctions below); one between two placed models is still a T-junction.
- A loader point that lies along an edge snaps up to 1/32 pixel off it, so an outline can turn the wrong way by a hair. `poly_convex` lets a dent pass when it is no deeper than `OCC_SNAP` (1/16 pixel) from the chord. `occ_fill` and the seam pass treat an outline as the meet of its edges' half-planes, which for such a dent is the dented face itself, never more.
- The pass is lazy. A cell matters only when a box test lands on it, and a visible box stops at its first open cell, so `occ_hides` resolves a listed cell the first time it meets it, once every face is in, and `sc_tried` keeps the answer for the frame. Running it on every listed cell up front cost three times as much.

### What counts as a candidate

- Mesh id 0, the ground, is skipped. Nothing is under it.
- The model's box has to be nearer than `OCC_NEAR` (4096), and its screen rectangle at least 3 x 3 cells, unless the box reaches the eye.
- The `OCC_MODELS` (48) whose boxes cover the most of the glass are the candidates; a box around the eye counts as more than the whole glass. They are then written nearest first, so one already behind the cells is skipped. At most `OCC_FACES` (128) faces are written per frame, and `OCC_FACES_NEAR` (64) while what the frustum reaches (the far clip, or the fog's solid edge if nearer) is no farther than `OCC_FAR_NEAR`, twice the engine's default far: 1400, a place loaded whole (a house's inside, LEVELFALL's default views excepted). GFALL draws a streamed level, its dungeons by block among them, to 4096 (`apps/gfall/main.c`), past that, so they keep the full budget. In `tools/drawbench`, over 48 standpoints at each of the place's flats in Privateer's Hold and in Daggerfall's castle, 64 faces let through 1 polygon a frame more than 128 in the hold and none in the castle, for 14% less of the engine's frame (cull 82 to 67 us and 78 to 64 us, host); at LEVELFALL's 8192 in the castle, 128 still held back 17 polygons a frame more, so its long views keep the full budget. At GFALL's 4096 64 faces would take 15% off the frame (the hold by block 121 us to 101, the castle 180 to 149) and let through 1 polygon a frame more by block and none in the castle, but 13 more (63 to 76) over the hold's standpoints: whether those cost the Voodoo more fill than the Pentium saves is a check for the 233 (`docs/gaps-to-fix.md`), so the budget stays as it is there.
- Candidates used to be the nearest 32 within 640 units, with 96 faces. A castle hall's walls are farther than 640, so they never covered anything, and in a hall the budget went to the chairs and torches by the camera. One room in the castle drew 603 of 1235 models with 49 occluders; it now draws 133. Ranking by screen area and raising the budget were measured separately on the host: area alone, at 32 and 96, took that room to 184; nearest-first with 2048, 64 and 192 took it to 114 but doubled the cull's time. Area with 48 and 128 is between them in both.
- A face needs `OCC_FACE_AREA`, an eighth of a cell, after clipping. Alone it covers no cell, but a door jamb or a beam end still closes a seam. Faces are clipped to the near plane and to the picture plus `OCC_MARGIN` (16 pixels), so a wall that fills the glass also fills the border cells. A face wholly behind the eye or off one side is dropped before its normal is worked out. There is no far plane: a wall that runs into the fog still hides what is farther.
- Floors and ceilings are covers like any other face. A model under a floor, seen from above, goes.

### Budget

These figures come from a host run of 3000 views beside random models in each place. Each view was drawn into a full 640 x 480 software Z buffer that models `drawmodel.c`'s clipper and the card: the same clip planes and inside-first cuts, corners snapped to 1/16 pixel, samples at pixel centres, and one side of a shared edge taking a tie. No pixel of any dropped model or sprite would have passed the depth test.

| Place | Frustum kept | Occlusion dropped | Sprites dropped | Lost pixels |
|---|---|---|---|---|
| Privateer's Hold | 60110 | 29971 (49.9%) | 8640 | 0 |
| Daggerfall castle, far 1400 | 71188 | 34620 (48.6%) | 8620 | 0 |
| Daggerfall castle, far 8192 | 636880 | 465045 (73.0%) | 154928 | 0 |
| Daggerfall city | 40220 | 5607 (13.9%) | 722 | 0 |

The frustum counts are higher than the first run's because the cull now reaches the fog's first solid table entry (the fog paragraph near the top), not 1100.

The second round of LEVELFALL screenshots, castle, far 8192, models drawn out of 1235. "Before" is the card's own count with the nearest-640 candidates; "now" is the host, with poses rounded to whole units.

| View | Before | Now | Occluders before, now |
|---|---|---|---|
| Door | 33 | 28 | 43, 128 |
| Stair hall | 251 | 79 | 27, 128 |
| Thrones | 38 | 16 | 70, 128 |
| Corridor | 8 | 9 | 64, 128 |
| Room | 21 | 23 | 68, 128 |
| Large storeroom | 603 | 133 | 49, 128 |
| Long corridor | 21 | 16 | 10, 128 |
| Corridor to a far room | 73 | 38 | 26, 128 |
| Outside the rooms, in the void | 106 | 108 | 96, 128 |

From outside the rooms every wall is seen from its back, which `draw_frame` does not draw and so is never a cover. A player is never there.

The three castle views from LEVELFALL's screenshots. Tris are front faces only.

| View | Far | Frustum | Before the seam pass | Now | Really visible |
|---|---|---|---|---|---|
| Door | 8192 | 473 models, 6808 tris | 176, 2945 | 46, 1047 | 4, 69 |
| Hall | 8192 | 378, 5356 | 275, 3975 | 148, 2373 | 24, 464 |
| Corridor | 8192 | 558, 6947 | 290, 3945 | 46, 678 | 6, 92 |
| Door | 1400 | 38, 627 | 24, 464 | 5, 107 | 4, 69 |
| Hall | 1400 | 30, 551 | 29, 535 | 23, 444 | 15, 352 |
| Corridor | 1400 | 38, 521 | 28, 455 | 6, 78 | 5, 72 |

What was left at far 8192 was mostly T-junctions: the floor line of a room and the split walls behind pillars. See T-junctions below for what welding them inside each model did.

On the host, per frame in the hold, the whole cull took about 0.021 ms (0.017 with the old candidates), against 0.011 ms of vertex work for the frustum's list, of which it removed 0.005 ms. In the castle at far 8192 it takes 0.044 ms (0.028 before), worst 0.125. Each removed triangle also skips Glide's triangle setup on the Pentium and the fill on the Voodoo, which a hidden room still pays for when the Z test rejects it. It removes about 0.060 ms of vertex work there. Outdoors it is about even. These are host numbers, not a measurement on a Pentium MMX 233. The target's own code says otherwise outdoors: see the next section.

### When occlusion does not pay

`tools/drawbench` times `draw_frame` in the target's own build (i686, `pentium-mmx`, x87) under wine, with a `glide2x.dll` that draws nothing. The camera stands at a place's start and turns once round, and then (in a town) turns at each of a grid of standpoints round it, its eye clear of every model's box. Per frame, on a 4.4 GHz host (the 233 is taken as 50 or more times that), with the cells built every frame and with the switch below:

| Place | Frame, every frame | Of it, the cells | What they hid | Frame, resting |
|---|---|---|---|---|
| Privateer's Hold, at the start | 116 us | 65 us | 16 models, 308 faces, for 71 written; 108 polygons fewer to the card | 114 us (rests 4% of frames) |
| Daggerfall loaded whole, 81 standpoints | 58 us | 17 us | nothing | 42 us (rests 100%) |
| The stream at Daggerfall, 41 standpoints | 100 us | 52 us | 2 models, 15 faces, for 55 written; 7 polygons | 69 us (rests 71%; 4 polygons more to the card) |

In a town the cells are built from walls whose fronts face streets, and what is behind one is mostly past the fog or already out of the frustum; a hidden house is rare. Building them cost a third to half of the engine's frame there for nothing. Indoors they pay many times over. Those town figures are at the engine's default far, 1400. GFALL draws the stream to 4096 (`apps/gfall/main.c`), and there a street sees far enough for the cells to hide houses: at Daggerfall's start they rest 37% of frames (85 faces written, 23 models and 170 faces hidden, the frame 141 us on the host with 260 polygons to the card), and over the standpoints not at all (126 written, 39 models and 266 faces hidden, 193 us). The rest follows what they hide, at either distance: at the start, built every frame (`occrest 0`), the frame is 179 us with 245 polygons and 260 triangles to the card, resting a third of the time 134 us with 260 and 282.

So the cells rest while they do not pay (`scene_set_occlude_rest`, console `occrest`, default on). A frame that built them is judged as the next one starts, after the sprites have been through them: it paid when the faces it hid, each hidden model's faces (its triangles when it has no face list) and 1 a hidden sprite, are at least `OCC_PAY_RATIO` (1) times the faces written into the cells. After `OCC_IDLE_FRAMES` (16) built frames in a row that did not pay, the cells are built only one frame in `OCC_PROBE` (8); the first probe that pays builds them every frame again. A frame that does not build them leaves no cells, so it draws what the frustum keeps, as `occlude off` does: resting never hides anything, it only draws more. `scene_occlude_wake` builds them every frame again until 16 more built frames show they do not pay. `gfx_prepare` calls it for each new place, and `draw_frame` calls it each frame the automap marks (`docs/automap.md`), because the automap counts what a frame draws as seen: a dungeon's or a house's map never sees through a wall the cells would have closed. `scene_occ_pay` gives the last frame's hidden faces and whether the cells rest; check_engine's `check_occlusion_rest` holds the rule.

What keeps it cheap:

- 16-pixel cells. 8-pixel cells hid more, at about twice the cost. The 40 x 30 grid is 4.8 KB, and the largest view's 7.6 KB; either fits in the Pentium's data cache.
- A face that can change no cell is not filled (`occ_covered`): the most it could give any cell of its touched box is the larger of its far bound and its plane at the box's four corners (the plane is linear), and when every cell there already holds a nearer cover the fill would write nothing and list nothing. A quarter to half of the faces written in a dungeon are such, behind nearer covers already. They still count against the budget and keep their slot, so the cells are the same to the bit (`tools/drawbench`'s `BENCH_CELLS=1` checksums every cell after every frame). The test needs only the outline's box, so it runs before the edges are set up (a divide an edge), which a skipped face then never pays for.
- A row's touched run is walked in its three parts (listed, written, listed) with the row's base taken once, and a listed cell is given its column and row, which were a division and a remainder by `OCC_W` (50) a cell; the box of listed cells widens once a row. `df_ifloor`, the cells' floor, takes the sign of v less its rounding where it compared, and `df_absf` is `fabs`: on the x87 each of those compares was an `fcom` and an `fnstsw` (`docs/glide.md`). The fill's per-cell compares and `occ_hides`' compare the floats' bits (`OccCellBits`): a cell, the far bound and a box's depth are never negative, and non-negative floats order as their bits do (a negative w reads below the far bound, as it is); the render passes run the x87 at 24 bits, where a float stored is its register's value. `box_screen` picks the less and the more of t * i0 and t * i1 by the sign of t (i0 >= i1 > 0), not by a compare; its half-sizes take the view rows' absolute values worked out once a view (`View.arx` and the rest, `sc_view_build`), where each box took nine `fabs`, and its near test reads the bits (`DF_NEAR` is above 0, so a depth of either sign below it has the lesser bits): the cells the same, no change on the host, an `fcom` and an `fnstsw` and nine `fabs` fewer a box on the Pentium, unmeasured there. Together, on the host, the cull 63 to 55 us in the hold, 66 to 58 in the castle, 95 to 81 in the hold by block, 130 to 111 over the streamed town's standpoints at 4096, the cells unchanged.
- A row of cells is one multiply per edge, not a test per cell. The same solve gives the run a face only touches. The edges are sorted once a face into those that bound a run from the left, from the right, and the flat ones (`occ_run`), so a row asks no edge which side it is on: on the x87 each such ask was an `fcom` and an `fnstsw`, two a row and an edge. The runs are the same (a most and a least, in any order). A row that has a full run as well walks the edges once for both (`occ_run2`), each edge's `eb * y` worked out once for the touched and the full run, where two calls walked them twice: the cells the same, the cull 97 to 93.5 us over the streamed town's standpoints, 71 to 68 in the hold by block, 50 to 48 in the hold. Testing each corner against the five planes once (outcodes) for the off-side test and the clip's counts measured nothing while each test was still a float compare; with the tests as signs (`cv_code`: each distance plus 0, its sign bit, the same five sums as `cv_dist`) they are kept, as are the clip's inside tests and the projection loop's farthest depth and duplicate corners as bits. The host shows no change, the cells are the same; on the Pentium they take some 25 `fcom` and `fnstsw` off each face written (five planes by its corners), unmeasured there.
- A plane is transformed once per corner and clipped once, not per triangle. A plane it does not cross does not clip it.
- A row's run ends go to cells by the float's own bits (`occ_cell_floor`, `occ_cell_ceil`): a run never leaves the box of cells it started in, so its ends are from 0 to the view's width, and the cell is the mantissa with its hidden bit shifted down by the exponent (with `OCC_CELL_SHIFT`), a part shifted out rounding the ceiling up. Integer steps only, where `df_ifloor` was a chain of dependent x87 adds, a store and a reload, four a row; every float from 0 to 2048 gives `floor` and `ceil` of v / 16 but the 8 smallest denormals, where v / 16 itself underflows to 0 (as it did in `df_ifloor`'s product). A face the model pass already found an exact fan (`Face.fan` 1, `drawmodel.c`: the same positions, picture and texels) skips `occ_face`'s compare of its triangles' shared corners, six float compares a triangle. The cells the same to the bit; on the host the cull 105 to 103 us over the streamed town's standpoints, 77 to 75 in the hold by block.
- The seam pass is lazy, skips a cell none of whose faces is nearer than its cover, cuts into its output slots instead of copying pieces, and runs the sample test only on what is left at the end. The pieces a face leaves go into the second of two lists, swapped after each face (`occ_seam`'s `lists`), where they were copied back into the first, corner by corner: the cells the same, within noise on the host (the hold and the castle a microsecond or so less).
- Only the rectangle of cells written or listed last frame is cleared.
- `take_visible` reads a scene's stored boxes (`Scene.bounds`) where they lie, the answer `sc_model_box` gives when there are any, without a call into `scene.c` and six stores a model in view: the lists the same, on the host the cull of Daggerfall loaded whole 5.25 to 4 us, the hold by block 70 to 68.
- `occ_build` puts every visible model's box on the glass to rank its candidates, and keeps the rectangles by their place in the list (`g_rect`, the first 1024); `occ_filter`, next on the same list with the same view, takes them where it put each box on the glass again (`box_screen`, two divides a box), and walks the cells with them (`occ_rect_hides`). A model the build passed over before its box (no faces, the ground) is put on the glass by the filter as before; the sprites' filter keeps its own. The visible lists the same, the cell checksums too; on the host the cull 51 to 49 us in the hold, 55 to 52 in the castle, 57.5 to 55 in the streamed town.
- Pixel to cell is a multiply and `df_ifloor`, never a C cast. On the x87, GCC turns a cast into `fnstcw`, `fldcw`, `fistp`, `fldcw`, about 30 cycles. `df_iround` adds 1.5 * 2^23 so the store rounds, and reads the low bits. `scene.o` has no `fldcw`.

### Debugging

- `occlude off` keeps the frustum and skips this step. Compare a frame with it on.
- `covers on` washes the covered cells green, seam cells included; with it on, every listed cell is resolved so the picture is complete. One quad is drawn per run of cells in a row. A model or sprite whose box lands only on green, and is behind it, was not drawn. Default off.
- `stats` prints `occluders`, the faces written into the cells, and `occluded`, the models and sprites they dropped, on the last world frame.

### T-junctions

`arch3d.c` builds each face from the file's points:

- A face lists its points as byte offsets into the model's point table, which holds `points` (header offset 4) entries of 12 bytes from the offset at 48. In v2.6 and v2.7 the reference is that byte offset. In v2.5 it counts 4 bytes a point, so the point is `reference / 4`. The loader used to read v2.5 references as indexes and multiply by 12. The 8 v2.5 records (41500-41505, 41509, 41510) then read points from three times past their tables, out in the rest of the file: coordinates in the millions, faces collapsed to one point. Each now reaches exactly the radius in its own header (246 for 41500, 1803 for 41510). A reference outside the point table now skips that face and is counted (`arch3d_bad_refs`); none of the 10,237 records has one. `check_dagger` checks 41500.

- A point that lies on the straight line between its neighbours, within `STRAIGHT_NEAR` (4 file units, 1/64 world unit), is dropped (`straighten`), and so on until only the real corners are left. The old rule measured the turn seen from two points back and dropped anything under 0.6 degrees. A door jamb or frame is 2 units wide, and its real corners turn less than that: 477 faces in `ARCH3D.BSA` lost a triangle-sized piece, up to 16% of their area. That is the door with a chunk missing. With the distance test none loses area. `check_dagger` checks model 457's jambs.
- Then `weld` looks at every other face of the same model. Where one runs along this face's edge and ends inside it, its corner is inserted into this edge, on the line, with texel coordinates interpolated along the edge. The two faces then share that seam exactly, the card leaves no crack, and the occlusion cells close over it. A corner where a face only touches the edge from another direction is not inserted: it closes no seam.
- Keeping every file point instead of straightening was tried. It removed three quarters of the in-model T-junctions on its own, but it left corners on a model's outer edges that the next model's face, along the same line, does not have: a new T-junction between models, which opened a row of cells along the stair hall's floor and drew 124 models instead of 79.
- Faces are fanned from the corner whose first triangle is largest (`fan_apex`), so the face normal comes from a real triangle. An inserted corner next to the apex makes a zero-area triangle that the card skips and that keeps the fan exact. With all points, 2 faces in the archive are not convex, and their fans from that corner still cover them exactly.
- A face can now have up to 32 corners. `OCC_POLY` is 24, `GLIDE_POLY_MAX` 32, and `FACE_MAX` (`draw_internal.h`) 26.

A face looks only at the corners inside its own box (WELD_NEAR wider): the model's corners are sorted by x once (`corners_sort`), the box's run of them found by a binary search, and kept in table order, so the weld is the same to the bit as a scan of every corner. The counting pass keeps each welded face (`g_kpts`, up to 4096 points a model; these tables are about 150 KB more, static) and the emitting pass takes it instead of welding again. All of ARCH3D.BSA loads in 158 ms on the host, 442 before; model 451 in 0.8 ms, 6.8 before (a streamed town parses its meshes one a frame, `docs/streaming.md`).

Each edge then tests the corners on the face's plane against itself, a divide each: first, whole numbers, against the edge's own box grown by `WELD_MARGIN` (`WELD_NEAR` and one), outside which no corner can lie within `WELD_NEAR` of it, so most cost no divide and the weld is the same. The face's texel coordinates (`face_uv`) and the slit grid's cells (`slit_cell`) cut floats to whole numbers without a C cast's x87 mode switch (`itrunc`, `df_ifloord`; ten of them a face in `face_uv`). Over all of ARCH3D.BSA the corners, texels and slit faces are the same to the bit on the host (checksum over every corner's x, y, z, u and v), and in the target's own code under wine (`tools/drawbench`, `BENCH_MESHES=1`) a model's parse went from 39 to 35 us on average, model 244 (2720 corners, the slowest) from 1744 to 1609. The corners are then sorted by x, y and z, each by a radix sort (four stable passes of 8 bits, ties by number, so the order is the shell sort's), and a face scans the run of whichever axis holds the fewest corners inside its box: a long wall down x is narrow in z, and its x run held most of the model. The corners found, and so the weld, are the same: 34 us a model, model 244 1499 us, the slowest of all 1.54 ms where it was 1.75. The weld is still about a quarter of model 244's parse; skipping the face's normal and an edge's root when no corner is near was tried and gave 1%.

In the castle, T-junctions inside models went from 196 edges in 87 models to 4 edges in 1. The castle's world load went from 12.0 to 17.7 ms on the host. The weld's tables are static, about 260 KB, sized for model 451's 2720 corners.

| View, castle far 8192 | Old loader | Straightened only | Straightened and welded | Really visible |
|---|---|---|---|---|
| Door | 28 | 28 | 4 | 4 |
| Corridor to a far room | 38 | 38 | 32 | 6 |
| Stair hall | 79 | 73 | 73 | 22 |
| Bank vault | 105 | 105 | 104 | 41 |

Over the 3000 random views the weld costs a little: occlusion drops 49.6% of the hold's frustum models (50.0 straightened only), 72.9% of the castle's at far 8192 (73.1), 13.2% of the city's (13.9). A seam welded inside one model can leave a corner on an edge that another model's face also borders. The views above, the ones that were reported slow, gain far more. Lost pixels stay 0 in all four runs.

### Slits

A face that stops a little short of a face of its own model it would meet square leaves a slit the void shows through, black in a dungeon. The playtest found one full height beside the hold's first stair (2026-11-27): model 61218's treads and risers end 2 units short of its side walls at x -64 and 64. It is no T-junction (the faces share no edge), so weld does not touch it. Across ARCH3D.BSA, 827 of 10,237 models have such a face.

`slit_find` (`arch3d.c`) closes them at load, inside one model, on the corner table, before `corners_sort`, so weld then sees the moved corners and inserts the new junctions. `slit_apply` makes the same moves to each pass's face after `straighten`, its texels moved along the face's own mapping. A face F closes onto a face G of its model when:
- they meet near square (`SLIT_SQUARE`: |nF . nG| at most 0.1);
- every corner of F is on one side of G's plane, none on it (nearer than `SLIT_TOUCH`, a quarter unit: F meets G already, as a trim's side does), and the nearest within `SLIT_GAP`, 3 units;
- some corner within the gap has its foot on G's plane inside G (or within `WELD_NEAR` of its edge): F's edge runs along G. Not every corner: the stair's side wall follows its steps, and a tread's nose stands just past its outline;
- and no other face of the model lies between any such corner and its foot, so a floor that meets a wall's front never goes through to its back face.

Each such corner moves onto the plane of the nearest G it closes onto, along G's normal (F being square to G, it stays flat). A tread between two walls closes at both ends. All of ARCH3D.BSA: 11,597 faces closed. The hold's stair: 32 faces, every tread and riser wall to wall. Model 457: 34 faces, 2430 square units more.

- **Cost.** All of ARCH3D.BSA loads in 263 ms on the host, 176 without the pass: some 9 µs a model, about 0.3 ms on the 233. The castle's model 451 takes 1.55 ms, 0.86 without: about 25 ms more on the 233, once a session. A face looks only at faces whose box reaches its own (`g_sbyx`, by the box's lowest x). The tables are static, about 230 KB (a plane, a box and a corner range for each of up to 4096 faces, and a move for each corner). Since 2026-12-04 a model of `SLIT_GRID_FACES` (96) faces or more lists them in a grid of 16 cells a side over its box (`slit_grid`, all three axes: a house's storeys stand over one another), and a face asks only the faces of the cells its box, `SLIT_GAP` wider, reaches, for the faces it may close onto and for those that may lie between: the walk by x had given each face every face that began left of its end, 11.8 million box tests over the archive. The faces closed are the same, to the corner (a checksum of every model's corners over ARCH3D.BSA, before and after): a face that closes onto two at one distance takes the later in the x-sorted list (`g_srank`), the walk's own choice, whatever order the grid gives them in. The castle's model 451 now loads in 1.07 ms on the host, the town's 349-face houses (20020 to 20820) in 0.84 ms (1.24 before); weld is the largest part left (a third).
- **What it does not do.** A slit between two placed models stays open: a mesh is shared by every placement, as with T-junctions. A face that only touches G's plane at a slant (|nF . nG| over 0.1) is left alone. A gap over 3 units is taken as meant.
- **Tests.** `check_stair_slits` (dagger): the stair's 32 faces closed, each wall to wall. `check_jambs`, the hold's triangle count (9392) and its decals through walls (2123) count what closing changed.

### What it does not do

- A T-junction between two placed models stays open. The loader welds only inside one model; a mesh is shared by every placement, so a weld against a neighbour would need a copy per placement.
- A window or a grille is a real opening. In the bank vault the cull draws 104 of 125 frustum models against 41 with a pixel on screen: the cells around each barred window are part wall, part bars and cell interior, small separate models no set of large faces covers.
- There is no portal step and no frame-to-frame reuse. The cells are built again each frame.
- A mesh that is one rigid object larger than the picture is still one box. Its faces can hide others, but the box itself is hidden only as a whole.

### What was tried before

Rectangles cut from each wall lost polygons. Do not bring these back:

- A single depth for the whole picture hid the street beside a wall that did not fill the glass.
- The nearest vertex of a wall as its depth hid a post standing in front of the far end of a wall seen at an angle.
- Joining the rectangles of nearby faces treated the gap between them as solid. Testing only the center of a box against the joined rectangle hid a house whose roof rose above the wall.
- The outer square of a slope reaches into the sky beside the slanted edge. The inner square fixed that one shape, but not a notched face, whose hull covers the notch.

In the seam pass:

- Calling any sliver thinner than 1/32 pixel closed, on the grounds that the card snaps it shut, lost about one pixel in a hundred views. Without the snap in `glidedraw.c` a seam is not watertight on the card, and a T-junction wedge is not a shared edge at all.
- Testing for samples with a 1/16-pixel margin on every piece, shared edges included, was sound but kept almost every seam open: the floor line of a room was a column of open cells again.
- A float reference that rasterized unsnapped vertices reported cracks the card does not have. Check a change against a reference that models `drawmodel.c`'s clipper and the snap.

## A game's own models

A game can draw a few models of its own that it places itself every frame, an arrow in flight say, in any place: one loaded whole, a streamed world, a streamed dungeon. They are `Scene.extra_models` (`nextra_models` of them), an array of `Instance`s that belongs to the game.

- **Drawn after the place's models**, through the same `draw_model` as theirs, so they are lit the same way. Outdoors each face takes its daylight shade by the key light. Indoors they take the place's ambient, as entities do. A mover's light comes from its lights, worked out at load, but a light walk for each model each frame would be too dear in a stream of thousands of lights. They have no decals, and they are drawn before the decal pass, so a pool on the wall behind one stops at its edge.
- **Culled** by `scene_visible_extras`: the box `instance_world_box` makes from the mesh and the pose, against this frame's frustum and fog, and behind this frame's cells. So the call comes after `scene_visible_models`, as the sprites' does. A scene with no models of its own gets the camera's planes and no cells. At most `SCENE_EXTRA_MAX` (64) are drawn a frame. A model with a null mesh is skipped, so a game can keep a fixed array and blank the ones not in flight.
- **Nothing else sees them.** They hide nothing (they write no cells), they are not solid, the use ray and the line of sight pass through them, and they never go on the automap. They are not in `Scene.models`, which the stream owns, so no index of the place's moves.
- **The game moves them.** Neither the stream nor a place's load touches the array. When the stream moves its origin (`docs/streaming.md`), the game moves its models with everything else it owns. A game that sets them from its own state each frame gets that for free.
- **Their pictures.** In a place loaded whole the mesh's triangles name slots in the level's pictures, as the hold's arrow does. In a stream the game reads the mesh into the place's heap (`arch3d_load`), not the session's mesh cache, which `wres_meshes_reset` can empty under it. It paints the mesh once with `wres_paint_by` (its slots and its `slot_keys`), then holds each key with `wres_acquire` for as long as the place lasts. The keys are what `draw_model` notes for `texres`, so the near pictures are sent sharp. Without them a picture stays at its 8 x 8 copy.
- **Cost.** For each model: a box, a frustum test and a cell test, then the model's own transform and faces. An arrow is a handful of triangles, so 16 arrows in flight cost about what one small house does.

Tested in `check_extras` (`check_engine.c`): in view, behind the camera, past the fog, behind a facade's cells, no mesh, the boxes beside the indices, the cap, a scene with no models, the cull off.

## Rays

Three calls put a line through the place's models: `scene_line_blocked` (is anything on the segment: a creature's sight, a sound's wall, the street's talk), `instance_ray` and `instance_ray_any` (one model: the wall cast, a light's shadow rays), and `interact.c`'s `first_wall` behind `interact_cast` (the nearest wall: the use key, a climber's wall each frame, a missile's flight, a blow). They share three quick rejects, each a handful of compares put before arithmetic that divides:

- **Spans first.** `first_wall` asks each span's box (a place's blocks, a stream's chunks) and only the models of the spans the ray enters, as `scene_line_blocked` already did. It walked every model slot: 23,000 in a streamed town, each a box test, for a climber every frame (40 µs a frame on the host while climbing in Daggerfall, 2 to 4 ms of the 233; a couple of µs now). A model in no span is one the stream is not showing (a chunk's far ground while its near ground is up) and was never meant to be solid.
- **The segment's own box.** A span's or a model's box wholly past one side of the box round the segment is out in six compares (`box_off_segment`, `off_ray`), before the slab test, which is six divides, 39 cycles each on the Pentium. A line through a dungeon block passes the boxes of a few of its seventy models.
- **A triangle's corners.** In the model's frame the segment has a box too (`ray_box`, `RAY_BOX_SLACK` wider for rounding); a triangle with all three corners past one side of it is not on the segment (`tri_off_box`), six compares where the exact test (`ray_tri`) is a dozen multiplies. This is the reject `collide`'s gather makes for its triangles.

None changes an answer: `check_hold_rays` holds the line test to a gather and a ray through what was gathered (312 of 312 lines from the hold's start), and the wall cast to every model asked in turn (144 casts). On the host a sight line costs 0.45 µs in the hold and 0.12 µs in Daggerfall's streets; the gather the creatures used before was 0.47 and 0.63.

## The clipper

The clipper in `drawmodel.c` cuts a polygon that crosses the near plane, the far clip, or the picture: a whole ARCH3D face, a sprite quad, or a lone triangle (see `docs/glide.md`). The picture margin is 16 pixels, scaled by `camera_focal()`, and it is computed once per frame. A polygon already inside those six planes is projected directly. A close wall used to be clipped only to a 1600-pixel guard, so a corner was submitted at screen x = -3242. The SST-1 walker then started thousands of pixels off the glass. Distance is the far clip and the fog, not a second test in software.

`glidedraw.c` snaps every vertex's screen x and y to 1/16 pixel (`df_snap16`) before it reaches the card, as the Glide 2 guide asks. The SST-1 takes 12.4 fixed point. Unsnapped, two triangles that share an edge reach the card a fraction apart, and its edge walker drops pixels along the seam. Snapped, a shared edge is shared exactly and the fill rule leaves no gap. The occlusion seam pass counts on that. `df_snap16` adds 1.5 * 2^19 and subtracts it again through a `volatile` float: on the x87 the sum would otherwise stay in an 80-bit register and keep every bit.

A cut edge is always walked from its inside vertex to its outside one. Two triangles that share an edge see it in opposite orders, and a lerp from either end rounds differently. The two cut points then snap to different 1/16 pixels on the card and leave a crack along a wall that crosses the near plane or the glass. The occlusion check found one such crack, a pixel wide, on the diagonal of a wall in the hold. From the inside end, both triangles do the same arithmetic on the same numbers and meet exactly.

## Planes

Each ARCH3D plane keeps a normal and the triangle range it fanned into. The stored normal is the opposite of the first triangle's cross product: that winding points away from the visible side, the same way a ground quad's cross product points down while the patch normal points up. `draw_frame` tests that normal before transforming the range. Two or more triangles are worth the test. A single triangle is drawn directly. A zero normal is drawn too. The test keeps the face when the camera is on the front side: `modelview_faces` in the frame (the camera in the model's frame, one dot product; `docs/glide.md`, The model's transform), `instance_faces` for the automap, the same answer.

Ground is not one 4096-wide mesh. `add_ground` emits 512-unit patches, each with an upward normal, so a patch behind the camera is dropped with the block or the box.

`grCullMode` stays `GR_CULL_DISABLE`. The Voodoo cull would run after the Pentium had already built the triangle.

With the view rolled (`gfx_set_roll`, `docs/glide.md`, The view's roll), the frustum is built from the camera's basis rolled the same way (`scene_set_roll`, `sc_basis`, `camera_rows`). Its side planes are the turned screen's own edges at any angle, with the same slopes as unrolled. A model in the turned screen's corners is kept, and one only in the box round it is dropped. The occlusion cells' view (`sc_view_build`) takes the same rows. Tested in `check_cull`:
- 200 ahead, a model 140 up is kept at a quarter roll either way;
- one 140 to the right is dropped by a quarter roll;
- at 45 degrees, one 110 right and 110 up is off the turned screen's corner and dropped.

## The scene's files

`scene.c` was one file of 83 KB until 2026-11-29. It is now five, sharing `scene_internal.h`: the occlusion cells' sizes and state, the view a frame's cull builds, and the calls between them. Only these files include it; `scene.h` is the interface.

| File | What it holds |
|---|---|
| `scene.c` | Instances and meshes: the rotation, `mesh_index`, `mesh_measure`, rays into a model (`instance_ray`), the line of sight (`scene_line_blocked`), the water at a point. |
| `scenecull.c` | The cull's switches, the far limits and the fog, the view's planes, the box tests, `flat_facing`, and `scene_visible_models`, `scene_visible_sprites`, `scene_visible_extras`, `scene_box_visible`. |
| `sceneocc.c` | Occlusion's cells and state, the occluders chosen (`occ_build`), `occ_hides`, `occ_filter`, the cover counts. |
| `sceneface.c` | One occluder face into the cells: `occ_face`, `occ_fill`, the clip and the convex test. |
| `sceneseam.c` | The seam pass (`occ_seam`) and its pieces. |

A model's box and a flat's reach the cull and the occluders through wrappers (`sc_model_box`, `sc_flat_box`), so the line of sight and the sprites call the statics as before. `occ_build` and `occ_face`, once inlined into `scene_visible_models`, are calls now: one a frame, and one an occluder face (at most `OCC_FACES`, 128).
