#ifndef GFALL_FOEGEAR_H
#define GFALL_FOEGEAR_H

/* monster_give_equipment's tiers, kept as items on the eventual corpse.
 * See docs/game.md. Slot annotations are GFALL metadata, not DOS ABI. */
#include "game/dagger/tables/settings.h"
#include "game/dagger/play/combat/combat.h"
void foe_equipment(int kind, df_u32 container, df_u32 *slots, FighterInfo *fighter);
/*
 * The hunter's share (ours, docs/game-additions.md 58): a slain creature of a kind FALL.EXE names an ingredient for carries it in its corpse
 * HUNTER_SHARE_PERCENT times in a hundred: a spider its venom, a giant scorpion its stinger, a werewolf its blood, a wereboar its tusk, a wraith
 * its essence, a ghost its ectoplasm, a mummy its wrappings, a lich its dust, an orc its blood, a giant its blood, a nymph her hair, a
 * dragonling its scales, a daedra its heart; a bear's or a sabretooth's big tooth, a rat's small one. FALL.EXE's loot draws ingredients by a
 * table, never by the kind that died. foe_share is the kind's ingredient (an item template), -1 for none (a class enemy, the rest).
 */
#define HUNTER_SHARE_PERCENT GSI(HUNTER_SHARE_PERCENT)
/* What the share's roll is salted with, so it is not the corpse's loot's own draw from the same seed (thing_seed). */
#define HUNTER_SHARE_SALT 0x53484152u
int foe_share(int kind);
/* The share's roll for a creature of kind dead with its keys (place, thing), into its corpse: 1 when the part was put there. */
int foe_share_to(int kind, df_u32 place, df_u32 thing, df_u32 container);
/*
 * A poisoned weapon (monster_give_equipment, moninit.c 236..255, monster_poison_weapon): once the player is level POISON_WEAPON_LEVEL, a class enemy's weapon is poisoned when 1..100 is under
 * POISON_WEAPON_ASSASSIN for the assassin and under POISON_WEAPON_OTHER for the rest, and an orc, centaur or orc sergeant's under POISON_WEAPON_OTHER; the poison is POISON_FIRST + 0..POISON_WEAPON_KINDS - 1.
 * It is kept on the weapon (flags WEAPON_POISONED and the poison in the bits from WEAPON_POISON_SHIFT) and is spent by the first blow that wounds (qkey.c 403..408: poison_apply, then the child is freed).
 */
#define POISON_WEAPON_LEVEL GSI(POISON_WEAPON_LEVEL)
#define POISON_WEAPON_ASSASSIN 60
#define POISON_WEAPON_OTHER 5
#define POISON_WEAPON_KINDS 8
#define WEAPON_POISONED 0x100000
#define WEAPON_POISON_SHIFT 24
/* Four bits: a creature's weapon holds one of eight poisons, a drug the player puts on theirs one of the twelve. */
#define WEAPON_POISON_MASK 0xF
/* A weapon the player poisons from a drug (a group 0 item of index under DRUG_KINDS: the poison POISON_FIRST + DRUG_POISON_FIRST + index): FALL.EXE has no way to; a later addition. */
#define DRUG_KINDS 4
#define DRUG_POISON_FIRST 8
/* Puts the poison (an id from POISON_FIRST) on a weapon. */
void weapon_poison_set(df_u32 weapon, int poison);
/* The poison a weapon carries (an id from POISON_FIRST), 0 for none. */
int weapon_poison(df_u32 weapon);
/* The weapon's poison spent (after a blow that wounded). */
void weapon_poison_spend(df_u32 weapon);
#endif
