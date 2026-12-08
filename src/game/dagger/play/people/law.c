#include "game/dagger/tables/lists.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/combat/dungeon.h"
#include "game/dagger/formats/factionfile.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/play/character/vitals.h"
#include "game/dagger/tables/itemdefs.h"
#include "game/dagger/play/state.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/tables/lawdata.h"
#include "game/dagger/tables/enemies.h"
#include "game/dagger/places/people.h"
#include "engine/core/mem.h"

/* See law.h. */
static int g_penalized;

int law_valid(const LawState *law)
{
    const StreetRoll *row;
    int i;

    for (i = 0; i < REGIONS; i++) {
        if (law->punishment[i] > PUNISH_MASK) {
            return 0;
        }
    }
    if (law->crime < 0 || law->crime > CRIMES) { return 0; }
    /* The street's fighters (law.h, StreetRoll): a row in use is the watch in its archive or a class in a class person's, stands somewhere, is alive and counts no longer than any creature is given. */
    for (i = 0; i < STREET_ROWS; i++) {
        row = &law->street[i];
        if (!(row->flags & STREET_BACK_USED)) { continue; }
        if ((row->flags & ~STREET_BACK_FLAGS) ||
            !(row->kind == ENEMY_CITY_WATCH ? row->archive == ENEMY_ARCHIVE_WATCH :
              row->kind >= ENEMY_FIRST_CLASS && row->kind < ENEMY_FIRST_CLASS + ENEMY_CLASS_COUNT && people_archive_folk(row->archive)) ||
            !(row->x > -STREET_BACK_FAR && row->x < STREET_BACK_FAR) || !(row->y > -STREET_BACK_FAR && row->y < STREET_BACK_FAR) ||
            !(row->z > -STREET_BACK_FAR && row->z < STREET_BACK_FAR) ||
            row->health <= 0 || row->maximum < row->health || row->maximum > STREET_BACK_HEALTH_MOST ||
            row->give_up < 0 || row->give_up > FOE_GIVE_UP_MOST) { return 0; }
    }
    return 1;
}

static int g_serving;

void law_serving(int on)
{
    g_serving = on != 0;
}

int law_is_serving(void)
{
    return g_serving;
}

int crime_loss(int crime)
{
    return crime >= 1 && crime <= CRIMES ? g_crime_loss[crime - 1] : 0;
}

const char *crime_name(int crime)
{
    return crime >= 1 && crime <= CRIME_NAMES ? g_crime_name[crime - 1] : "";
}

void law_note(int crime)
{
    law_state()->crime = crime;
    /* A new crime is a new penalty. */
    g_penalized = 0;
}

int gold_can_afford(int amount)
{
    return gold_total() >= amount;
}

void gold_spend(int amount)
{
    CharacterState *c;
    int i, left;
    df_u32 pack = game_state()->inventory_id;

    c = character_state();
    if (c->gold >= amount) {
        c->gold -= amount;
        return;
    }
    /* A letter that covers it all is made less by it. */
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *it = object_row(i);

        if (it->id && it->parent == pack && it->type == RECORD_ITEM && it->group == ITEM_GROUP_MISC && it->index == MISC_LETTER_OF_CREDIT && it->value >= amount) {
            object_edit(it->id)->value -= amount;
            return;
        }
    }
    /* Else the letters in order: one worth no more than what is left is used up, a bigger one is lessened and ends it. */
    left = amount;
    for (i = 0; i < object_span() && left; i++) {
        const ObjectInfo *it = object_row(i);

        if (!it->id || it->parent != pack || it->type != RECORD_ITEM || it->group != ITEM_GROUP_MISC || it->index != MISC_LETTER_OF_CREDIT) {
            continue;
        }
        if (it->value <= left) {
            left -= it->value;
            object_delete(it->id);
        } else {
            object_edit(it->id)->value -= left;
            left = 0;
        }
    }
    c->gold -= left;
    if (c->gold < 0) {
        c->gold = 0;
    }
}

static void gold_remove_all(void)
{
    int i;
    df_u32 pack = game_state()->inventory_id;

    character_state()->gold = 0;
    for (i = 0; i < object_span(); i++) {
        const ObjectInfo *it = object_row(i);

        if (it->id && it->parent == pack && it->type == RECORD_ITEM && it->group == ITEM_GROUP_MISC && it->index == MISC_LETTER_OF_CREDIT) {
            object_delete(it->id);
        }
    }
}

