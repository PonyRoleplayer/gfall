#include "game/dagger/tables/classic.h"

/*
 * Classic's items, weapons, materials, armour and loot tables (split from classic.c on 2026-11-29). See classic.h and docs/data.md; the sources are named at the head of classic.c.
 */

/*
 * DFU's ItemTemplates: the small cart and the horse (93, 94), the armour
 * (102..112), the weapons (113..131, the arrow last), the spellbook (132), the letter of credit
 * (275) and gold (276): name, weight in kg, price, hit points, the
 * picture on the ground and on the paper doll, one-handed, blunt, and the
 * paper doll's draw order.
 *
 * An armour piece's paper doll archive here is the female Argonian's,
 * 245: the wearer's sex and body shape move it (item_doll_picture).
 */
static const ItemTemplate g_items[] = {
    { 93, "Small Cart", 400.0f, 150, 0, 0, 0, 213, 1, 0, 0, 0, 0, 0 },
    { 94, "Horse", 800.0f, 1000, 0, 0, 0, 201, 0, 0, 0, 0, 0, 0 },
    { 102, "Cuirass", 12.5f, 100, 4096, 207, 11, 245, 3, 0, 0, 50, 0, 0 },
    { 103, "Gauntlets", 1.25f, 50, 2048, 207, 13, 245, 8, 0, 0, 70, 0, 0 },
    { 104, "Greaves", 2.5f, 80, 3072, 207, 13, 245, 10, 0, 0, 30, 0, 0 },
    { 105, "Left Pauldron", 2.0f, 60, 2048, 207, 13, 245, 17, 0, 0, 60, 0, 0 },
    { 106, "Right Pauldron", 2.0f, 60, 2048, 207, 13, 245, 22, 0, 0, 60, 0, 0 },
    { 107, "Helm", 2.5f, 80, 2560, 207, 12, 245, 27, 0, 0, 0, 0, 0 },
    { 108, "Boots", 2.0f, 50, 2560, 204, 1, 245, 0, 0, 0, 20, 0, 0 },
    { 109, "Buckler", 2.0f, 10, 512, 207, 10, 245, 33, 0, 0, 110, 0, 0 },
    { 110, "Round Shield", 4.5f, 20, 1280, 207, 10, 245, 34, 0, 0, 110, 0, 0 },
    { 111, "Kite Shield", 7.5f, 30, 2048, 207, 9, 245, 35, 0, 0, 110, 0, 0 },
    { 112, "Tower Shield", 12.5f, 50, 2560, 207, 9, 245, 36, 0, 0, 110, 0, 0 },
    { 113, "Dagger", 0.50f, 1, 50, 207, 5, 234, 5, 1, 0, 100, 0, 0 },
    { 114, "Tanto", 0.75f, 3, 50, 207, 10, 234, 22, 1, 0, 100, 0, 0 },
    { 115, "Staff", 2.00f, 5, 300, 207, 7, 234, 21, 0, 1, 100, 0, 0 },
    { 116, "Shortsword", 2.50f, 5, 300, 207, 3, 234, 19, 1, 0, 100, 0, 0 },
    { 117, "Wakizashi", 2.00f, 8, 200, 207, 2, 234, 26, 1, 0, 100, 0, 0 },
    { 118, "Broadsword", 5.00f, 10, 600, 207, 2, 234, 2, 1, 0, 100, 0, 0 },
    { 119, "Saber", 3.75f, 12, 700, 207, 2, 234, 17, 1, 0, 100, 0, 0 },
    { 120, "Longsword", 4.50f, 15, 800, 207, 2, 234, 12, 1, 0, 100, 0, 0 },
    { 121, "Katana", 2.50f, 25, 600, 207, 15, 234, 9, 1, 0, 100, 0, 0 },
    { 122, "Claymore", 7.50f, 30, 1400, 207, 2, 234, 4, 0, 0, 100, 0, 0 },
    { 123, "Dai-katana", 3.50f, 50, 800, 207, 2, 234, 7, 0, 0, 100, 0, 0 },
    { 124, "Mace", 4.50f, 10, 800, 207, 6, 234, 14, 1, 1, 100, 0, 0 },
    { 125, "Flail", 7.00f, 15, 1000, 207, 6, 234, 8, 0, 1, 100, 0, 0 },
    { 126, "Warhammer", 7.00f, 20, 1600, 214, 3, 234, 25, 0, 1, 100, 0, 0 },
    { 127, "Battle Axe", 6.00f, 20, 1200, 207, 4, 234, 0, 1, 0, 100, 0, 0 },
    { 128, "War Axe", 7.50f, 20, 800, 207, 4, 234, 24, 0, 0, 100, 0, 0 },
    { 129, "Short Bow", 1.00f, 10, 50, 207, 8, 234, 16, 0, 0, 100, 0, 0 },
    { 130, "Long Bow", 1.50f, 20, 100, 207, 8, 234, 11, 0, 0, 100, 0, 0 },
    { 131, "Arrow", 0.25f, 2, 1, 207, 16, 0, 0, 0, 0, 0, 0, 0 },
    /* The spellbook every character starts with; without it the book does not open (DFU's template 132). */
    { 132, "Spellbook", 0.75f, 50, 75, 209, 4, 0, 0, 0, 0, 0, 1, 0 },
    /*
     * The clothing (men's 141..181, women's 182..216): the picture on the ground (TEXTURE.204) and on the paper
     * doll (TEXTURE.239 for men, 235 for women: the wearer's body shape moves it, 0 to 3), its draw order,
     * rarity and variants. The weight is whole kilograms of cloth; the price is gold.
     */
    { 141, "Straps", 0.5f, 4, 200, 204, 0, 239, 0, 0, 0, 40, 1, 4 },
    { 142, "Armbands", 0.25f, 1, 15, 204, 0, 239, 4, 0, 0, 40, 2, 0 },
    { 143, "Kimono", 0.25f, 11, 140, 204, 0, 239, 5, 0, 0, 40, 4, 0 },
    { 144, "Fancy Armbands", 0.25f, 1, 15, 204, 0, 239, 6, 0, 0, 40, 2, 0 },
    { 145, "Sash", 0.25f, 4, 120, 204, 0, 239, 7, 0, 0, 40, 4, 2 },
    { 146, "Eodoric", 2.5f, 6, 150, 204, 0, 239, 9, 0, 0, 40, 3, 0 },
    { 147, "Shoes", 0.5f, 4, 125, 204, 0, 239, 10, 0, 0, 20, 5, 0 },
    { 148, "Tall Boots", 1.5f, 3, 300, 204, 0, 239, 11, 0, 0, 18, 2, 0 },
    { 149, "Boots", 1.0f, 3, 300, 204, 0, 239, 12, 0, 0, 20, 2, 3 },
    { 150, "Sandals", 0.25f, 1, 120, 204, 0, 239, 15, 0, 0, 20, 1, 0 },
    { 151, "Casual Pants", 0.5f, 5, 150, 204, 0, 239, 16, 0, 0, 10, 1, 4 },
    { 152, "Breeches", 0.5f, 5, 150, 204, 0, 239, 18, 0, 0, 19, 1, 2 },
    { 153, "Short Skirt", 0.5f, 5, 140, 204, 0, 239, 20, 0, 0, 35, 1, 0 },
    { 154, "Casual Cloak", 1.0f, 5, 140, 204, 0, 239, 21, 0, 0, 90, 2, 6 },
    { 155, "Formal Cloak", 1.0f, 25, 120, 204, 0, 239, 30, 0, 0, 90, 3, 2 },
    { 156, "Khajiit Suit", 1.0f, 10, 110, 204, 0, 239, 33, 0, 0, 10, 5, 0 },
    { 157, "Dwynnen Surcoat", 1.0f, 5, 150, 204, 0, 239, 34, 0, 0, 40, 3, 0 },
    { 158, "Short Tunic", 0.5f, 5, 150, 204, 0, 239, 35, 0, 0, 40, 3, 2 },
    { 159, "Formal Tunic", 0.5f, 5, 150, 204, 0, 239, 39, 0, 0, 40, 3, 2 },
    { 160, "Toga", 0.5f, 7, 50, 204, 0, 239, 41, 0, 0, 40, 3, 0 },
    { 161, "Reversible Tunic", 0.5f, 5, 150, 204, 0, 239, 42, 0, 0, 40, 3, 2 },
    { 162, "Loincloth", 0.25f, 3, 100, 204, 0, 239, 44, 0, 0, 10, 1, 3 },
    { 163, "Plain Robes", 1.0f, 4, 150, 204, 0, 239, 47, 0, 0, 80, 2, 2 },
    { 164, "Priest Robes", 1.0f, 100, 180, 204, 0, 239, 49, 0, 0, 80, 6, 0 },
    { 165, "Short Shirt", 0.5f, 5, 100, 204, 0, 239, 50, 0, 0, 40, 1, 5 },
    { 166, "Short Shirt", 0.5f, 5, 100, 204, 0, 239, 55, 0, 0, 40, 1, 8 },
    { 167, "Long Shirt", 0.5f, 10, 70, 204, 0, 239, 63, 0, 0, 40, 3, 5 },
    { 168, "Long Shirt", 0.5f, 10, 70, 204, 0, 239, 68, 0, 0, 40, 3, 4 },
    { 169, "Short Shirt", 0.5f, 5, 100, 204, 0, 239, 76, 0, 0, 40, 1, 4 },
    { 170, "Short Shirt", 0.5f, 5, 100, 204, 0, 239, 80, 0, 0, 40, 1, 8 },
    { 171, "Long Shirt", 0.5f, 10, 70, 204, 0, 239, 88, 0, 0, 40, 3, 4 },
    { 172, "Long Shirt", 0.5f, 10, 70, 204, 0, 239, 92, 0, 0, 40, 3, 4 },
    { 173, "Open Tunic", 0.5f, 5, 150, 204, 0, 239, 100, 0, 0, 40, 3, 0 },
    { 174, "Wrap", 0.25f, 4, 120, 204, 0, 239, 101, 0, 0, 35, 4, 0 },
    { 175, "Long Skirt", 0.5f, 10, 130, 204, 0, 239, 102, 0, 0, 35, 3, 2 },
    { 176, "Anticlere Surcoat", 1.0f, 5, 150, 204, 0, 239, 104, 0, 0, 40, 3, 0 },
    { 177, "Challenger Straps", 0.5f, 4, 200, 204, 0, 239, 105, 0, 0, 40, 1, 0 },
    { 178, "Short Shirt", 0.5f, 5, 100, 204, 0, 239, 106, 0, 0, 40, 1, 2 },
    { 179, "Long Shirt", 0.5f, 10, 70, 204, 0, 239, 108, 0, 0, 40, 3, 0 },
    { 180, "Vest", 0.5f, 3, 130, 204, 0, 239, 109, 0, 0, 40, 3, 0 },
    { 181, "Champion Straps", 0.25f, 4, 200, 204, 0, 239, 110, 0, 0, 40, 1, 0 },
    { 182, "Brassiere", 0.25f, 3, 120, 204, 0, 235, 0, 0, 0, 40, 1, 3 },
    { 183, "Formal Brassiere", 0.25f, 8, 100, 204, 0, 235, 3, 0, 0, 40, 3, 5 },
    { 184, "Peasant Blouse", 0.25f, 5, 100, 204, 0, 235, 8, 0, 0, 40, 1, 0 },
    { 185, "Eodoric", 2.5f, 6, 150, 204, 0, 235, 9, 0, 0, 40, 3, 0 },
    { 186, "Shoes", 0.5f, 4, 125, 204, 0, 235, 10, 0, 0, 20, 5, 0 },
    { 187, "Tall Boots", 1.5f, 3, 300, 204, 0, 235, 11, 0, 0, 20, 2, 1 },
    { 188, "Boots", 1.0f, 3, 300, 204, 0, 235, 12, 0, 0, 20, 2, 3 },
    { 189, "Sandals", 0.25f, 1, 120, 204, 0, 235, 15, 0, 0, 20, 1, 0 },
    { 190, "Casual Pants", 0.5f, 5, 150, 204, 0, 235, 16, 0, 0, 10, 1, 5 },
    { 191, "Casual Cloak", 0.5f, 5, 140, 204, 0, 235, 21, 0, 0, 90, 2, 6 },
    { 192, "Formal Cloak", 0.5f, 25, 120, 204, 0, 235, 30, 0, 0, 90, 3, 2 },
    { 193, "Khajiit Suit", 0.5f, 10, 110, 204, 0, 235, 33, 0, 0, 10, 5, 0 },
    { 194, "Formal Eodoric", 2.0f, 100, 180, 204, 0, 235, 34, 0, 0, 40, 6, 3 },
    { 195, "Evening Gown", 2.5f, 10, 200, 204, 0, 235, 37, 0, 0, 40, 3, 2 },
    { 196, "Day Gown", 2.5f, 10, 200, 204, 0, 235, 39, 0, 0, 40, 3, 2 },
    { 197, "Casual Dress", 2.0f, 3, 220, 204, 0, 235, 41, 0, 0, 40, 1, 0 },
    { 198, "Strapless Dress", 1.0f, 3, 220, 204, 0, 235, 42, 0, 0, 40, 1, 2 },
    { 199, "Loincloth", 0.25f, 3, 100, 204, 0, 235, 44, 0, 0, 10, 1, 3 },
    { 200, "Plain Robes", 1.0f, 4, 150, 204, 0, 235, 47, 0, 0, 80, 2, 2 },
    { 201, "Priestess Robes", 1.0f, 100, 180, 204, 0, 235, 49, 0, 0, 80, 6, 0 },
    { 202, "Short Shirt", 0.5f, 5, 100, 204, 0, 235, 50, 0, 0, 40, 1, 5 },
    { 203, "Short Shirt", 0.5f, 5, 100, 204, 0, 235, 55, 0, 0, 40, 1, 8 },
    { 204, "Long Shirt", 0.5f, 10, 70, 204, 0, 235, 63, 0, 0, 40, 3, 5 },
    { 205, "Long Shirt", 0.5f, 10, 70, 204, 0, 235, 68, 0, 0, 40, 3, 4 },
    { 206, "Short Shirt", 0.5f, 5, 100, 204, 0, 235, 76, 0, 0, 40, 1, 4 },
    { 207, "Short Shirt", 0.5f, 5, 100, 204, 0, 235, 80, 0, 0, 40, 1, 8 },
    { 208, "Long Shirt", 0.5f, 10, 70, 204, 0, 235, 88, 0, 0, 40, 3, 4 },
    { 209, "Long Shirt", 0.5f, 10, 70, 204, 0, 235, 92, 0, 0, 40, 3, 4 },
    { 210, "Open Tunic", 0.5f, 5, 150, 204, 0, 235, 100, 0, 0, 40, 3, 0 },
    { 211, "Wrap", 0.25f, 4, 120, 204, 0, 235, 101, 0, 0, 35, 4, 0 },
    { 212, "Long Skirt", 0.5f, 10, 130, 204, 0, 235, 102, 0, 0, 35, 3, 2 },
    { 213, "Tights", 0.25f, 2, 140, 204, 0, 235, 104, 0, 0, 10, 3, 2 },
    { 214, "Short Shirt", 0.5f, 5, 100, 204, 0, 235, 106, 0, 0, 40, 1, 2 },
    { 215, "Long Shirt", 0.5f, 10, 70, 204, 0, 235, 108, 0, 0, 40, 3, 0 },
    { 216, "Vest", 0.25f, 3, 130, 204, 0, 235, 109, 0, 0, 40, 3, 2 },
    { 275, "Letter of Credit", 0.25f, 0, 0, 209, 7, 0, 0, 0, 0, 0, 0, 0 },
    { 276, "Gold Pieces", 0.0025f, 1, 0, 216, 1, 0, 0, 0, 0, 0, 0, 0 },
    /* Ours: a quest's thing to carry, worth nothing to a shop (items.h, ITEM_QUEST). */
    { 999, "Parcel", 0.25f, 0, 0, 209, 7, 0, 0, 0, 0, 0, 0, 0 }
};

