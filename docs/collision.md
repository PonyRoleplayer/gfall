# Collision

> Written while Daggerfall was the engine's game: the Daggerfall files, programs and docs named here are on the branch `dagger` (`docs/architecture.md`, The branches). The engine's behaviour described is this branch's.

`CollideHit.wall` and `wall_normal[3]` report the most horizontal contact
normal from a slide (unit length in world space, absolute vertical component
below 0.5). `Body.hit_wall` and `wall_normal` expose the horizontal walking
sweep's result, or the full free-flight sweep's result. These are transient
contacts, cleared on placement and the next step, rather than saved movement
state. A game can use them to decide whether a body is pressing against a
climbable wall; the engine contains no climbing chance, delay or skill rule.

With `tcl 1` the camera is a body: it walks on floors, stops at walls, climbs stairs, and falls under gravity. Read this before editing `src/engine/scene/collide.c`, `src/engine/scene/walker.c`, or the walker's call in `draw.c`.

## The body

Daggerfall Unity's scale is 40 world units a metre (`MeshReader.GlobalScale`, 0.025). Its player is 1.8 m tall with the eye 9 cm under the top (`PlayerHeightChanger`). So the body is 72 units tall, the eye 68.4 above the feet, 32 units across. Gravity is 9.8 m/s², 392 units/s², and a fall gets no faster than 50 m/s.

It is two parts, as the engines of Daggerfall's day stood on stairs:

- **The upper body**, from one step (24 units, 0.6 m) above the feet to the top of the head: an upright ellipsoid, 16 across and 24 tall (half), swept along its motion (`collide_slide`). Walls and ceilings stop it wherever it meets them.
- **The feet**, which stand on the highest floor under the body's footprint: the middle and eight points 70% of the radius out (`floor_under`). Standing, the floor may be up to a step above the feet (a stair: the body steps up) or a step below (down a stair: it steps down, rather than floating off the edge). Falling, the floor is looked for over the whole of that frame's fall.

A floor is a triangle whose normal rises at least `COLLIDE_FLOOR` (11 / 41: a face up to 74° from level, as FALL.EXE lets the player walk up; Slopes, below), either way up: the triangles are two-sided, and ARCH3D winds a floor's normal down, away from the side it is seen from.

The first version was an ellipsoid alone, with a step-up: lift, move, put down. On every stair it rested on the edge on its round bottom and rolled back off, because a step only 6 units a frame never got the middle over the edge. Judging the step by the distance slid did not help either: riding up the edge looked like progress. The split body walks stairs in one frame, and leaves a low obstacle to the feet.

## The sweep

`collide.c` is Kasper Fauerby's method, "Improved Collision detection and Response" (2003). Scale the world by one over the ellipsoid's radii and the body is a unit sphere. A sphere swept along v against a triangle meets:

1. its plane, inside the triangle, at the time the sphere's front reaches the plane; or, if that point is outside,
2. one of its three corners: a quadratic in t; or
3. one of its three edges: a quadratic in t, then a check that the contact lies on the edge.

The first contact over all the gathered triangles, if any before t = 1, stops the body a hundredth of a radius short (`VERY_CLOSE`), and what is left of the motion is projected onto the plane through the contact, facing the sphere's centre: the body slides. Five slides settle any corner. Because the whole motion is tested, no speed and no frame time lets the body through a wall or a floor; a 700-unit move in one frame stops at the wall in hostcheck. Triangles count from both sides.

The slide uses the normal at impact and projects the remaining displacement
directly. Subtracting two nearby positions had rounded small slides
back into the contact surface. A one-part-per-million outward bias keeps
the next sweep from spending all its iterations on the same stair edge.

**Moving away, and from inside.** Two cases were found in Privateer's Hold on the 233, where a body walked and jumped through walls:
- **A plane the body moves away from.** Its face cannot be met, so a body in it can always leave. But while the body is within reach of that plane (distance under 1), the triangle's edges and corners off to its side still can be. A body that had slid along one wall then walked into the end of the next, a wall's edge facing it, because the triangle was skipped whole. Now only the face is skipped; edges and corners are tested until the body leaves the plane's reach.
- **A body already inside an edge's cylinder or a corner's sphere**, by a unit or so. The quadratic's roots then are the way in, already past, and the way out, and `lowest_root` took the way out as the contact, so the body walked on through. Now a body moving deeper is stopped at once (t = 0), and one moving out is let go.