void crime_penalty(int region, int crime)
{
    int loss, f;

    loss = crime_loss(crime);
    region_add_legal(region, -(int)(short)loss);
    f = faction_of_type(region, FACTION_PEOPLE);
    if (f >= 0) {
        faction_change_reputation(faction_def(f)->id, -(loss >> 1));
    }
}

void court_restore_reputation(int region, int change)
{
    int f;

    region_add_legal(region, change - 1);
    f = faction_of_type(region, FACTION_PEOPLE);
    if (f >= 0) {
        faction_change_reputation(faction_def(f)->id, (-(change - 1)) / 2);
    }
}

static int g_grace;
int law_grace(void) { return g_grace; }
void law_grace_end(void) { g_grace = 0; }

void court_restore_vitals(void)
{
    g_grace = 1;
    CharacterState *c;

    c = character_state();
    c->health = c->max_health;
    c->magicka = c->max_magicka;
    c->fatigue = fatigue_maximum(c->attribute[ATTR_STR], c->attribute[ATTR_END]);
}

static int rand_range(int low, int high)
{
    return random_range(low, high);
}

int court_open(Court *court, int crime, int region, const CourtGuilds *guilds, CourtStep *step)
{
    int legal, penalty, half, fine, steps, i, gold;

    mem_zero(step, sizeof(*step));
    if (crime < 1 || crime > CRIMES) {
        return 0;
    }
    crime--;
    legal = region_legal(region);
    court->open = 1;
    court->crime = crime;
    court->region = region;
    court->change = g_crime_loss[crime] >> 1;
    penalty = half = 0;
    if (legal < 0) {
        penalty = -legal > COURT_SEVERITY_MOST ? COURT_SEVERITY_MOST : -legal;
        half = (-legal) / 2 > COURT_SEVERITY_MOST ? COURT_SEVERITY_MOST : (-legal) / 2;
    }
    /* The harsher the standing, the likelier a banishment; else the usual fine and days. */
    if (rand_range(1, PERCENT) <= half) {
        court->severity = 0;
    } else if (rand_range(1, PERCENT) <= penalty) {
        court->severity = 0;
    } else {
        court->severity = 2;
    }
    fine = legal < 0 ? g_crime_fine[crime][CRIME_FINE_BASE] - legal * g_crime_fine[crime][CRIME_FINE_MUL] : g_crime_fine[crime][CRIME_FINE_BASE] + legal * g_crime_fine[crime][CRIME_FINE_MUL];
    if (g_crime_fine[crime][CRIME_FINE_MIN] > fine) {
        fine = g_crime_fine[crime][CRIME_FINE_MIN];
    } else if (g_crime_fine[crime][CRIME_FINE_MAX] < fine) {
        fine = g_crime_fine[crime][CRIME_FINE_MAX];
    }
    /* Forty gold or three days for each forty of the fine, by a coin. */
    steps = fine / COURT_FINE_STEP;
    court->days = 0;
    for (fine = i = 0; i < steps; i++) {
        if (random_range(0, RAND_MAX_WATCOM) & 1) {
            fine += COURT_FINE_STEP;
        } else {
            court->days += COURT_STEP_DAYS;
        }
    }
    gold = gold_total();
    if (gold < fine) {
        court->days += (fine - gold) / COURT_FINE_STEP;
        fine -= fine - gold;
    }
    court->fine = fine;
    /* The Dark Brotherhood clears murder and assault, the Thieves Guild the crimes of the hand; rank against a roll of 0..19. */
    if ((crime == CRIME_MURDER - 1 || crime == CRIME_ASSAULT - 1) && guilds && guilds->brotherhood_rank >= 0 && guilds->brotherhood_rank >= rand_range(0, COURT_GUILD_ROLL)) {
        step->text[0] = TEXT_GUILD_BROTHERHOOD;
    } else if ((crime <= CRIME_BREAKING - 1 || crime == CRIME_PICKPOCKETING - 1) && guilds && guilds->thieves_rank >= 0 && guilds->thieves_rank >= rand_range(0, COURT_GUILD_ROLL)) {
        step->text[0] = TEXT_GUILD_THIEVES;
    }
    if (step->text[0]) {
        court_restore_vitals();
        court_restore_reputation(region, court->change);
        court->open = 0;
        step->done = 1;
        return 1;
    }
    step->text[0] = TEXT_COURT_ASK;
    return 1;
}