/*
 * FormulaHelper.CalculateWeaponMin/MaxDamage, DaggerfallUnityItem's
 * weapon skills (short blade 28, long blade 29, axe 31, blunt 32,
 * archery 33), and WeaponBasics' swing files (WEAPON##.CIF: a dagger 02,
 * a long blade 04, a staff 01, a mace 05, a flail 06, a warhammer 07, an
 * axe 08, a bow 09). The arrow is no weapon of its own.
 */
static const WeaponTemplate g_weapons[] = {
    { 113, 1, 6, 28, 2 },
    { 114, 1, 8, 28, 2 },
    { 115, 1, 8, 32, 1 },
    { 116, 1, 8, 28, 2 },
    { 117, 1, 10, 28, 2 },
    { 118, 1, 12, 29, 4 },
    { 119, 3, 12, 29, 4 },
    { 120, 2, 16, 29, 4 },
    { 121, 3, 16, 29, 4 },
    { 122, 2, 18, 29, 4 },
    { 123, 3, 21, 29, 4 },
    { 124, 1, 12, 32, 5 },
    { 125, 2, 14, 32, 6 },
    { 126, 3, 18, 32, 7 },
    { 127, 2, 12, 31, 8 },
    { 128, 2, 16, 31, 8 },
    { 129, 4, 16, 33, 9 },
    { 130, 4, 18, 33, 9 }
};