A 10-minute random walk and jump through the whole hold, with every door open, at 9.8 and at 20 m/s², at a steady 60 fps and at uneven frame times up to 0.1 s, never ends a frame 2 units inside anything and never leaves the hold. Before these fixes it left the hold within 5000 frames.

Point in triangle is barycentric (Ericson, *Real-Time Collision Detection*, 3.4), its two weights compared times their denominator, so no divide; the static overlap test for `stuck` is the closest point on a triangle (Ericson 5.1.5).

A corner or an edge the body is moving away from cannot be hit. Both
quadratics have a positive leading term, so `lowest_root` can reject motion
with a nonnegative initial slope before taking a square root. It computes
the entry root with one divide. Edge tests use cross products to measure
motion across the edge. Subtracting squared lengths had produced spurious
hits while landing along a vertical edge such as the throne back in the Hold.

### The numbers

No bare number stands in `collide.c` or `body.c`: each is named where the file starts, with what it is for. The ones a change is likeliest to meet:

| Name | Value | What it is |
|---|---|---|
| `SPHERE` | 1 | The body in ellipsoid space: every "1" of Fauerby's method. |
| `VERY_CLOSE` | 0.005 | The gap a sweep leaves, in radii: a tenth of a world unit. |
| `INSIDE_SQUARED` | 0.96 | Nearer than four gaps short of touching, squared: caught in it (`collide_overlap`). |
| `NOTHING`, `NOTHING_SQUARED` | 1e-6, 1e-12 | A length, or a squared one, too small to be a motion, a normal or a triangle. |
| `ALONG_PLANE` | 1e-7 | A motion's part toward a plane under this never reaches it. |
| `COLLIDE_FLOOR`, `COLLIDE_WALL` | 11 / 41, 0.5 | A floor's normal rises at least that (a face up to 74° from level, FALL.EXE's limit); a wall's less than 30° (`collide.h`). A face of 60° to 74° is both: walked up, and met as a wall. |
| `GATHER_SLACK` | 2 | The frame's gather reaches this far past what the moves can touch. |
| `REACHED`, `NO_MOVE`, `LIFTED` | 0.05, 1e-4, 0.01 | The feet got where they were sent; a move that is none; a slope lifted the body. |
| `LAND_WINDOW`, `SAFE_WINDOW` | 0.5, 1 | How far round the feet a floor counts in the air, and for a place safe to come back to. |
| `FOOT`, `FOOT_ROUND` | 0.7, 8 | The footprint: the middle and eight points 70% of the radius out. |
| `UNSTICK_*`, `g_unstick_lift` | | The rings, directions, first radius and lifts of the unstick search. |
| `SLOT_NONE` | 0xffff | No picture (`mesh.h`): a face with it is not part of the place; a flat or an entity's view with it is not drawn. |

## The gather

Nothing is copied at load but a grid of model boxes: 512-unit cells over the place, each listing the models whose box reaches into it (`collide_use`, rebuilt when the scene or its heap changes, `mem_epoch`). Daggerfall city is 3545 models in a 51 × 51 grid. A streamed scene has no grid: the gather walks its slots' spans and their models, since chunks come and go every few seconds and the grid over all 23,000 slots was a hitch each time (`docs/streaming.md`, Collision).

Each frame `collide_gather` takes one box round everything the frame's moves can reach. For each model in its cells whose box meets it (a stamp skips one met twice), the box goes into the model's own frame (the matrix is a rotation, so its transpose undoes it), and each triangle is tested there against its own corners' range: no transform for the many that miss. The few that are left are turned into the world, scaled into ellipsoid space, given their plane, and kept in a static set of up to 1024 (`COLLIDE_SET`). Every query reads that set.

Faces the loader could not texture (`slot` `SLOT_NONE`) are not part of the place and do not collide.

To put a thing on the ground from outside a step (a corpse, a pile of treasure) there is one call, `collide_floor_at(scene, x, z, top, bottom, &y)`: it readies the scene, gathers a thin column for itself and asks the floor. Callers used to do the three by hand, each with its own box, some of them thousands of units tall and several wide. It replaces the working set, so not between a body's gather and its sweeps. Flats, sprites, never do: Daggerfall let you walk through its scenery and its people; enemies are for later.