/* A banishment or the death sentence: the flag on the region and where the player is put. */
static void punish(Court *court, int severity, CourtStep *step)
{
    if (severity == 0) {
        step->text[0] = TEXT_COURT_BANISHED;
        law_state()->punishment[court->region] |= 1;
        step->flag = 1;
        step->release = RELEASE_STREET;
    } else {
        step->text[0] = TEXT_COURT_DEATH;
        law_state()->punishment[court->region] |= 2;
        step->flag = 2;
        step->release = RELEASE_BANISHED;
    }
    step->done = 1;
    court->open = 0;
}

/* State 3: set free in the street, the days served, health restored and the sentence's reputation given back. */
static void serve(Court *court, CourtStep *step)
{
    step->release = RELEASE_STREET;
    step->serve_days = court->days;
    court_restore_vitals();
    court_restore_reputation(court->region, court->change);
    step->done = 1;
    court->open = 0;
}

void court_accept(Court *court, CourtStep *step)
{
    int gold;

    mem_zero(step, sizeof(*step));
    if (!court->open) {
        return;
    }
    if (court->severity != 2) {
        punish(court, court->severity, step);
        return;
    }
    /* Guilty and accepting: half the fine and half the days. */
    court->fine >>= 1;
    court->days >>= 1;
    gold = gold_total();
    if (gold >= court->fine) {
        gold_spend(court->fine);
        step->gold_taken = court->fine;
        court_restore_reputation(court->region, court->change);
        if (court->days) {
            serve(court, step);
        } else {
            step->release = RELEASE_STREET;
            step->done = 1;
            court->open = 0;
        }
        return;
    }
    /* Not enough: every coin and letter, a day for each forty short (and one more), the sentence's reputation, then the days. */
    court->days += (court->fine - gold) / COURT_FINE_STEP + 1;
    step->gold_taken = gold;
    gold_remove_all();
    court_restore_reputation(court->region, court->change);
    step->text[0] = TEXT_COURT_SHORT;
    step->text[1] = TEXT_COURT_SENTENCE;
    serve(court, step);
}

void court_plead(Court *court, int streetwise, int skill, int personality, CourtStep *step)
{
    int chance, legal, roll;

    (void)streetwise;
    mem_zero(step, sizeof(*step));
    if (!court->open) {
        return;
    }
    legal = region_legal(court->region);
    chance = (personality + skill) / 2 + legal;
    if (chance < CHANCE_MIN) {
        chance = CHANCE_MIN;
    } else if (chance > CHANCE_MAX) {
        chance = CHANCE_MAX;
    }
    if (rand_range(1, PERCENT) <= chance) {
        /* Not guilty: the court says so and sets them free where it found them. */
        step->text[0] = TEXT_COURT_ACQUITTED;
        step->release = RELEASE_ACQUITTED;
        step->done = 1;
        court->open = 0;
        return;
    }
    if (court->severity != 2) {
        punish(court, court->severity, step);
        return;
    }
    roll = rand_range(1, PERCENT) + legal;
    if (roll > PLEA_HALVE_OVER) {
        court->fine >>= 1;
    } else if (roll < PLEA_DOUBLE_UNDER) {
        court->fine <<= 1;
    }
    /* The fine is changed and not charged: the days are what is served (as the original does). */
    step->text[0] = TEXT_COURT_SENTENCE;
    serve(court, step);
}

/* ---- Guards ---- */

static GuardWorld g_world;
static float g_guard_timer = -1.0f;
static int g_asked;
/* The minute the player stops being wanted, 0 for not wanted (transient: a save does not keep it); the time since the last look; the crime's penalty already taken. */
static float g_wanted_clock;
/* The fighters a loaded save owes the street (law_restored; law.h, StreetRoll), how long it has been owed them, and the time to the next try. */
static StreetRoll g_owed[STREET_ROWS];
static int g_owed_n;
static float g_owed_clock, g_owed_wait;