/*
 * ItemBuilder and GetWeaponMaterialModifier: iron to daedric, then the
 * two only armour comes in. The damage a material adds (ten times it to
 * hit), its weight, value and condition multipliers, the value's other
 * multiplier, and the armour it gives (GetMaterialArmorValue).
 *
 * Leather's weight_q of 2 is ItemBuilder's halved weight: the same
 * rounding in quarter kilograms. Leather and chain keep the template's
 * condition, and leather its price; chain's price is doubled.
 */
static const Material g_materials[] = {
    { 0, "Iron", -1, 4, 1, 4, 3, 7 },
    { 1, "Steel", 0, 5, 2, 6, 3, 9 },
    { 2, "Silver", 0, 4, 4, 6, 3, 9 },
    { 3, "Elven", 1, 4, 8, 8, 3, 11 },
    { 4, "Dwarven", 2, 3, 16, 12, 3, 13 },
    { 5, "Mithril", 3, 4, 32, 16, 3, 15 },
    { 6, "Adamantium", 3, 4, 64, 20, 3, 15 },
    { 7, "Ebony", 4, 2, 128, 24, 3, 17 },
    { 8, "Orcish", 5, 4, 256, 28, 3, 19 },
    { 9, "Daedric", 6, 5, 512, 32, 3, 21 },
    { 10, "Leather", 0, 2, 1, 4, 1, 3 },
    { 11, "Chain", 0, 4, 1, 4, 2, 6 }
};

