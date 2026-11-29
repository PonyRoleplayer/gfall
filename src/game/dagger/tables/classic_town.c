#include "game/dagger/tables/classic.h"

/*
 * Classic's tables of a town's life: buildings, crimes, holidays, diseases and guilds (split from classic.c on 2026-11-29). See classic.h and docs/data.md; the sources are named at the head of classic.c.
 */

/*
 * A block's building types (DFU's DFLocation.BuildingTypes), with PlayerActivate's
 * opening hours and DaggerfallLootDataTables' stock chances for weapons and armour,
 * all the game has items for yet. That table goes by item group: 2 is armour and 3
 * weapons (ItemGroups, as BIOG's IT lines number them), so an armorer's 80 is armour.
 */
static const BuildingKind g_buildings[] = {
    { 0, "Alchemist", 7, 22, 0, 0, 0 },
    { 1, "House for sale", 8, 16, 0, 0, 0 },
    { 2, "Armorer", 9, 19, 20, 80, 0 },
    { 3, "Bank", 8, 15, 0, 0, 0 },
    { 4, "Town", 0, 25, 0, 0, 0 },
    { 5, "Bookseller", 9, 21, 0, 0, 0 },
    { 6, "Clothing store", 10, 19, 0, 0, 50 },
    { 7, "Furniture store", 10, 20, 0, 0, 0 },
    { 8, "Gem store", 9, 18, 0, 0, 0 },
    { 9, "General store", 6, 23, 20, 0, 10 },
    { 10, "Library", 9, 23, 0, 0, 0 },
    { 11, "Guild hall", 11, 23, 0, 0, 0 },
    { 12, "Pawn shop", 9, 20, 10, 10, 0 },
    { 13, "Weapon smith", 9, 20, 70, 30, 0 },
    { 14, "Temple", 0, 25, 0, 0, 0 },
    { 15, "Tavern", 0, 25, 0, 0, 0 },
    { 16, "Palace", 10, 16, 0, 0, 0 },
    { 17, "House", 0, 0, 0, 0, 0 },
    { 18, "House", 6, 18, 0, 0, 0 },
    { 19, "House", 6, 18, 0, 0, 0 },
    { 20, "House", 6, 18, 0, 0, 0 },
    { 21, "House", 6, 18, 0, 0, 0 },
    { 22, "House", 6, 18, 0, 0, 0 },
    { 23, "Town", 6, 18, 0, 0, 0 },
    { 24, "Ship", 0, 25, 0, 0, 0 }
};

const BuildingKind *classic_buildings(int *n)
{
    *n = (int)(sizeof(g_buildings) / sizeof(g_buildings[0]));
    return g_buildings;
}

/* PlayerEntity's reputationLossPerCrime, and DaggerfallCourtWindow's sentence: per point, base, low, high. */
static const CrimeKind g_crimes[] = {
    { 0, "", 0, 0, 0, 0, 0 },
    { 1, "attempted breaking and entering", 10, 5, 300, 50, 1000 },
    { 2, "trespassing", 5, 5, 200, 10, 800 },
    { 3, "breaking and entering", 10, 6, 600, 80, 1200 },
    { 4, "assault", 8, 6, 1000, 10, 1500 },
    { 5, "murder", 20, 10, 10000, 9000, 12000 },
    { 6, "tax evasion", 10, 5, 200, 10, 12000 },
    { 7, "criminal conspiracy", 2, 5, 500, 10, 1500 },
    { 8, "vagrancy", 1, 3, 100, 2, 700 },
    { 9, "smuggling", 2, 8, 500, 10, 1500 },
    { 10, "piracy", 2, 8, 500, 10, 1500 },
    { 11, "high treason", 75, 9, 1200, 160, 2000 },
    { 12, "pickpocketing", 2, 6, 200, 5, 1000 },
    { 13, "theft", 8, 0, 200, 5, 1000 },
    { 14, "treason", 36, 8, 1000, 10, 1500 },
    { 15, "loan default", 10, 0, 100, 4, 700 }
};

const CrimeKind *classic_crimes(int *n)
{
    *n = (int)(sizeof(g_crimes) / sizeof(g_crimes[0]));
    return g_crimes;
}

/*
 * The holidays every city keeps (UESP's Holidays), by day of the year, month x 30
 * + day: Morning Star is month 0. What each does is what the game has the means
 * for: shops shut or at half, weapons at half, a temple's free cure or half its
 * donation, an inn's free room, free drinks.
 */
