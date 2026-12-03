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

/*
 * How lit the night is by the moons (docs/game-additions.md 3, ours): each moon's lit share of its disc (1 full, 0 new, by its distance from
 * new), times how far it has cleared the painted treeline and the weather lets it show, as the sky draws it, weighted MOON_LIGHT_MASSER and
 * MOON_LIGHT_SECUNDA by their size. 0..1, at minutes, whatever the place: a house or a dungeon has the night outside it. *masser is
 * Masser's part of it, 0..1.
 */
#define MOON_LIGHT_MASSER 0.6f
#define MOON_LIGHT_SECUNDA 0.4f
float moonsky_light(unsigned long minutes, float *masser);

/*
 * The Status box's line of the moons (docs/game-additions.md 15, ours): "Masser is full, Secunda waning." into dst, the phase of each on the
 * day of minutes, said as full, new, waning or waxing (moon_phase: 0 full, 16 new, between them waning, past 16 waxing). Its length.
 */
int moonsky_status(char *dst, int cap, unsigned long minutes);

#endif