/*
 * What armour adds (ItemEquipTable, ItemBuilder.SetVariant,
 * DaggerfallUnityItem's shield rules). The columns: part, shield, shield
 * parts, then the variants in plate, leather and chain.
 */
#define SHIELD_SMALL ((1 << BODY_LEFT_ARM) | (1 << BODY_HANDS))
#define SHIELD_MIDDLE (SHIELD_SMALL | (1 << BODY_LEGS))
#define SHIELD_TOWER (SHIELD_MIDDLE | (1 << BODY_HEAD))
static const ArmorTemplate g_armors[] = {
    { ITEM_CUIRASS, BODY_CHEST, 0, 0, 1, 3, 0, 0, 4, 4 },
    { ITEM_GAUNTLETS, BODY_HANDS, 0, 0, 1, 1, 0, 0, 1, 1 },
    { ITEM_GREAVES, BODY_LEGS, 0, 0, 2, 5, 0, 1, 6, 6 },
    { ITEM_LEFT_PAULDRON, BODY_LEFT_ARM, 0, 0, 1, 3, 0, 0, 4, 4 },
    { ITEM_RIGHT_PAULDRON, BODY_RIGHT_ARM, 0, 0, 1, 3, 0, 0, 4, 4 },
    { ITEM_HELM, BODY_HEAD, 0, 0, 0, 5, 0, 5, 0, 5 },
    { ITEM_BOOTS, BODY_FEET, 0, 0, 1, 2, 0, 0, 1, 2 },
    { ITEM_BUCKLER, BODY_LEFT_ARM, 1, SHIELD_SMALL, 0, 0, 0, 0, 0, 0 },
    { ITEM_ROUND_SHIELD, BODY_LEFT_ARM, 2, SHIELD_MIDDLE, 0, 0, 0, 0, 0, 0 },
    { ITEM_KITE_SHIELD, BODY_LEFT_ARM, 3, SHIELD_MIDDLE, 0, 0, 0, 0, 0, 0 },
    { ITEM_TOWER_SHIELD, BODY_LEFT_ARM, 4, SHIELD_TOWER, 0, 0, 0, 0, 0, 0 }
};

