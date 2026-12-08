#ifndef GFALL_COMBATDEFS_H
#define GFALL_COMBATDEFS_H

/* Immutable FALL.EXE combat tables and MONSTER.BSA scripts. See docs/game.md. */
#include "engine/core/df.h"

typedef struct FoeDef {
    char name[24];
    int dice, hp_bonus, armor, loot, metal, flags, level;
    int attribute[8], minimum[5], maximum[5];
} FoeDef;

typedef struct AnimScript { const df_u8 *bytes; int size; } AnimScript;

const FoeDef *foe_def(int kind);
/*
 * The creatures' definitions as records (docs/extending.md, 2): FOED (foedef), a row a classic creature kind (FOE_DEFS of them, FALL.EXE's monster table): its name, hit
 * dice and bonus, armour, loot list, the metal that hurts it, flags, level, attributes and its attacks' damage ranges. Cooked into MAIN.DAT and written back into the table
 * foe_def reads, so a mod retunes a creature; the count is the code's. foe_defs_register is called by the game before MAIN.DAT is read (play/gamelists.c).
 */
#define FOE_DEFS 43
void foe_defs_register(void);
const AnimScript *foe_script(int kind);
const AnimScript *foe_type_script(int texture_kind);
/* A creature type's flag for the ranged attack: it shoots from beyond its reach (monster flag 32). */
#define FOE_TYPE_SHOOTS 32
int foe_type_flags(int texture_kind);
int foe_weight(int kind);
int foe_category(int kind);
/* A foe's category by the enchantments that name one (Potent vs, Low damage vs): a class enemy is a humanoid. */
enum { FOE_UNDEAD, FOE_DAEDRA, FOE_HUMANOID, FOE_ANIMAL };
int foe_enchant_category(int kind);
/* The picture archive a mobile wears, without a class enemy's choice of sex (the caller adds 1 for the other). */
int foe_archive(int kind);
int foe_language(int kind);
int foe_parries(int kind);
int foe_texture_kind(int kind);
void foe_corpse(int kind, int *file, int *record);
int foe_flags(int kind);
int foe_loot(int kind);
int foe_hp_bonus(int kind);
int weapon_cif(int index);
int weapon_skill(int index);
int swing_group(int sector);
int swing_hit(int sector);
int swing_damage(int sector);
int swing_sound(int index);
int struck_part(int roll);
int foe_nav_angle(int octant);
int foe_encounter(int table, int index);

#endif