void law_fresh(void)
{
    g_guard_timer = -1.0f;
    g_asked = 0;
    g_penalized = 0;
    g_grace = 0;
    g_serving = 0;
    g_wanted_clock = 0.0f;
    g_owed_n = 0;
    g_owed_clock = g_owed_wait = 0.0f;
}

void law_restored(void)
{
    int i;

    g_owed_n = 0;
    for (i = 0; i < STREET_ROWS; i++) { if (law_state()->street[i].flags & STREET_BACK_USED) { g_owed[g_owed_n++] = law_state()->street[i]; } }
    g_owed_clock = g_owed_wait = 0.0f;
}

void law_capture(void)
{
    StreetRoll *rows = law_state()->street;
    int i, n;

    mem_zero(rows, sizeof(law_state()->street));
    n = g_world.capture ? g_world.capture(rows, STREET_ROWS) : 0;
    if (n < 0) { n = 0; }
    if (n > STREET_ROWS) { n = STREET_ROWS; }
    /* Saved again before the load's fighters are back: the rows still owed are the save's. */
    for (i = 0; i < g_owed_n && n < STREET_ROWS; i++) { rows[n++] = g_owed[i]; }
}

void law_shift(float dx, float dz)
{
    int i;

    for (i = 0; i < g_owed_n; i++) { g_owed[i].x -= dx; g_owed[i].z -= dz; }
}

int law_owed(void) { return g_owed_n; }

int law_wanted(void)
{
    return law_state()->wanted_until && game_state()->minutes < law_state()->wanted_until;
}

void guards_set_world(const GuardWorld *world)
{
    if (world) {
        g_world = *world;
    } else {
        mem_zero(&g_world, sizeof(g_world));
    }
}

int guards_witnesses(void)
{
    return g_world.witnesses ? g_world.witnesses() : 0;
}

int guards_present(void)
{
    return g_world.present && g_world.present();
}

float guards_timer(void)
{
    return g_guard_timer;
}

void guards_reset(void)
{
    g_guard_timer = -1.0f;
    g_asked = 0;
    law_state()->wanted_until = 0;
    g_penalized = 0;
}

void law_time_pass(int region)
{
    if (law_is_serving() || region < 0 || region >= REGIONS) { return; }
    if (region_legal(region) < LAW_BAD_STANDING && rand_range(1, PERCENT) < LAW_BAD_ROLL) {
        law_state()->crime = CRIME_CONSPIRACY;
        guards_summon(0);
    }
    if ((law_state()->punishment[region] & PUNISH_BANISHED) && rand_range(1, PERCENT) < LAW_BANISHED_ROLL) {
        law_state()->crime = CRIME_CONSPIRACY;
        guards_summon(0);
    }
}

int guards_summon(int now)
{
    int made, n, bits;

    if ((g_world.in_dungeon && g_world.in_dungeon()) || (g_world.count && g_world.count() > GUARDS_CREATURES_MOST)) {
        return 0;
    }
    made = 0;
    /* The watch is called for a crime: the player is wanted for a time, answered by an arrest. */
    if (law_state()->crime >= 1) { law_state()->wanted_until = game_state()->minutes+WANTED_MINUTES; }
    if (now) {
        /* The street's guards come, and some of the people behind the player turn out to be guards; if none did, two to five are made near. */
        made = g_world.convert ? g_world.convert(0) : 0;
        if (made) {
            return made;
        }
        n = rand_range(GUARDS_MADE_MIN, GUARDS_MADE_MAX);
        while (n-- > 0) {
            if (g_world.spawn && g_world.spawn()) {
                made++;
            }
        }
        return made;
    }
    bits = g_world.witnesses ? g_world.witnesses() : 0;
    if (bits & 2) {
        if (g_world.convert) {
            return g_world.convert(1);
        }
        return guards_summon(1);
    }
    if (bits & 1) {
        g_guard_timer = (float)rand_range(GUARDS_DELAY_MIN, GUARDS_DELAY_MAX);
    }
    return 0;
}