/*
 * LootTables.DefaultLootTables. The columns: letter, least and most gold,
 * armour, weapon, magic, clothing, book, plant 1 and 2, creature 1, 2 and
 * 3, misc 1 and 2, religious.
 */
static const LootChance g_loots[] = {
    { 'A', 1, 10, 5, 5, 2, 4, 0, 0, 0, 0, 0, 0, 0, 2, 0 },
    { 'B', 0, 0, 0, 0, 0, 0, 0, 10, 10, 0, 0, 0, 0, 0, 0 },
    { 'C', 2, 20, 5, 25, 3, 0, 2, 10, 10, 5, 5, 5, 5, 2, 2 },
    { 'D', 1, 4, 0, 0, 0, 0, 0, 6, 6, 6, 6, 6, 6, 0, 4 },
    { 'E', 20, 80, 10, 10, 3, 4, 2, 0, 0, 0, 0, 0, 0, 1, 15 },
    { 'F', 4, 30, 50, 50, 1, 0, 0, 2, 2, 5, 5, 5, 2, 3, 0 },
    { 'G', 3, 15, 50, 50, 1, 5, 0, 0, 0, 0, 0, 0, 0, 3, 0 },
    { 'H', 2, 10, 0, 100, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'I', 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5 },
    { 'J', 50, 150, 5, 5, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'K', 1, 10, 5, 5, 3, 0, 5, 3, 3, 3, 3, 3, 3, 2, 100 },
    { 'L', 1, 20, 50, 50, 1, 75, 0, 0, 0, 3, 3, 3, 3, 5, 3 },
    { 'M', 1, 15, 10, 10, 1, 15, 2, 1, 1, 1, 1, 1, 2, 3, 1 },
    { 'N', 1, 80, 5, 5, 1, 20, 5, 5, 5, 5, 5, 5, 5, 2, 5 },
    { 'O', 5, 20, 10, 15, 2, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0 },
    { 'P', 5, 20, 5, 10, 2, 0, 10, 5, 5, 5, 5, 5, 5, 5, 0 },
    { 'Q', 20, 80, 10, 25, 3, 35, 5, 2, 2, 8, 8, 8, 2, 3, 0 },
    { 'R', 5, 20, 5, 15, 2, 0, 0, 0, 0, 3, 3, 3, 5, 0, 0 },
    { 'S', 50, 125, 10, 10, 3, 0, 5, 5, 5, 5, 5, 5, 15, 5, 0 },
    { 'T', 20, 80, 100, 100, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'U', 7, 30, 10, 10, 2, 0, 2, 5, 5, 5, 5, 5, 10, 2, 10 }
};

