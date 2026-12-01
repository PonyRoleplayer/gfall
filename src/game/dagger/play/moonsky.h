#ifndef DF_MOONSKY_H
#define DF_MOONSKY_H

/*
 * Masser and Secunda in the night sky: the game's side of the engine's
 * bodies on the sky (engine/gfx/sky.h). Read docs/daylight.md (The moons).
 *
 * Once a frame it works out each moon's phase from the game day, gives the
 * engine that phase's picture when the phase changes (once a game day, one
 * small send), and places it by the minute: where it stands, whether the hour
 * and the weather let it show, and how it fades. The numbers are
 * tables/moons.c's. Nothing reads a file but the first time (the two CFA
 * pictures) and again only if the heap they were read into is gone.
 */

/* Call once a frame with the game's minute count (the one the clock counts). */
void moonsky_frame(unsigned long minutes);
/*
 * A place has been entered, under its loading screen: sky is whether it has one. With a sky the two pictures are read now, so
 * the frame night falls in reads nothing; with none (a dungeon, a house) they are not read at all and no moon is placed. Until a
 * place says, the pictures are read the first night frame, as before.
 */
void moonsky_place(int sky);

#endif
