#include "game/dagger/tables/classic.h"

/*
 * Classic's spell effects and the spells creatures cast (split from classic.c on 2026-11-29). See classic.h and docs/data.md; the sources are named at the head of classic.c.
 */

/*
 * The effects a spell is made of (DFU's EntityEffect properties: classic's group and
 * subgroup, the school, the parameters it supports, the targets and elements it
 * allows, the cost of each parameter as A, B and a flat offset). Classic's
 * dispel spells reach others and the caster (SPELLS.STD's own Holy Touch and
 * Null Magicka do), Jumping is 32 as SPELLS.STD has it.
 */
#define EF(group, sub, gname, sname, school, sup, tg, el, d0, d1, d2, c0, c1, c2, m0, m1, m2) \
    { MAGIC_ID(group, sub), gname, sname, school, sup, tg, el, { d0, d1, d2 }, { c0, c1, c2 }, { m0, m1, m2 } }
static const MagicEffect g_effects[] = {
    EF(0, 255, "Paralyze", "", 25, 3, 30, 31, 28, 100, 0, 28, 100, 0, 0, 0, 0),
    EF(1, 0, "Continuous Damage", "Health", 22, 5, 30, 31, 28, 8, 0, 0, 0, 0, 40, 28, 0),
    EF(1, 1, "Continuous Damage", "Fatigue", 22, 5, 30, 31, 20, 8, 0, 0, 0, 0, 40, 28, 0),
    EF(1, 2, "Continuous Damage", "Spell Points", 22, 5, 30, 31, 40, 8, 0, 0, 0, 0, 40, 28, 0),
    EF(2, 255, "Create Item", "", 27, 1, 1, 16, 60, 120, 0, 0, 0, 0, 0, 0, 0),
    EF(3, 0, "Cure", "Disease", 23, 2, 31, 16, 0, 0, 0, 8, 100, 0, 0, 0, 0),
    EF(3, 1, "Cure", "Poison", 23, 2, 31, 16, 0, 0, 0, 8, 100, 0, 0, 0, 0),
    EF(3, 2, "Cure", "Paralyzation", 23, 2, 31, 16, 0, 0, 0, 20, 140, 0, 0, 0, 0),
    EF(4, 0, "Damage", "Health", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 20, 28, 0),
    EF(4, 1, "Damage", "Fatigue", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 20, 28, 0),
    EF(4, 2, "Damage", "Spell Points", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 20, 28, 0),
    EF(5, 255, "Disintegrate", "", 22, 2, 30, 31, 0, 0, 0, 80, 140, 0, 0, 0, 0),
    EF(6, 0, "Dispel", "Magic", 27, 2, 31, 16, 0, 0, 0, 120, 180, 0, 0, 0, 0),
    EF(6, 1, "Dispel", "Undead", 27, 2, 31, 16, 0, 0, 0, 80, 140, 0, 0, 0, 0),
    EF(6, 2, "Dispel", "Daedra", 27, 2, 31, 16, 0, 0, 0, 120, 180, 0, 0, 0, 0),
    EF(7, 0, "Drain", "Strength", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 1, "Drain", "Intelligence", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 2, "Drain", "Willpower", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 3, "Drain", "Agility", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 4, "Drain", "Endurance", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 5, "Drain", "Personality", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 6, "Drain", "Speed", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(7, 7, "Drain", "Luck", 22, 4, 30, 31, 0, 0, 0, 0, 0, 0, 8, 100, 116),
    EF(8, 0, "Resist", "Fire", 25, 3, 31, 16, 100, 100, 0, 8, 100, 0, 0, 0, 0),
    EF(8, 1, "Resist", "Cold", 25, 3, 31, 16, 100, 100, 0, 8, 100, 0, 0, 0, 0),
    EF(8, 2, "Resist", "Poison", 25, 3, 31, 16, 100, 100, 0, 8, 100, 0, 0, 0, 0),
    EF(8, 3, "Resist", "Shock", 25, 3, 31, 16, 100, 100, 0, 8, 100, 0, 0, 0, 0),
    EF(8, 4, "Resist", "Magicka", 25, 3, 31, 16, 100, 100, 0, 8, 100, 0, 0, 0, 0),
    EF(9, 0, "Fortify", "Strength", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 1, "Fortify", "Intelligence", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 2, "Fortify", "Willpower", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 3, "Fortify", "Agility", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 4, "Fortify", "Endurance", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 5, "Fortify", "Personality", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 6, "Fortify", "Speed", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(9, 7, "Fortify", "Luck", 23, 5, 31, 16, 28, 100, 0, 0, 0, 0, 40, 120, 0),
    EF(10, 0, "Heal", "Strength", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 1, "Heal", "Intelligence", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 2, "Heal", "Willpower", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 3, "Heal", "Agility", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 4, "Heal", "Endurance", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 5, "Heal", "Personality", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 6, "Heal", "Speed", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 7, "Heal", "Luck", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 40, 28, 0),
    EF(10, 8, "Heal", "Health", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 20, 28, 0),
    EF(10, 9, "Heal", "Fatigue", 23, 4, 31, 16, 0, 0, 0, 0, 0, 0, 8, 28, 0),
    EF(11, 0, "Transfer", "Strength", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 1, "Transfer", "Intelligence", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 2, "Transfer", "Willpower", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 3, "Transfer", "Agility", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 4, "Transfer", "Endurance", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 5, "Transfer", "Personality", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 6, "Transfer", "Speed", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 7, "Transfer", "Luck", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 8, "Transfer", "Health", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(11, 9, "Transfer", "Fatigue", 22, 4, 30, 16, 0, 0, 0, 0, 0, 0, 60, 100, 40),
    EF(12, 255, "Soul Trap", "", 27, 3, 30, 31, 60, 68, 0, 40, 68, 0, 0, 0, 0),
    EF(13, 0, "Invisibility", "Normal", 24, 1, 31, 16, 40, 120, 0, 0, 0, 0, 0, 0, 0),
    EF(13, 1, "Invisibility", "True", 24, 1, 31, 16, 60, 140, 0, 0, 0, 0, 0, 0, 0),
    EF(14, 255, "Levitate", "", 26, 1, 1, 16, 60, 100, 0, 0, 0, 0, 0, 0, 0),
    EF(15, 255, "Light", "", 24, 1, 1, 16, 8, 40, 0, 0, 0, 0, 0, 0, 0),
    EF(16, 255, "Lock", "", 27, 2, 1, 16, 0, 0, 0, 28, 120, 120, 0, 0, 0),
    EF(17, 255, "Open", "", 27, 2, 1, 16, 0, 0, 0, 20, 100, 0, 0, 0, 0),
    EF(18, 255, "Regenerate", "", 23, 5, 31, 16, 100, 20, 0, 0, 0, 0, 8, 8, 0),
    EF(19, 255, "Silence", "", 27, 3, 31, 31, 20, 100, 0, 20, 100, 0, 0, 0, 0),
    EF(20, 255, "Spell Absorption", "", 23, 3, 31, 16, 28, 140, 0, 28, 140, 0, 0, 0, 0),
    EF(21, 255, "Spell Reflection", "", 26, 3, 31, 16, 28, 140, 0, 28, 140, 0, 0, 0, 0),
    EF(22, 255, "Spell Resistance", "", 26, 3, 31, 16, 20, 100, 0, 20, 100, 0, 0, 0, 0),
    EF(23, 0, "Chameleon", "Normal", 24, 1, 31, 16, 20, 80, 0, 0, 0, 0, 0, 0, 0),
    EF(23, 1, "Chameleon", "True", 24, 1, 31, 16, 40, 120, 0, 0, 0, 0, 0, 0, 0),
    EF(24, 0, "Shadow", "Normal", 24, 1, 31, 16, 20, 80, 0, 0, 0, 0, 0, 0, 0),
    EF(24, 1, "Shadow", "True", 24, 1, 31, 16, 40, 120, 0, 0, 0, 0, 0, 0, 0),
    EF(25, 255, "Slowfall", "", 25, 1, 1, 16, 20, 100, 0, 0, 0, 0, 0, 0, 0),
    EF(26, 255, "Free Action", "", 23, 1, 31, 16, 20, 8, 0, 0, 0, 0, 0, 0, 0),
    EF(28, 255, "Climbing", "", 25, 1, 31, 16, 20, 20, 0, 0, 0, 0, 0, 0, 0),
    EF(29, 255, "Morph Self", "", 24, 0, 1, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    EF(30, 255, "Water Breathing", "", 25, 1, 31, 16, 20, 8, 0, 0, 0, 0, 0, 0, 0),
    EF(31, 255, "Water Walking", "", 26, 1, 31, 16, 20, 8, 0, 0, 0, 0, 0, 0, 0),
    EF(32, 255, "Jumping", "", 25, 1, 31, 16, 20, 8, 0, 0, 0, 0, 0, 0, 0),
    EF(33, 0, "Calm", "Animal", 26, 2, 30, 16, 0, 0, 0, 60, 100, 160, 0, 0, 0),
    EF(33, 1, "Calm", "Undead", 26, 2, 30, 16, 0, 0, 0, 60, 120, 36, 0, 0, 0),
    EF(33, 2, "Calm", "Humanoid", 26, 2, 30, 16, 0, 0, 0, 80, 140, 60, 0, 0, 0),
    EF(34, 255, "Charm", "", 26, 3, 30, 31, 20, 8, 0, 40, 60, 0, 0, 0, 0),
    EF(35, 255, "Shield", "", 25, 5, 31, 16, 28, 8, 0, 0, 0, 0, 80, 60, 0),
    EF(39, 0, "Detect", "Magic", 26, 1, 1, 16, 20, 8, 200, 0, 0, 0, 0, 0, 0),
    EF(39, 1, "Detect", "Enemy", 26, 1, 1, 16, 20, 8, 200, 0, 0, 0, 0, 0, 0),
    EF(39, 2, "Detect", "Treasure", 26, 1, 1, 16, 20, 8, 160, 0, 0, 0, 0, 0, 0),
    EF(40, 255, "Identify", "", 26, 2, 1, 16, 0, 0, 0, 40, 100, 28, 0, 0, 0),
    EF(43, 255, "Teleport", "", 27, 0, 1, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    EF(44, 255, "Comprehend Languages", "", 27, 3, 1, 16, 60, 68, 0, 40, 68, 0, 0, 0, 0),
};
#undef EF

/*
 * The spells creatures cast (DFU's EnemyEntity lists, classic's), SPELLS.STD's numbers: by monster kind, then a
 * class enemy's seven lists by level / 3: frost daedra's, daedroth's, orc shaman's, ancient vampire's, daedra
 * lord's, lich's, ancient lich's.
 */
static const FoeSpell g_foe_spell_rows[] = {
    { 0, 1, 7 },
    { 1, 1, 10 },
    { 2, 1, 29 },
    { 3, 1, 44 },
    { 4, 18, 34 },
    { 5, 21, 6 },
    { 6, 21, 7 },
    { 7, 21, 22 },
    { 8, 21, 25 },
    { 9, 21, 31 },
    { 10, 23, 28 },
    { 11, 23, 31 },
    { 12, 25, 16 },
    { 13, 25, 20 },
    { 14, 26, 14 },
    { 15, 26, 25 },
    { 16, 27, 22 },
    { 17, 27, 23 },
    { 18, 27, 31 },
    { 19, 28, 51 },
    { 20, 29, 52 },
    { 21, 29, 67 },
    { 22, 30, 8 },
    { 23, 30, 50 },
    { 24, 31, 8 },
    { 25, 31, 10 },
    { 26, 31, 14 },
    { 27, 31, 60 },
    { 28, 31, 67 },
    { 29, 32, 8 },
    { 30, 32, 10 },
    { 31, 32, 14 },
    { 32, 32, 34 },
    { 33, 32, 60 },
    { 34, 33, 8 },
    { 35, 33, 10 },
    { 36, 33, 14 },
    { 37, 33, 29 },
    { 38, 33, 31 },
    { 39, 33, 34 },
    { 40, 33, 60 },
    { 41, ESPL_CLASS + 0, 16 },
    { 42, ESPL_CLASS + 0, 20 },
    { 43, ESPL_CLASS + 1, 22 },
    { 44, ESPL_CLASS + 1, 23 },
    { 45, ESPL_CLASS + 1, 31 },
    { 46, ESPL_CLASS + 2, 6 },
    { 47, ESPL_CLASS + 2, 7 },
    { 48, ESPL_CLASS + 2, 22 },
    { 49, ESPL_CLASS + 2, 25 },
    { 50, ESPL_CLASS + 2, 31 },
    { 51, ESPL_CLASS + 3, 8 },
    { 52, ESPL_CLASS + 3, 50 },
    { 53, ESPL_CLASS + 4, 8 },
    { 54, ESPL_CLASS + 4, 10 },
    { 55, ESPL_CLASS + 4, 14 },
    { 56, ESPL_CLASS + 4, 60 },
    { 57, ESPL_CLASS + 4, 67 },
    { 58, ESPL_CLASS + 5, 8 },
    { 59, ESPL_CLASS + 5, 10 },
    { 60, ESPL_CLASS + 5, 14 },
    { 61, ESPL_CLASS + 5, 34 },
    { 62, ESPL_CLASS + 5, 60 },
    { 63, ESPL_CLASS + 6, 8 },
    { 64, ESPL_CLASS + 6, 10 },
    { 65, ESPL_CLASS + 6, 14 },
    { 66, ESPL_CLASS + 6, 29 },
    { 67, ESPL_CLASS + 6, 31 },
    { 68, ESPL_CLASS + 6, 34 },
    { 69, ESPL_CLASS + 6, 60 },
};

const FoeSpell *classic_foe_spells(int *n)
{
    *n = (int)(sizeof(g_foe_spell_rows) / sizeof(g_foe_spell_rows[0]));
    return g_foe_spell_rows;
}

const MagicEffect *classic_effects(int *n)
{
    *n = (int)(sizeof(g_effects) / sizeof(g_effects[0]));
    return g_effects;
}

int classic_effect_known(const MagicEffect *effects, int id)
{
    int i;

    for (i = 0; i < (int)(sizeof(g_effects) / sizeof(g_effects[0])); i++) {
        if (effects[i].id == id) {
            return 1;
        }
    }
    return 0;
}