/*
 * LootTables' key for each dungeon type, by DFU's DFRegion.DungeonTypes:
 * crypt, orc and human strongholds, prison, desecrated temple, mine,
 * natural cave, coven, vampire haunt, laboratory, harpy nest, ruined
 * castle, spider nest, giant stronghold, dragon's den, barbarian
 * stronghold, volcanic caves, scorpion nest, cemetery.
 */
static const DungeonLoot g_dungeon_loots[] = {
    { 0, 'K' }, { 1, 'N' }, { 2, 'N' }, { 3, 'N' }, { 4, 'K' }, { 5, 'M' }, { 6, 'M' }, { 7, 'Q' }, { 8, 'K' }, { 9, 'U' },
    { 10, 'D' }, { 11, 'N' }, { 12, 'L' }, { 13, 'F' }, { 14, 'S' }, { 15, 'N' }, { 16, 'M' }, { 17, 'L' }, { 18, 'N' }
};

const DungeonLoot *classic_dungeon_loots(int *n)
{
    *n = (int)(sizeof(g_dungeon_loots) / sizeof(g_dungeon_loots[0]));
    return g_dungeon_loots;
}

const ItemTemplate *classic_items(int *n)
{
    *n = (int)(sizeof(g_items) / sizeof(g_items[0]));
    return g_items;
}

const WeaponTemplate *classic_weapons(int *n)
{
    *n = (int)(sizeof(g_weapons) / sizeof(g_weapons[0]));
    return g_weapons;
}

const ArmorTemplate *classic_armors(int *n)
{
    *n = (int)(sizeof(g_armors) / sizeof(g_armors[0]));
    return g_armors;
}

const LootChance *classic_loots(int *n)
{
    *n = (int)(sizeof(g_loots) / sizeof(g_loots[0]));
    return g_loots;
}

const Material *classic_materials(int *n)
{
    *n = (int)(sizeof(g_materials) / sizeof(g_materials[0]));
    return g_materials;
}