/* The fighters a save was made among, put back (law.h, StreetRoll): each where it stood once the street can take it, tried every STREET_RESUME_EVERY for STREET_RESUME_SECONDS. */
static void street_resume(float seconds)
{
    int i, n;

    /* Not in a dungeon or a cell: the street they stood in is not this place. */
    if (!g_world.restore || law_is_serving() || (g_world.in_dungeon && g_world.in_dungeon())) { g_owed_n = 0; return; }
    g_owed_clock += seconds; g_owed_wait -= seconds;
    if (g_owed_wait <= 0.0f) {
        g_owed_wait = STREET_RESUME_EVERY;
        for (i = 0, n = 0; i < g_owed_n; i++) { if (!g_world.restore(&g_owed[i])) { g_owed[n++] = g_owed[i]; } }
        g_owed_n = n;
    }
    if (g_owed_clock >= STREET_RESUME_SECONDS) { g_owed_n = 0; }
}

void guards_tick(float seconds)
{
    if (g_owed_n > 0) { street_resume(seconds); }
    if (law_wanted() && !guards_present() && !g_owed_n) {
        /* Wanted and not pursued: a guard that sees the player sets on them, as a guard that sees a crime does. Not while a load's own fighters are still owed: the chase
         * the save was made in comes back as it was, not with a guard more. */
        g_wanted_clock += seconds;
        if (g_wanted_clock >= WANTED_LOOK_SECONDS) {
            g_wanted_clock = 0.0f;
            if (!law_is_serving() && (guards_witnesses() & 2) && g_world.convert) { g_world.convert(1); }
        }
    } else {
        g_wanted_clock = 0.0f;
    }
    if (g_guard_timer < 0.0f) {
        return;
    }
    g_guard_timer -= seconds;
    if (g_guard_timer <= 0.0f) {
        g_guard_timer = -1.0f;
        guards_summon(1);
    }
}

int law_blow(int region)
{
    if (g_asked || !guards_present()) {
        return BLOW_FREE;
    }
    if (law_state()->crime >= 1 && !g_penalized) {
        crime_penalty(region, law_state()->crime);
        g_penalized = 1;
    }
    g_asked = 1;
    return BLOW_ASK;
}

/* The offer to surrender comes once per cycle: the question is asked again only after no creature at all is loaded (player_frame_update, func_00010585.c 147..148: creature_count == 0), not when the guards go. */
void law_calm(void)
{
    /* GFALL's: a watch lost and a new one after the player gets the offer again (the original asks once until nothing at all is loaded). */
    if (dungeon_alive() == 0 || !guards_present()) {
        g_asked = 0;
    }
}

int law_guards_or_court(int surrendered, int region, const CourtGuilds *guilds, Court *court, CourtStep *step)
{
    int standing;

    character_state()->health = 1;
    court->open = 0;
    standing = region_legal(region);
    mem_zero(step, sizeof(*step));
    law_state()->wanted_until = 0;
    if (standing < ARREST_DEATH_BELOW && !surrendered) {
        return ARREST_DEATH;
    }
    if (standing >= ARREST_DEATH_BELOW && standing <= 0 && (random_range(0, RAND_MAX_WATCOM) & 1) && !surrendered) {
        return ARREST_DEATH;
    }
    law_state()->wanted_until = 0;
    court_open(court, law_state()->crime, region, guilds, step);
    return ARREST_COURT;
}

void guards_dismiss(void)
{
    if (g_world.dismiss) {
        g_world.dismiss();
    }
    guards_reset();
}

/*
 * This file's tables of numbers as lists (tables/lists.h; docs/extending.md, 2): each array below is cooked into MAIN.DAT's LIST table under its name and written back from
 * the merged rows, so a mod can change its numbers. Registered by the game before MAIN.DAT is read (play/gamelists.c).
 */
static const ListDef g_lists_here[] = {
    { "law_crime_loss", g_crime_loss, 4, 1, (df_u32)sizeof(g_crime_loss) },
    { "law_crime_fine", g_crime_fine, 2, 1, (df_u32)sizeof(g_crime_fine) }
};
void lists_of_law(void) { lists_register(g_lists_here, (int)(sizeof(g_lists_here) / sizeof(g_lists_here[0]))); }

/* This file's tables of words as texts (tables/lists.h; docs/extending.md, 2): each array of strings below is cooked into MAIN.DAT's TXTS table and pointed at the merged rows. */
static const TextDef g_texts_here[] = {
    { "law_crime_name", (const char **)g_crime_name, (int)(sizeof(g_crime_name) / sizeof(const char *)) }
};
void texts_of_law(void) { texts_register(g_texts_here, (int)(sizeof(g_texts_here) / sizeof(g_texts_here[0]))); }
