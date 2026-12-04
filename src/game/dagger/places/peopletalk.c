#include "game/dagger/places/people_internal.h"
#include "engine/scene/entity.h"

/*
 * Talk in the street, the street's side (docs/game-street-talk.md 4; the talk itself is play/people/chatter.c): two walkers who may talk found and stood turned to each other, their walk
 * pose held; a person's number for their name. people.c ends a slot's talk when its person is scared, held for a fight, laid, felled, made hostile or recycled (pp_talk_end).
 */

/* A person's number, what their name is made from (people_in_view_at, people_who): their slot mixed (DF_HASH_MIX) with their clothes. */
unsigned pp_who(int i) { return (unsigned)i * DF_HASH_MIX + (unsigned)pp_per[i].set; }

int people_who(int i, unsigned *who, int *female)
{
    /* A person struck down keeps their number until the slot is used again: the town names its victim (docs/game-street-talk-events.md 6.2). */
    if (i < 0 || i >= PEOPLE_MAX || pp_per[i].effect || pp_per[i].set < 0 || pp_per[i].set >= pp_nset) { return 0; }
    *who = pp_who(i);
    *female = pp_woman(pp_set[pp_per[i].set].archive);
    return 1;
}

void people_talk_end_who(unsigned who)
{
    int i;

    for (i = 0; i < PEOPLE_MAX; i++) { if (pp_living(i) && pp_per[i].talk && pp_who(i) == who) { pp_talk_end(i); return; } }
}

/* A walker that may talk: a living person of the street on foot, not held, hostile, running, a corpse, a splash or a rider (a held gallop would hang mid-stride: it has no standing picture). */
static int may_talk(int i)
{
    const Person *p = &pp_per[i];

    return pp_living(i) && !p->held && !p->hostile && !p->corpse && !p->effect && p->flee <= 0.0f && !p->talk && p->state != WATCH && !pp_rider(pp_set[p->set].archive);
}

/* Back to walking, as leaving IDLE does: to the cell it was making for, or a new one. */
static void talk_release(int i)
{
    Person *p = &pp_per[i];

    p->talk = 0;
    pp_ent[i].hold = 0;
    if (!pp_living(i) || p->held || p->state != TALK) { return; }
    p->state = p->tx != p->cx || p->tz != p->cz ? MOVE : SEEK;
    pp_ent[i].moving = 1;
    pp_ent[i].yaw = pp_dir_yaw[p->dir];
}

/* Ends i's talk, and the other's. */
void pp_talk_end(int i)
{
    int other;

    pp_watch_end(i);
    if (i < 0 || i >= PEOPLE_MAX || !pp_per[i].talk) { return; }
    other = pp_per[i].talk - 1;
    talk_release(i);
    if (other >= 0 && other < PEOPLE_MAX && pp_per[other].talk == i + 1) { talk_release(other); }
}

int people_talk_start(int a, int b)
{
    float dx, dz;

    if (!pp_on || a < 0 || b < 0 || a >= PEOPLE_MAX || b >= PEOPLE_MAX || a == b || !may_talk(a) || !may_talk(b)) { return 0; }
    dx = pp_ent[b].x - pp_ent[a].x; dz = pp_ent[b].z - pp_ent[a].z;
    pp_per[a].talk = b + 1; pp_per[b].talk = a + 1;
    pp_per[a].state = pp_per[b].state = TALK;
    /* Each turned to the other and fixed there: from the side the two stand ->  <- , and the camera walks round them (4.2). */
    pp_ent[a].yaw = df_atan2(dx, dz);
    pp_ent[b].yaw = df_atan2(-dx, -dz);
    pp_ent[a].moving = pp_ent[b].moving = 1;
    pp_ent[a].hold = pp_ent[b].hold = 1;
    pp_ent[a].frame = pp_ent[b].frame = TALK_FRAME;
    return 1;
}

void people_talk_end(int i) { pp_talk_end(i); }

int people_talking(int i)
{
    return i >= 0 && i < PEOPLE_MAX && pp_living(i) && pp_per[i].talk && pp_per[i].state == TALK ? pp_per[i].talk - 1 : -1;
}

int people_talk_point(int i, float *out)
{
    if (i < 0 || i >= PEOPLE_MAX || !pp_living(i)) { return 0; }
    out[0] = pp_ent[i].x;
    out[1] = pp_ent[i].y + entity_height(&pp_ent[i]) * 0.5f;
    out[2] = pp_ent[i].z;
    return 1;
}

int people_pair(const Camera *cam, PeoplePairOk ok, void *user, int *a, int *b)
{
    static int who[PEOPLE_MAX];
    static float to_camera[PEOPLE_MAX];
    double x0, z0;
    int most, climate, day, i, j, n = 0;

    if (!pp_on || !cam || !pp_town_near(cam, &x0, &z0, &most, &climate, &day) || !day) { return 0; }
    /* Those who may talk, once, each with its distance to the camera squared: the pairs are looked for among them. */
    for (i = 0; i < PEOPLE_MAX; i++) {
        float dx = pp_ent[i].x - cam->x, dz = pp_ent[i].z - cam->z;

        if (!may_talk(i)) { continue; }
        who[n] = i; to_camera[n] = dx * dx + dz * dz; n++;
    }
    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            float dx = pp_ent[who[j]].x - pp_ent[who[i]].x, dz = pp_ent[who[j]].z - pp_ent[who[i]].z;

            /* A step apart, and the nearer of the two near enough to the camera to be read. */
            if (dx * dx + dz * dz > TALK_MEET * TALK_MEET || (to_camera[i] < to_camera[j] ? to_camera[i] : to_camera[j]) > TALK_START_RANGE * TALK_START_RANGE) { continue; }
            if (ok && !ok(who[i], who[j], user)) { continue; }
            *a = who[i]; *b = who[j];
            return 1;
        }
    }
    return 0;
}