#define HDAY(month, day) ((month) * 30 + (day))
static const Holiday g_holidays[] = {
    { HDAY(0, 1), "New Life Festival", HOLIDAY_FREE_DRINK },
    { HDAY(0, 15), "South Wind's Prayer", HOLIDAY_TEMPLE_CURE },
    { HDAY(1, 16), "Heart's Day", HOLIDAY_FREE_ROOM },
    { HDAY(2, 7), "First Planting", HOLIDAY_TEMPLE_CURE },
    { HDAY(3, 28), "Jester's Day", 0 },
    { HDAY(4, 7), "Second Planting", HOLIDAY_TEMPLE_CURE },
    { HDAY(5, 16), "Mid Year Celebration", HOLIDAY_TEMPLE_HALF },
    { HDAY(6, 10), "Merchants' Festival", HOLIDAY_SHOPS_HALF },
    { HDAY(6, 20), "Sun's Rest", HOLIDAY_SHOPS_SHUT },
    { HDAY(7, 27), "Harvest's End", HOLIDAY_FOOD_HALF },
    { HDAY(8, 3), "Tales and Tallows", 0 },
    { HDAY(9, 13), "Witches Festival", 0 },
    { HDAY(9, 30), "Emperor's Day", 0 },
    { HDAY(10, 20), "Warriors Festival", HOLIDAY_WEAPONS_HALF },
    { HDAY(11, 15), "North Wind's Prayer", HOLIDAY_TEMPLE_HALF },
    { HDAY(11, 30), "Old Life Festival", 0 }
};
#undef HDAY

const Holiday *classic_holidays(int *n)
{
    *n = (int)(sizeof(g_holidays) / sizeof(g_holidays[0]));
    return g_holidays;
}

/*
 * The diseases (DFU's DiseaseEffect.diseaseDataSources, classic's numbers):
 * each attribute's weight STR INT WIL AGI END PER SPD LUC, then health,
 * fatigue and spell points, the day's damage range, and the days the
 * symptoms last (DISEASE_FOREVER: until cured).
 */
#define F DISEASE_FOREVER
static const Disease g_diseases[] = {
    { DISEASE_WITCHES_POX, "Witches' Pox", { 1, 0, 0, 0, 1, 0, 0, 0 }, 1, 0, 0, 2, 10, F, F },
    { DISEASE_PLAGUE, "Plague", { 1, 0, 1, 1, 1, 1, 1, 1 }, 1, 1, 1, 3, 30, F, F },
    { DISEASE_YELLOW_FEVER, "Yellow Fever", { 0, 0, 1, 0, 1, 0, 0, 0 }, 1, 0, 0, 5, 10, F, F },
    { DISEASE_STOMACH_ROT, "Stomach Rot", { 0, 0, 0, 0, 0, 0, 0, 0 }, 1, 0, 0, 1, 5, F, F },
    { DISEASE_CONSUMPTION, "Consumption", { 1, 0, 1, 1, 0, 0, 0, 0 }, 0, 0, 0, 2, 10, F, F },
    { DISEASE_BRAIN_FEVER, "Brain Fever", { 0, 0, 1, 0, 0, 1, 0, 0 }, 1, 0, 0, 1, 5, F, F },
    { DISEASE_SWAMP_ROT, "Swamp Rot", { 1, 0, 1, 1, 0, 0, 0, 0 }, 0, 0, 0, 2, 10, F, F },
    { DISEASE_CALIRONS_CURSE, "Caliron's Curse", { 1, 0, 0, 1, 0, 0, 1, 0 }, 0, 0, 0, 5, 10, 3, 18 },
    { DISEASE_CHOLERA, "Cholera", { 1, 1, 1, 1, 1, 1, 1, 1 }, 1, 1, 1, 5, 30, F, F },
    { DISEASE_LEPROSY, "Leprosy", { 1, 1, 1, 1, 1, 1, 1, 1 }, 1, 1, 0, 5, 30, F, F },
    { DISEASE_WOUND_ROT, "Wound Rot", { 1, 0, 0, 0, 1, 0, 0, 0 }, 1, 0, 0, 2, 4, F, F },
    { DISEASE_RED_DEATH, "Red Death", { 0, 0, 0, 0, 1, 1, 0, 0 }, 0, 1, 0, 2, 10, F, F },
    { DISEASE_BLOOD_ROT, "Blood Rot", { 0, 0, 1, 0, 0, 1, 0, 0 }, 1, 0, 0, 5, 10, 3, 18 },
    { DISEASE_TYPHOID_FEVER, "Typhoid Fever", { 0, 1, 0, 0, 1, 0, 0, 0 }, 1, 0, 0, 2, 10, F, F },
    { DISEASE_DEMENTIA, "Dementia", { 0, 1, 1, 0, 0, 1, 0, 0 }, 0, 0, 0, 2, 10, F, F },
    { DISEASE_CHRONDIASIS, "Chrondiasis", { 0, 1, 0, 0, 0, 0, 0, 0 }, 0, 0, 1, 5, 10, F, F },
    { DISEASE_WIZARD_FEVER, "Wizard Fever", { 0, 1, 0, 0, 0, 0, 0, 0 }, 0, 0, 1, 2, 4, 3, 18 }
};
#undef F

