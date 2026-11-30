#include "game/dagger/play/state.h"
#include "game/dagger/tables/buildingtypes.h"
#include "game/dagger/play/ui/msg.h"
#include "game/dagger/play/items/possessions.h"
#include "game/dagger/play/quests/quest.h"
#include "game/dagger/play/ui/hud.h"
#include "../seam.h"
#include "../screen/screen.h"
#include "../sound.h"

#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/ui/pic.h"

#include "game/dagger/places/town.h"
#include "game/dagger/places/doors.h"
#include "game/dagger/play/people/bank.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/people/guild.h"
#include "game/dagger/play/people/hours.h"
#include "game/dagger/play/people/entry.h"
#include "game/dagger/play/travel/doors.h"
#include "game/dagger/play/combat/combat.h"
#include "game/dagger/formats/sndfile.h"
#include "game/dagger/tables/careers.h"
#include "game/dagger/play/ui/hud.h"
#include "game/dagger/places/travel.h"

#include "game/dagger/play/play.h"

#include "buildings.h"

/* Only an ordinary building entrance carries a block and record in its tag. */
static const TownBuilding *street_building(const Usable *u, int *region, int *index)
{
    Usable local;

    if (u->kind != USE_PASSAGE || u->what != DOOR_ENTER ||
        !travel_door_in_town(u, &local, region, index)) { return 0; }
    return town_building(*region, *index, u->tag >> 8, u->tag & 0xff);
}

/* A building's street door struck: 9 % it gives (flag 16) and the player goes in if the building lets them; else, if a roll is over Stealth and no guard is about, crime 0 and the watch. */
int gfall_building_bash(const Usable *u)
{
    const TownBuilding *t;
    int region, index;
    const char *refusal;

    t = street_building(u, &region, &index);
    if (!t) { return 0; }
    play_sound(SND_BASH);
    if (random_range(1, PERCENT) < BASH_OPEN_UNDER) {
        entry_set_bashed(gfall_building_id(t));
        refusal = gfall_building_passage(u);
        if (refusal) { msg_set(refusal); }
        return 1;
    }
    if (random_range(1, PERCENT) > character_state()->skill[SKILL_STEALTH] && (!guards_present() || !(guards_witnesses() & 1))) {
        /* The original notes crime 0, which the court refuses; a forced door is the attempted breaking in (crime 1). */
        law_state()->crime = CRIME_ATTEMPTED_BREAKING;
        guards_summon(1);
    }
    return 1;
}

/* The door of a house whose people called the player in, until the parchment is taken away (gfall_building_passage). */
static Usable g_called_in;
static void called_in(void)
{
    const char *error = travel_use(&g_called_in);

    if (error) { msg_set(error); }
}

const char *gfall_building_passage(const Usable *u)
{
    const TownBuilding *t;
    EntryBuilding b;
    EntryPlayer p;
    Entry e;
    Membership *m;
    int region, index, minute;

    if (u->kind == USE_PASSAGE && (u->what == DOOR_ENTER || u->what == DOOR_DUNGEON) && move_mounted()) {
        return "Dismount before entering.";
    }
    /* click_world_face sends dungeon entrances straight to dungeon_load. */
    t = street_building(u, &region, &index);
    if (t) {
        mem_zero(&b, sizeof(b));
        b.id = gfall_building_id(t);
        b.type = t->type; b.faction = t->faction; b.name_seed = t->name_seed;
        b.flags = entry_bashed(b.id) ? BUILDING_FLAG_OPEN : 0;
        b.quest_open = quest_building_open(region, index, t->block, t->record);
        b.quest_expected = quest_building_expected(region, index, t->block, t->record);
        b.access = quest_building_access(region, index, t->block, t->record, game_state()->minutes);
        mem_zero(&p, sizeof(p));
        p.house = (df_u32)bank_state()->house;
        m = guild_find_kind(0); p.brotherhood = m ? m->rank : -1;
        m = guild_find_kind(3); p.thieves = m ? m->rank : -1;
        m = guild_find_kind(2); p.fighters = m ? m->rank : -1;
        m = guild_find_kind(1); p.mages = m ? m->rank : -1;
        minute = (int)(game_state()->minutes % 1440u);
        p.daytime = IS_DAYTIME(minute);
        p.steal = hud_mode() == MODE_STEAL;
        p.lock_spell = (character_state()->conditions & 0x40) != 0;
        if (!building_try_enter(&b, &p, game_state()->minutes, (guards_witnesses() & 3) != 0, &e)) {
            /* click_show_building_info: a shop shut for the hour says when it opens (FALL.EXE's "Store is closed. Open from %d:00 to %d:00."). In Steal mode the lock's own line is what matters. */
            if (b.type < BUILDING_TEMPLE && b.type != BUILDING_HOUSE_FOR_SALE && p.steal == 0) {
                static char hours[64];
                int from, to;

                if (building_hours(b.type, &from, &to)) {
                    log_format(hours, sizeof(hours), "Store is closed. Open from %d:00 to %d:00.", from, to);
                    return hours;
                }
            }
            return e.line ? e.line : "The door is locked.";
        }
        if (e.spent_spell) { character_state()->conditions &= ~0x40; }
        if (e.crime) { law_note(CRIME_ATTEMPTED_BREAKING); guards_summon(1); }
        /*
         * TEXT.RSC 256, someone calling the player in: a parchment in the middle, one of its six lines at random, and the player goes in once it is taken away, as FALL.EXE's
         * building_try_enter shows its box (msgbox_show_rsc(256, 1)) before the house loads. The door is kept until then.
         */
        if (e.text) {
            g_called_in = *u;
            if (possessions_message_then(words_any(e.text), called_in)) { return 0; }
            msg_set(words_any(e.text));
        }
        else if (e.picked && e.line) { msg_set(e.line); }
    }
    return travel_use(u);
}
