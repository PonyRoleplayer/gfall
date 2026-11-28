#include "game/dagger/tables/magic.h"
#include "game/dagger/play/magic/spellmaker.h"
#include "game/dagger/play/magic/spellbook.h"
#include "game/dagger/play/magic/magic.h"
#include "game/dagger/play/items/inventory.h"
#include "game/dagger/play/people/law.h"
#include "game/dagger/play/play.h"
#include "game/dagger/tables/magicdefs.h"
#include "game/dagger/tables/itemdefs.h"
#include "engine/core/mem.h"

/* See spellmaker.h. */

static Maker g;

const Maker *maker_state(void) { return &g; }

static int type_of(int slot) { return g.spell[SPELL_TYPE_AT + slot * 2]; }
static int sub_of(int slot) { return g.spell[SPELL_TYPE_AT + slot * 2 + 1]; }
static int cost_of(int slot) { return (short)(g.spell[SPELL_COST_AT + slot * 2] | (g.spell[SPELL_COST_AT + 1 + slot * 2] << 8)); }
static void store_cost(int slot, int value)
{
    g.spell[SPELL_COST_AT + slot * 2] = (df_u8)(value & 255); g.spell[SPELL_COST_AT + 1 + slot * 2] = (df_u8)((value >> 8) & 255);
}

void maker_new(void)
{
    int k;

    mem_zero(&g, sizeof(g));
    for (k = 0; k < SPELL_RECORD; k++) { g.spell[k] = 1; }
    for (k = MAKER_NAME_AT; k < MAKER_NAME_AT + 24; k++) { g.spell[k] = 0; }
    g.spell[SPELL_TARGET_AT] = 0; g.spell[SPELL_ELEMENT_AT] = ELEMENT_MAGIC;
    for (k = 0; k < 6; k++) { g.spell[k] = MAGIC_EFFECT_NONE; }
    for (k = 8; k < 14; k++) { g.spell[k] = 0; }
    g.slot = 0; g.kind = 0;
}

int maker_targets(void)
{
    int mode, k, class;

    mode = 2;
    for (k = 0; k < 3; k++) {
        if (type_of(k) == MAGIC_EFFECT_NONE) { continue; }
        class = effect_target_class(type_of(k));
        if (class == 2) { continue; }
        mode = class;
    }
    return mode;
}

int maker_elements(void)
{
    int best, v, k;

    best = 0;
    for (k = 0; k < 3; k++) {
        v = effect_element_level(type_of(k));
        if (v > best) { best = v; }
    }
    return best;
}

int maker_free_slot(void)
{
    int k;

    for (k = 0; k < 3; k++) { if (type_of(k) == MAGIC_EFFECT_NONE) { return k; } }
    return -1;
}

int maker_effect_list(int *types, int cap)
{
    int mode, i, n, class;

    mode = maker_targets();
    n = 0;
    for (i = 0; i < EFFECTS && n < cap; i++) {
        if (!effect_name(i)[0]) { continue; }
        class = effect_target_class(i);
        if (!(class == 2 || mode == 2 || class == mode)) { continue; }
        types[n++] = i;
    }
    return n;
}

int maker_subtype_count(int type)
{
    int n;

    for (n = 0; n < SUB_EFFECTS_MOST && effect_sub_name(type, n); n++) { }
    return n;
}

int maker_pick_effect(int type)
{
    int slot, mode;

    slot = maker_free_slot();
    if (slot < 0) { return -1; }
    g.slot = slot;
    g.spell[SPELL_TYPE_AT + slot * 2] = (df_u8)type;
    if (maker_elements() == 0) { g.spell[SPELL_ELEMENT_AT] = ELEMENT_MAGIC; }
    mode = maker_targets();
    if (mode != 2) {
        if (mode == 0 && g.spell[SPELL_TARGET_AT] != 0) { g.spell[SPELL_TARGET_AT] = 0; }
        if (mode == 1 && g.spell[SPELL_TARGET_AT] == 0) { g.spell[SPELL_TARGET_AT]++; }
    }
    /* With no subtypes the effect's numbers are chosen at once; else after the subtype. */
    if (!maker_subtype_count(type)) { g.kind = effect_flags(type, 0); }
    return slot;
}