const Disease *classic_diseases(int *n)
{
    *n = (int)(sizeof(g_diseases) / sizeof(g_diseases[0]));
    return g_diseases;
}

/*
 * The guilds one can join (DFU's FightersGuild, MagesGuild, Temple and
 * KnightlyOrder): their ranks' titles (DFU's Internal_Strings), the skills
 * their ranks ask for and those they train, what they give, the rank a temple
 * heals from (its RankData's healing), and TEXT.RSC's words. A knightly
 * order trains nothing; its free rooms come at rank 4, or in its own region.
 */
/* DFU's DFCareer.Skills, as the lists name them; E ends a list. */
enum {
    K_MEDICAL,
    K_ETIQUETTE,
    K_STREETWISE,
    K_JUMPING,
    K_ORCISH,
    K_HARPY,
    K_GIANTISH,
    K_DRAGONISH,
    K_NYMPH,
    K_DAEDRIC,
    K_SPRIGGAN,
    K_CENTAURIAN,
    K_IMPISH,
    K_LOCKPICKING,
    K_MERCANTILE,
    K_PICKPOCKET,
    K_STEALTH,
    K_SWIMMING,
    K_CLIMBING,
    K_BACKSTABBING,
    K_DODGING,
    K_RUNNING,
    K_DESTRUCTION,
    K_RESTORATION,
    K_ILLUSION,
    K_ALTERATION,
    K_THAUMATURGY,
    K_MYSTICISM,
    K_SHORT_BLADE,
    K_LONG_BLADE,
    K_HAND_TO_HAND,
    K_AXE,
    K_BLUNT,
    K_ARCHERY,
    K_CRITICAL
};
#define E GUILD_NO_SKILL
static const GuildKind g_guilds[] = {
    /* The Fighters Guild */
    { 41, GUILD_GROUP_FIGHTERS, GUILD_GIVES_REST | GUILD_GIVES_CHEAP_REPAIR, E,
      { "Apprentice", "Journeyman", "Swordsman", "Protector", "Defender", "Warder", "Guardian", "Champion", "Warrior", "Master" },
      { K_ARCHERY, K_AXE, K_BLUNT, K_GIANTISH, K_LONG_BLADE, K_ORCISH, K_SHORT_BLADE, E, E, E, E, E },
      { K_ARCHERY, K_AXE, K_BLUNT, K_CRITICAL, K_GIANTISH, K_JUMPING, K_LONG_BLADE, K_ORCISH, K_RUNNING, K_SHORT_BLADE, K_SWIMMING, E },
      681, 679, 680, 684, 686 },
    /* The Mages Guild */
    { 40, GUILD_GROUP_MAGES, 0, E,
      { "Apprentice", "Journeyman", "Evoker", "Conjurer", "Magician", "Enchanter", "Warlock", "Wizard", "Master Wizard", "Archmage" },
      { K_ALTERATION, K_DESTRUCTION, K_ILLUSION, K_MYSTICISM, K_RESTORATION, K_THAUMATURGY, E, E, E, E, E, E },
      { K_ALTERATION, K_DAEDRIC, K_DESTRUCTION, K_DRAGONISH, K_HARPY, K_ILLUSION, K_IMPISH, K_MYSTICISM, K_ORCISH, K_RESTORATION, K_SPRIGGAN, K_THAUMATURGY },
      606, 612, 611, 5293, 5236 },
    /* the temple of Akatosh */
    { 26, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 1,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_ALTERATION, K_DAEDRIC, K_DESTRUCTION, K_DRAGONISH, K_LONG_BLADE, K_RUNNING, K_STEALTH, E, E, E, E, E },
      { K_ALTERATION, K_ARCHERY, K_DAEDRIC, K_DESTRUCTION, K_DRAGONISH, K_LONG_BLADE, K_RUNNING, K_STEALTH, K_SWIMMING, E, E, E },
      740, 745, 744, 5290, 5245 },
    /* the temple of Arkay */
    { 21, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL | GUILD_GIVES_CHEAP_CURE, 0,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_AXE, K_BACKSTABBING, K_DAEDRIC, K_DESTRUCTION, K_MEDICAL, K_RESTORATION, K_SHORT_BLADE, E, E, E, E, E },
      { K_AXE, K_BACKSTABBING, K_CLIMBING, K_CRITICAL, K_DAEDRIC, K_DESTRUCTION, K_MEDICAL, K_RESTORATION, K_SHORT_BLADE, E, E, E },
      740, 745, 744, 5287, 5242 },
    /* the temple of Dibella */
    { 29, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 2,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_DAEDRIC, K_ETIQUETTE, K_ILLUSION, K_LOCKPICKING, K_LONG_BLADE, K_NYMPH, K_ORCISH, K_RESTORATION, E, E, E, E },
      { K_DAEDRIC, K_ETIQUETTE, K_HARPY, K_ILLUSION, K_LOCKPICKING, K_LONG_BLADE, K_NYMPH, K_ORCISH, K_RESTORATION, K_STREETWISE, E, E },
      740, 745, 744, 5290, 5247 },
    /* the temple of Julianos */
    { 27, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 2,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_ALTERATION, K_DAEDRIC, K_IMPISH, K_LOCKPICKING, K_MYSTICISM, K_SHORT_BLADE, K_THAUMATURGY, E, E, E, E, E },
      { K_ALTERATION, K_CRITICAL, K_DAEDRIC, K_IMPISH, K_LOCKPICKING, K_MERCANTILE, K_MYSTICISM, K_SHORT_BLADE, K_THAUMATURGY, E, E, E },
      740, 745, 744, 6610, 5246 },
    /* the temple of Kynareth */
    { 35, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 1,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_ARCHERY, K_CLIMBING, K_DAEDRIC, K_DESTRUCTION, K_DODGING, K_DRAGONISH, K_HARPY, K_ILLUSION, K_JUMPING, K_RUNNING, K_STEALTH, E },
      { K_ARCHERY, K_CLIMBING, K_DAEDRIC, K_DESTRUCTION, K_DODGING, K_DRAGONISH, K_HARPY, K_ILLUSION, K_JUMPING, K_RUNNING, K_STEALTH, E },
      740, 745, 744, 5290, 5249 },
    /* the temple of Mara */
    { 24, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 1,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_ARCHERY, K_CRITICAL, K_DAEDRIC, K_ETIQUETTE, K_HARPY, K_ILLUSION, K_MEDICAL, K_NYMPH, K_RESTORATION, K_STREETWISE, E, E },
      { K_ARCHERY, K_CRITICAL, K_DAEDRIC, K_ETIQUETTE, K_HARPY, K_ILLUSION, K_MEDICAL, K_NYMPH, K_RESTORATION, K_STREETWISE, E, E },
      740, 745, 744, 5289, 5244 },
    /* the temple of Stendarr */
    { 33, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 0,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_AXE, K_BLUNT, K_CRITICAL, K_DAEDRIC, K_DODGING, K_MEDICAL, K_RESTORATION, E, E, E, E, E },
      { K_AXE, K_BLUNT, K_CRITICAL, K_DAEDRIC, K_DODGING, K_MEDICAL, K_ORCISH, K_RESTORATION, K_SPRIGGAN, E, E, E },
      740, 745, 744, 5289, 5248 },
    /* the temple of Zenithar */
    { 22, GUILD_GROUP_TEMPLE, GUILD_TRAINS_ALL, 1,
      { "Novice", "Initiate", "Acolyte", "Adept", "Curate", "Disciple", "Brother", "Diviner", "Master", "Patriarch" },
      { K_BLUNT, K_CENTAURIAN, K_DAEDRIC, K_ETIQUETTE, K_GIANTISH, K_HARPY, K_MERCANTILE, K_ORCISH, K_PICKPOCKET, K_SPRIGGAN, K_STREETWISE, K_THAUMATURGY },
      { K_BLUNT, K_CENTAURIAN, K_DAEDRIC, K_ETIQUETTE, K_GIANTISH, K_HARPY, K_MERCANTILE, K_ORCISH, K_PICKPOCKET, K_SPRIGGAN, K_STREETWISE, K_THAUMATURGY },
      740, 745, 744, 5288, 5243 },
    /* the order of the Horn */
    { 411, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Dragon */
    { 368, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Flame */
    { 410, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Hawk */
    { 417, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Owl */
    { 413, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Rose */
    { 409, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Wheel */
    { 415, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Candle */
    { 408, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Raven */
    { 414, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 },
    /* the order of the Scarab */
    { 416, GUILD_GROUP_KNIGHTLY, GUILD_GIVES_FREE_ROOMS, E,
      { "Aspirant", "Squire", "Gallant", "Chevalier", "Keeper", "Knight Brother", "Commander", "Marshall", "Seneschal", "Paladin" },
      { K_ARCHERY, K_CRITICAL, K_DRAGONISH, K_ETIQUETTE, K_GIANTISH, K_LONG_BLADE, K_MEDICAL, E, E, E, E, E },
      { E, E, E, E, E, E, E, E, E, E, E, E },
      752, 751, 750, 5291, 5237 }
};
#undef E

const GuildKind *classic_guilds(int *n)
{
    *n = (int)(sizeof(g_guilds) / sizeof(g_guilds[0]));
    return g_guilds;
}