## A frame

`draw_frame` calls `walker_step` with the console's camera, when it is the one being drawn, before anything reads it. So GFALL and LEVELFALL both walk, and neither knows: each moves its camera as it always did, and the walker takes how far it moved across the ground as where the body wants to go. Up and down are gravity's; a viewer's Q and E do nothing while walking. A camera moved more than 768 units in a frame was set, not walked, and the body is taken there. So is one in a new place: another `Scene`, or another heap (`mem_epoch`), however short the move, because a door to a house's inside lands the camera 80 units on, through the wall the door is in, and walked there the body stopped at that wall, outside the house's floor, and fell. `walker_place` does the same for a viewer that sets its camera. The doors and levers move after the walker, in the same frame (`interact_frame`, `docs/interact.md`); the gather reads a model where it is now, and a mover's box in the grid is its whole sweep. A door does not push the body: one that swings into it may catch it, and `stuck` frees it.

1. Gravity: `vy -= g dt`, `dy = vy dt`. Semi-implicit Euler, two multiply-adds. `g` is the body's own (`Body.gravity`): `body_init` sets `WALK_GRAVITY`, 9.8 m/s², and a game sets another for its bodies (Daggerfall Unity's player falls at 20 m/s², 800 units/s²). The fall's top speed is the same for every body.
2. One gather round the body: across as far as the move reaches, down by a step and the fall, up by a step and the rise. It reached 2 units over the head before: a jump rose through ceilings and roofs that were never gathered, and a step up under a low ceiling put the head through it.
3. Across. On the ground, the upper body is swept by the move, and what is under a step is walked over. A slope the upper body meets lifts it as it slides. That lift is undone by sliding back down, so the feet do not go forward at their own height into what lifted them (a ladder, a riser too high). If it cannot get back down, it goes on up a slope it can walk: when there is a floor at the new place higher than the feet were and within a step of them (the down step then settles the feet on it); else the body stays where it was. In the air, the whole body is swept, feet to head, and it rides up a slope as it slides. With the upper body alone, the legs went into walls and ledges in a jump, and the feet then found a floor behind them, or none, and fell through.
4. Down: standing, the floor within a step up or down of the feet, and the upper body swept to it, so a low ceiling over a stair keeps the body off it. With no room for the head over a step, the feet go back where they were, their height too: the sweep had got part way up, and the body hung over the step and jittered (the hold's ramp, walked into, seemed to pull the body in and snap it back). Falling: the floor within this frame's fall, landed on with the upper body, which the floor never meets; or, with none, the whole body swept down by the fall. Gravity keeps building downward motion until the feet reach a floor. Losing it at each brush with a riser could leave the body suspended mid-jump.

The gathered set is kept twice: each triangle's corners in the world (`g_world`), and the same triangle in the ellipsoid's space with its plane (`g_set`), which is what the sweeps read. A change of shape (upper body or whole body) marks the second stale, and the next query makes it again from the first (`shape_set`): a scale, a cross product and a square root a triangle. It used to gather again from the same box, grid, model boxes, every triangle's range test and all, twice a frame for a body in the air. A gather makes both in the shape of the moment, so what a step reads is to the bit what it read before.

The whole body is narrower than the upper body at chest height, by up to 2 units. So a body that jumped close to a wall can land with its chest that much nearer the wall than standing allows. It is not seen from the eye, and from inside a body never goes deeper (The sweep, above). An air shape wide enough to contain the upper body would start every jump inside the wall it stood beside.
5. Fallen more than 1024 units below the place's lowest point: back on the highest floor under where it fell, or the last place it stood on firm floor, or on top of the place.
6. The camera goes to the eye.

A camera that moved more than 768 units in a frame was set (`setpos`, a new place), not walked: the body is put where it is and freed if it is caught.

### Bodies and cameras

The rules above are a body's (`body.h`), and a game has as many as it wants, each its own size: `body_init(&b, radius, height, step, eye)` (a person 16, 72, 24, 68.4; a rat 8, 24, 8, 20), `body_place` to set its feet, `body_step(&b, scene, want_dx, want_dz, dt)` with the motion across the ground the game wants this frame, then `body_jump`, `body_landed`, `body_eye`, `body_unstick`. `collide_set_shape` takes each body's radius and upper half as it steps. A body stops at solid entities but its own (`Body.self`, the entity it moves, whose position the game copies from it each frame), and at the walker's body when it is not that one; two bodies that each move a solid entity stop at each other. An entity with no body has no physics, as before.

The engine steps none of them but the walker's. The walker is one body of a person's size that follows the console's camera for the viewers (`tcl`): the camera's move across the ground in, `body_step`, the camera back at the eye (`rig_first`). A game steps its own bodies in its frame and puts its camera on one with a rig (`rig.h`):

- `rig_first(cam, &b)`: at the body's eye, the camera's own turn kept. First person: the player has a body and no visible entity.
- `rig_third(cam, &b, yaw, pitch, distance, scene)`: behind the body, looking at its eye along yaw and pitch. A ray from the eye back to the camera (`collide_ray`, over a gather round it, so a stream's spans serve it as they serve the walker) pulls it in to `RIG_MARGIN` (12) short of the first wall or ceiling, never nearer than `RIG_NEAREST` (16). Third person: the player is an entity the game moves from its body.

Which way the camera turns is the game's. A third person's use and walk-into triggers are its body's, not the camera's (`interact_request_use_from`, `interact_set_body`, `docs/interact.md`).

### A body's size

A body's height and eye can change while it plays: `body_set_size(&b, height, eye)` keeps the feet where they are. A crouch is the game's (its key, its speed, its rules); the engine gives the size and the headroom. Daggerfall Unity crouches to half height, 36 units.

- The collision is the new size at once. A height under a step and a unit is raised to that (the upper body needs some height), and an eye over the height comes down to it.
- The eye eases there: `Body.eye_now` is where the eye is, what `body_eye` and so `rig_first` and `rig_third` read, and `body_step` moves it toward `Body.eye` at `eye_speed`, 240 units a second (`BODY_EYE_SPEED`; a crouch's 36 units in 0.15 s). 0 snaps. `body_place` sets it there, not walked.
- `body_can_stand(&b, scene, height)` is 1 when the upper body at that height, where the feet are, cuts into nothing (`collide_overlap`, so a body resting against a wall has room). The game asks it before it grows the body: grown into a low ceiling, the body would be caught, and the next unstick would carry it out of the room. No taller than now is always 1. It gathers, as a step does: call it between steps, not inside one.

### A game's player

The walker is the viewers' body, and it walks the console's camera from inside `draw_frame`. A game puts its camera on a body of its own, so the two must not both walk. When they did, `tcl 1` in GFALL stood the walker's body and the game's on one spot: each was solid to the other, they shoved each other sideways, and the camera took turns at their eyes, through walls.

`walker_set_game(&player)` hands the walking to the game:
- `draw_frame` steps the walker no longer. It no longer takes a teleport for the console's camera either: the game reads `interact_teleport` and places its body.
- The game's body is the player's to the engine. Creatures stop at it (`entity_blocked`), other bodies push off it, and `stuck` frees it, each by that body's own radius and height.
- `tcl` still reads and writes `walker_on()`, and the game reads it each frame as collision on or off. On, it steps its body. Off, it flies its eye through everything, and its body is solid to nothing (`walker_body` answers 0).

`walker_set_game(0)` gives the walking back to the viewers. The viewers never set it, so they walk as before.

### Jumping and landing

`body_jump` (and the walker's `walker_jump(up_speed)`) starts a jump from a floor: the body goes up at `up_speed` (world units a second, 40 a metre) and gravity brings it down, about `up_speed² / 2g` high (a little less, stepped at the frame's rate: 260 a second rises 86 in the test, 200 rises 47.7 at 30 frames a second). It returns 0 off the ground. How high is the game's to say (Daggerfall's Jumping skill), and so is how fast it walks: the walker goes where the game moved the camera across the ground, so a run is a longer move.

`body_landed` (`walker_landed(&speed, &height)`) is 1 once, on the frame the body comes down on a floor after a fall or a jump: the speed down at the floor and the height fallen from the top of its arc (walking off an edge, from the edge). For the game's fall damage. A body set somewhere (a new place, `walker_place`) owes no landing.

### What it stands on

A triangle carries a game's kind of surface (`Tri.surface`, 0 by default; Daggerfall's floor sound, the ARCH3D plane's byte 4: stone, wood, land, snow, shallow water). The gather keeps it with each triangle, `collide_floor` says the kind of the floor it found (`collide_floor_surface`, 0 when it found none), and a body on firm ground notes the floor under its middle each frame (`Body.surface`), at the same probe that keeps its safe place: no query more. In the air it keeps the last. A game reads it for its footsteps. In ARCH3D.BSA all but 190 of 204,402 planes are stone (wood on 21 models, land on 29, snow and water on none). Tested in `check_engine.c` (`check_body_surface`: two floors of two kinds, walked from one onto the other) and `check_dagger.c` (`check_floor_surfaces`).

### Entities

An entity with a radius (`Entity.radius`, `docs/entities.md`) stands in the way. After the move across, the body is pushed out of every live solid entity its height meets, its radius and the entity's apart, the push swept through `collide` like any move, so it never goes into a wall (`push_off_entities`). For the game's motors, `entity_blocked(scene, self, x, z)` says whether an entity standing at x, z would meet the body or another solid entity, and `walker_body` gives the body's feet. Two that already overlap (born so) may walk apart. Both take the entities near from the registry's near-gather once a place has drawn a frame, and walk every entity before that (`docs/entities.md`, The near-gather).

### Slopes

FALL.EXE has no slope rule. Its floor is whatever a vertical probe from 25 units over the feet to 40 under meets at the next position, any face but a vertical one (`collide_step_player`, `colstuff.c`), and the player goes up onto it. What stops the player on a slope is a probe sphere touching the face. The standing probe is three spheres (`D_00187B6E`, read from FALL.EXE): 34 up radius 7, 41 up radius 11, 65 up radius 16, nothing under 27. The middle one meets a plane through the feet first, when the face's normal y falls to 11 / 41: 74.4° from level. So the player walks up any face less steep than that, as long as a frame's rise stays under the probe's 25.

We follow it. `COLLIDE_FLOOR` is 11 / 41, so such a face is a floor to the body's floor search, and a slope steep enough to meet our upper body before the feet (about 69°: our upper body is one ellipsoid, 16 wide at its middle, where FALL.EXE's lower spheres are 7 and 11) lifts the body as it slides and holds it there (A frame, across). It was 0.7, 45°: the hold's cave slope, mesh 67027's face from x 1216, y 512 to x 1024, y 1024, 69°, could not be walked, and the playtest found it (2026-11-27). A steeper face is a wall, climbed with the skill.

Tests: `check_body_slopes` (engine): up a 69° ramp (473 of its 520), stopped at the foot of a 78° one. `check_hold_slope` (dagger): from the foot of the hold's cave slope to its top, 512 to 1024. Both fail at 0.7.

### Lifts

A body rides a mover that goes up or down under it, with no special case. The gather reads the model where it is now, so a grounded body finds the platform as the highest floor within a step, up or down, each frame. That needs the mover's `Scene.bounds` to hold its whole sweep (`docs/interact.md`, Its box): with only the start pose, the gather skipped a raised platform and the body walked through it.

A body in the air looks `mover_rise()` higher for a floor than the half unit it otherwise allows, so a platform rising into its feet between frames is landed on. It also looks while going up, if that is more slowly than the rise, since a lift catches a jump before its top. Without this the feet were inside the platform, above the window, and fell through. The rise is the fastest mover's anywhere in the place, not this body's. So while any lift moves, the window can also reach a fixed ledge a few units above the feet, but the whole-body sweep in the air keeps the legs out of ledges anyway.

A body is not carried across: a mover that slides sideways moves out from under it.

### Doors

A door's leaf (a mover with `Mover.door`) is solid only while it is shut, at `MOVER_START`, its placed pose. Opening, open or closing, every gather leaves it out, so neither the player nor a creature catches on a swinging or open leaf. Levers, lifts, a portcullis and every other mover stay solid as they are. The use ray and the drawing are not collision: a leaf left out is still seen and still used to close it.

- **The table.** `collide.c` keeps a byte per solid model, none, shut or open, made again only when a mover's state changed (`mover_serial`, moved by `interact.c` at every start, stop, restore and `mover_init`) or the scene did (`Scene.version`, a stream's chunk). A gather reads one byte a model; making it is a pass over the movers, a few times each time a door is used. A place with no door reads nothing.
- **Shut round a body.** A door that shuts on a body standing in it does not hold it or push it. A body's gathers (`collide_gather_body`, every gather in `body.c` but the fall's recovery) put a shut leaf's triangles in and take them out again if the body's shape at its centre cuts them. So the door is open to that body until it has stepped clear, on either side, and solid to it from then on. It is per body: the leaf stays solid to every other.
- **Kept rows.** A door restored open from a save or a block coming back (`mover_set_end`, `mover_restore_motion`) is open to collision too.
- **Locked.** A locked door never leaves `MOVER_START`, so it stays solid.
- **Other gathers** (`spawn_find`'s ring, the third-person camera's pull-in, a game's sight lines) leave out open leaves as bodies do, and count a shut one always.

Test: `check_body_doors` in `check_engine.c`: stopped by the shut door, through it half way through its swing and open, not moved by it shutting round the body and out of it after, solid again once out, restored open and shut, and a mover that is no door solid while it swings.

## Stuck

`stuck` moves the body to the nearest free place: rings of 16 points 8, 16, 32 … 256 units out, each at the feet's height and 24, 48 and 96 above, nearest first. A place is free when the upper body there cuts into nothing and a floor holds the feet within a step; the feet then go onto that floor. With none, it goes back to the last place it stood on firm floor (a floor under its middle, not just the footprint's edge: a body put back on a ledge's very edge slid off again). The same search runs on its own when collision is turned on and when the camera is set.

## Cost

On the host, a step is about a microsecond: the sets near the body hold 2 to 42 triangles in the hold, the castle and Daggerfall's streets. On the 233 that is some tens of microseconds a frame. No allocation after the grid; no float-to-int cast in the frame (`df_ifloor`), so the x87 never changes its rounding mode.

Whether a triangle is a floor is worked out once when it is shaped (`CTri.floor`), not at each of the ten points a step asks a floor of.

Memory: the grid, on the place's heap: a start per cell, a model index per cell a model reaches, and a stamp per model: tens of KB in a city. The gathered set is static: 56 bytes a triangle in ellipsoid space and 36 in the world, 94 KB for the 1024.

Tried on the card (a Voodoo 2 on the 233 machine): it walks the hold, the castle and the streets, stops at walls and climbs stairs. A good first version, not a finished one: the list below is what it lacks.

## Switches

| Console | Effect |
|---|---|
| `tcl 1` / `tcl 0` | Collision on: the camera walks under gravity. Off (default): it flies free, as before. `tcl` alone flips it. |
| `stuck` | With collision on, move out of whatever the body is caught in. |

## Not done

- Doors are models: a closed door blocks, and nothing opens one yet.
- No swimming or climbing in the engine; the game swims its own body. A crouch is a size (A body's size, above). Jumping and the landing's speed are here; the damage is the game's.
- The body rides lifts up and down (Lifts, above), but nothing carries it sideways and it pushes nothing; an entity stops it, and the game's motors stop at it.
- Ladders and the steepest stairs (a riser over 24 units) block.

## Free flight

`body_fly_step` sweeps a body's full ellipsoid through a requested three-axis
displacement. It does not apply gravity, search for a nearby floor, or walk up
steps. It still slides at walls, floors and ceilings and separates solid bodies.
Its last clear point is retained only within the current scene/heap. GFALL uses
this for flying creatures: a walking body's initial floor search could put a bat
on another storey beside stairs, even with gravity set to zero. Host checks move
a flying body into a stairwell ceiling and back down onto its floor.

A flying step asks whether the body is caught (`collide_overlap`, each gathered triangle's closest point) before it moves, only when its feet are not where the last step left them clear: from one frame to the next a flyer's are, and going back to the clear point would change nothing. It asked twice every frame for every bat (2026-12-04).

## Models drawn without collision

`Scene.solid_models` optionally names a positive prefix of `models`. Zero keeps
the existing all-model behavior. A model after that prefix is still culled,
textured and drawn normally, but the collision gather, sight/sound segment
queries and activation wall ray skip it. A game can reserve mesh slots for
moving projectile visuals without making each projectile a wall. GFALL uses
this for ARCH3D arrows. Changing the prefix invalidates the collision cache;
changes to transient visual poses alone do not rebuild its static grid.