void maker_pick_subtype(int sub)
{
    int type;

    type = type_of(g.slot);
    g.spell[SPELL_TYPE_AT + g.slot * 2 + 1] = (df_u8)sub;
    g.kind = effect_flags(type, sub);
}

void maker_edit(int slot)
{
    int sub;

    if (slot < 0 || slot > 2 || type_of(slot) == MAGIC_EFFECT_NONE) { return; }
    g.slot = slot;
    sub = sub_of(slot);
    if (sub == MAGIC_EFFECT_NONE) { sub = 0; }
    g.kind = effect_flags(type_of(slot), sub);
    if (!g.kind) { maker_recompute(); }
}

void maker_delete(int slot)
{
    int k;

    if (slot < 0 || slot > 2) { return; }
    g.spell[SPELL_TYPE_AT + slot * 2] = g.spell[SPELL_TYPE_AT + slot * 2 + 1] = MAGIC_EFFECT_NONE;
    for (k = 0; k < 3; k++) { g.spell[SPELL_DURATION_AT + slot * 3 + k] = 1; g.spell[SPELL_CHANCE_AT + slot * 3 + k] = 1; }
    for (k = 0; k < 5; k++) { g.spell[SPELL_MAGNITUDE_AT + slot * 5 + k] = 1; }
    store_cost(slot, 0);
}

void maker_select(int slot) { if (slot >= 0 && slot < 3) { g.slot = slot; } }

void maker_close_panel(void) { g.kind = 0; }

/* Handler index -> the byte, its limit and its pair offset (spellmaker_duration_base .. spellmaker_magnitude_per_level). */
static int spin_at(int index, int *limit, int *pair)
{
    static const int base[11] = {14, 14, 14, 23, 23, 23, 32, 32, 32, 32, 32};
    static const int step[11] = {0, 1, 2, 0, 1, 2, 0, 1, 2, 3, 4};
    static const int top[11] = {60, 60, 20, 100, 100, 20, 100, 100, 100, 100, 20};
    static const int offset[11] = {0, 0, 0, 0, 0, 0, 1, -1, 1, -1, 0};

    *limit = top[index]; *pair = offset[index];
    return base[index] + (index < 3 ? g.slot * 3 : index < 6 ? g.slot * 3 : g.slot * 5) + step[index];
}

int maker_spin_allowed(int index)
{
    int r;

    r = index % 11;
    /* The original's own test: the chance bit also admits the duration spinners, the magnitude bit every one. */
    return (r < 3 && (g.kind & 1)) || (r < 6 && (g.kind & 2)) || (g.kind & 4);
}

void maker_adjust(int index, int delta)
{
    int at, limit, pair;
    df_u8 *value;

    if (index < 0 || index > 10 || !g.kind) { return; }
    at = spin_at(index, &limit, &pair);
    value = &g.spell[at];
    *value = (df_u8)(*value + delta);
    if (*value < 1) { *value = 1; }
    if (*value > limit) { *value = (df_u8)limit; }
    if (pair < 0 && value[pair] > *value) { value[pair] = *value; }
    if (pair > 0 && value[pair] < *value) { value[pair] = *value; }
}

int maker_value(int index)
{
    int limit, pair;

    if (index < 0 || index > 10) { return 0; }
    return g.spell[spin_at(index, &limit, &pair)];
}

void maker_recompute(void)
{
    int last, k, d[3], ch[3], m[5];
    const df_i16 *record;

    last = -1;
    for (k = 0; k < 3; k++) { if (type_of(k) != MAGIC_EFFECT_NONE) { last = k; } }
    if (last < 0 || type_of(g.slot) == MAGIC_EFFECT_NONE) { return; }
    record = effect_costs(type_of(last), sub_of(last));
    for (k = 0; k < 3; k++) { d[k] = g.spell[SPELL_DURATION_AT + g.slot * 3 + k]; ch[k] = g.spell[SPELL_CHANCE_AT + g.slot * 3 + k]; }
    for (k = 0; k < 5; k++) { m[k] = g.spell[SPELL_MAGNITUDE_AT + g.slot * 5 + k]; }
    store_cost(g.slot, effect_cost_raw(type_of(g.slot), record, d, ch, m));
}

void maker_set_element(int element)
{
    if (element < 0 || element > 4) { return; }
    if (element == 4 || maker_elements() > 0) { g.spell[SPELL_ELEMENT_AT] = (df_u8)element; }
}

void maker_set_target(int target)
{
    int mode;

    if (target < 0 || target > 4) { return; }
    mode = maker_targets();
    if (target == 0 ? mode != 1 : mode != 0) { g.spell[SPELL_TARGET_AT] = (df_u8)target; }
}

void maker_icon(int step)
{
    g.spell[SPELL_ICON_AT] = (df_u8)((g.spell[SPELL_ICON_AT] + MAKER_ICONS + step) % MAKER_ICONS);
}

void maker_set_name(const char *name)
{
    int i;

    for (i = 0; i < MAKER_NAME_LEN && name && name[i]; i++) { g.spell[MAKER_NAME_AT + i] = (df_u8)name[i]; }
    for (; i < 25; i++) { g.spell[MAKER_NAME_AT + i] = 0; }
}

int maker_price(void)
{
    return (cost_of(0) + cost_of(1) + cost_of(2)) * target_factor(g.spell[SPELL_TARGET_AT]) * SPELLMAKER_PRICE_MUL;
}

int maker_shown(void)
{
    return (((cost_of(0) + cost_of(1) + cost_of(2)) * target_factor(g.spell[SPELL_TARGET_AT])) >> 1) << 2;
}

int maker_spell_points(void)
{
    SpellDef def;
    int k, n;

    mem_zero(&def, sizeof(def));
    def.target = g.spell[SPELL_TARGET_AT]; def.element = g.spell[SPELL_ELEMENT_AT];
    for (k = 0; k < 3; k++) {
        def.group[k] = g.spell[SPELL_TYPE_AT + k * 2]; def.sub[k] = g.spell[SPELL_TYPE_AT + k * 2 + 1];
        for (n = 0; n < 3; n++) { def.duration[k][n] = g.spell[SPELL_DURATION_AT + k * 3 + n]; def.chance[k][n] = g.spell[SPELL_CHANCE_AT + k * 3 + n]; }
        for (n = 0; n < 5; n++) { def.magnitude[k][n] = g.spell[SPELL_MAGNITUDE_AT + k * 5 + n]; }
    }
    return spell_cost(&def, character_state());
}

int maker_buy(void)
{
    CustomSpell *custom;
    df_u32 book;
    int price, k, slot, count;
    df_u32 rows[SPELLBOOK_MOST];

    if (type_of(0) == MAGIC_EFFECT_NONE && type_of(1) == MAGIC_EFFECT_NONE && type_of(2) == MAGIC_EFFECT_NONE) { return 0; }
    if (!g.spell[MAKER_NAME_AT]) { return TEXT_SPELL_NO_NAME; }
    price = maker_price();
    if (!gold_can_afford(price)) { return TEXT_SPELL_TOO_DEAR; }
    book = inventory_book();
    if (!book) { return -1; }
    count = spell_rows(book, rows, SPELLBOOK_MOST);
    slot = -1;
    for (k = 0; k < CUSTOM_SPELLS; k++) { if (!custom_spell_edit(k)->used) { slot = k; break; } }
    if (count > SPELLBOOK_MOST || slot < 0) { return TEXT_SPELLBOOK_FULL; }
    gold_spend(price);
    custom = custom_spell_edit(slot);
    custom->used = 1;
    mem_copy(custom->record, g.spell, SPELL_RECORD);
    spells_sync_custom(game_state());
    spell_create(book, CUSTOM_SPELL_ID + slot);
    play_sound(SND_SPELL_BOUGHT);
    maker_new();
    return TEXT_SPELL_MADE;
}
