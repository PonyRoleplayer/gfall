#include "made.h"

static int parse_i(const char *s, int *out)
{
    int i;
    int n;
    int sign;

    if (!s || !s[0]) {
        return 0;
    }
    i = 0;
    sign = 1;
    if (s[0] == '-') {
        sign = -1;
        i = 1;
    }
    if (s[i] < '0' || s[i] > '9') {
        return 0;
    }
    n = 0;
    while (s[i] >= '0' && s[i] <= '9') {
        n = n * 10 + (s[i] - '0');
        i++;
    }
    *out = sign * n;
    return 1;
}

/* Thousandths, from dat_value's three-decimal float. */
static int parse_milli(const char *s, int *out)
{
    int i;
    int whole;
    int frac;
    int digits;
    int place;

    if (!s || s[0] < '0' || s[0] > '9') {
        return 0;
    }
    i = 0;
    whole = 0;
    while (s[i] >= '0' && s[i] <= '9') {
        whole = whole * 10 + (s[i] - '0');
        i++;
    }
    frac = 0;
    digits = 0;
    place = 100;
    if (s[i] == '.') {
        i++;
        while (s[i] >= '0' && s[i] <= '9' && digits < 3) {
            frac += (s[i] - '0') * place;
            place /= 10;
            digits++;
            i++;
        }
    }
    *out = whole * 1000 + frac;
    return 1;
}

static int field_at(const DatFile *f, int kind, int row, const char *want, char *dst, int cap)
{
    int n;
    int i;
    int type;
    int size;
    int count;
    char name[32];

    if (dst && cap > 0) {
        dst[0] = 0;
    }
    if (!f || kind < 0 || row < 0 || !want) {
        return 0;
    }
    n = dat_fields(f, kind);
    for (i = 0; i < n; i++) {
        name[0] = 0;
        if (!dat_field(f, kind, i, name, (int)sizeof(name), &type, &size, &count)) {
            break;
        }
        if (df_eq(name, want)) {
            return dat_value(f, kind, row, i, 0, dst, cap);
        }
    }
    return 0;
}

static int row_id(const DatFile *f, int kind, int row, int *id)
{
    char text[16];

    text[0] = 0;
    if (!dat_value(f, kind, row, 0, 0, text, (int)sizeof(text))) {
        return 0;
    }
    return parse_i(text, id);
}

static int find_row(const DatFile *f, const char *tag, int id, int *kind_out)
{
    int kind;
    int rows;
    int row;
    int got;

    kind = f ? dat_find_tag(f, tag) : -1;
    if (kind < 0) {
        return -1;
    }
    if (kind_out) {
        *kind_out = kind;
    }
    rows = dat_rows(f, kind);
    for (row = 0; row < rows; row++) {
        got = 0;
        if (row_id(f, kind, row, &got) && got == id) {
            return row;
        }
    }
    return -1;
}

/*
 * The game's own tables (docs/extending.md, 2), when the book has them: the numbers the game makes an item from are TMPL's (the template listed at a place of a group by IGRP)
 * and METL's (one of the ten metals), which a mod changes. The legacy rows this view walks (ITEM, WEAP, ARMR, MATL: the retired first game's, by Daggerfall Unity's ids) keep
 * what the game's tables have no field for: the CIF, the paper doll's records and variants, leather and chain. A legacy weapon id is LEGACY_WEAPON_FIRST + its place among
 * the weapons, an armour id LEGACY_ARMOUR_FIRST + its place; a metal's id is the same in both.
 */
#define LEGACY_WEAPON_FIRST 113
#define LEGACY_ARMOUR_FIRST 102
#define GAME_GROUP_ARMOUR 2
#define GAME_GROUP_WEAPON 3
#define GAME_GROUP_STRIDE 256
#define GAME_METALS 10

/* A number field of a row, 0 when it is not there. */
static int number_at(const DatFile *f, int kind, int row, const char *field, int *out)
{
    char text[32];

    text[0] = 0;
    return field_at(f, kind, row, field, text, (int)sizeof(text)) && parse_i(text, out);
}

/* The template at a place of a group: its weight in quarter-kilograms, its value and its condition. 0 when the book has not the game's tables or the place is empty. */
static int game_template(const DatFile *f, int group, int index, int *weight, int *value, int *condition)
{
    int place_kind, template_kind, place, row, id;

    place_kind = -1;
    template_kind = -1;
    place = index >= 0 ? find_row(f, "IGRP", group * GAME_GROUP_STRIDE + index, &place_kind) : -1;
    if (place < 0 || !number_at(f, place_kind, place, "template", &id)) {
        return 0;
    }
    row = find_row(f, "TMPL", id, &template_kind);
    return row >= 0 && number_at(f, template_kind, row, "weight", weight) && number_at(f, template_kind, row, "value", value)
        && number_at(f, template_kind, row, "condition", condition);
}

/* A metal's weight, value and condition numbers. 0 for leather and chain (not metals of the game's ten) or a book without the table. */
static int game_metal(const DatFile *f, int material_id, int *weight, int *value, int *condition)
{
    int kind, row;

    kind = -1;
    row = material_id >= 0 && material_id < GAME_METALS ? find_row(f, "METL", material_id, &kind) : -1;
    return row >= 0 && number_at(f, kind, row, "weight", weight) && number_at(f, kind, row, "value", value) && number_at(f, kind, row, "condition", condition);
}

int made_weapon_at(const DatFile *f, int index, int *id, char *name, int namecap)
{
    int kind;
    int item_kind;
    int got;
    int item;

    if (id) {
        *id = 0;
    }
    if (name && namecap > 0) {
        name[0] = 0;
    }
    kind = f ? dat_find_tag(f, "WEAP") : -1;
    if (kind < 0 || index < 0 || index >= dat_rows(f, kind)) {
        return 0;
    }
    if (!row_id(f, kind, index, &got)) {
        return 0;
    }
    if (id) {
        *id = got;
    }
    item_kind = -1;
    item = find_row(f, "ITEM", got, &item_kind);
    if (item >= 0) {
        field_at(f, item_kind, item, "name", name, namecap);
    }
    if (name && namecap > 0 && !name[0]) {
        dat_value(f, kind, index, 0, 0, name, namecap);
    }
    return 1;
}

int made_material_at(const DatFile *f, int index, int *id, char *name, int namecap)
{
    int kind;
    int got;

    if (id) {
        *id = 0;
    }
    if (name && namecap > 0) {
        name[0] = 0;
    }
    kind = f ? dat_find_tag(f, "MATL") : -1;
    if (kind < 0 || index < 0 || index >= dat_rows(f, kind)) {
        return 0;
    }
    if (!row_id(f, kind, index, &got)) {
        return 0;
    }
    if (id) {
        *id = got;
    }
    field_at(f, kind, index, "name", name, namecap);
    return 1;
}

int made_cif(const DatFile *f, int weapon_id)
{
    int kind;
    int row;
    int cif;
    char text[16];

    kind = -1;
    row = find_row(f, "WEAP", weapon_id, &kind);
    if (row < 0) {
        return -1;
    }
    text[0] = 0;
    if (!field_at(f, kind, row, "cif", text, (int)sizeof(text)) || !parse_i(text, &cif)) {
        return -1;
    }
    return cif;
}

int made_of(const DatFile *f, int weapon_id, int material_id, MadeItem *out)
{
    int item_kind;
    int mat_kind;
    int item;
    int mat;
    int milli;
    int quarters;
    int weight_q;
    int price;
    int value_q;
    int hits;
    int condition_q;
    int n;
    int q;
    int r;
    char text[32];
    int game_item, game_mat, game_weight, game_value, game_condition, metal_weight, metal_value, metal_condition;

    if (!out) {
        return 0;
    }
    out->quarters = 0;
    out->value = 0;
    out->condition = 0;
    out->cif = made_cif(f, weapon_id);
    item_kind = -1;
    mat_kind = -1;
    item = find_row(f, "ITEM", weapon_id, &item_kind);
    mat = find_row(f, "MATL", material_id, &mat_kind);
    if (item < 0 || mat < 0) {
        return 0;
    }
    text[0] = 0;
    if (!field_at(f, item_kind, item, "weight", text, (int)sizeof(text)) || !parse_milli(text, &milli)) {
        return 0;
    }
    /* (int)(kg * 4 + 0.001), kg in thousandths. */
    quarters = (milli * 4 + 1) / 1000;
    text[0] = 0;
    if (!field_at(f, mat_kind, mat, "weight_q", text, (int)sizeof(text)) || !parse_i(text, &weight_q)) {
        return 0;
    }
    /* The game's own numbers where the book has them (game_template, game_metal). */
    game_item = game_template(f, GAME_GROUP_WEAPON, weapon_id - LEGACY_WEAPON_FIRST, &game_weight, &game_value, &game_condition);
    game_mat = game_metal(f, material_id, &metal_weight, &metal_value, &metal_condition);
    if (game_item) {
        quarters = game_weight;
    }
    if (game_mat) {
        weight_q = metal_weight;
    }
    n = quarters * weight_q;
    q = n / 4;
    r = n % 4;
    if (r < 0) {
        r = -r;
    }
    if (r > 2 || (r == 2 && (q & 1))) {
        q++;
    }
    out->quarters = q;
    text[0] = 0;
    price = 0;
    value_q = 0;
    if (field_at(f, item_kind, item, "price", text, (int)sizeof(text))) {
        parse_i(text, &price);
    }
    text[0] = 0;
    if (field_at(f, mat_kind, mat, "value_q", text, (int)sizeof(text))) {
        parse_i(text, &value_q);
    }
    if (game_item) {
        price = game_value;
    }
    if (game_mat) {
        value_q = metal_value;
    }
    out->value = price * 3 * value_q;
    text[0] = 0;
    hits = 0;
    condition_q = 0;
    if (field_at(f, item_kind, item, "hit_points", text, (int)sizeof(text))) {
        parse_i(text, &hits);
    }
    text[0] = 0;
    if (field_at(f, mat_kind, mat, "condition_q", text, (int)sizeof(text))) {
        parse_i(text, &condition_q);
    }
    if (game_item) {
        hits = game_condition;
    }
    if (game_mat) {
        condition_q = metal_condition;
    }
    out->condition = hits * condition_q / 4;
    return 1;
}

int made_armour_at(const DatFile *f, int index, int *id, char *name, int namecap)
{
    int kind;
    int item_kind;
    int got;
    int item;

    if (id) {
        *id = 0;
    }
    if (name && namecap > 0) {
        name[0] = 0;
    }
    kind = f ? dat_find_tag(f, "ARMR") : -1;
    if (kind < 0 || index < 0 || index >= dat_rows(f, kind)) {
        return 0;
    }
    if (!row_id(f, kind, index, &got)) {
        return 0;
    }
    if (id) {
        *id = got;
    }
    item_kind = -1;
    item = find_row(f, "ITEM", got, &item_kind);
    if (item >= 0) {
        field_at(f, item_kind, item, "name", name, namecap);
    }
    if (name && namecap > 0 && !name[0]) {
        dat_value(f, kind, index, 0, 0, name, namecap);
    }
    return 1;
}

int made_armour(const DatFile *f, int armour_id, int material_id, MadeItem *out)
{
    int item_kind;
    int mat_kind;
    int item;
    int mat;
    int milli;
    int quarters;
    int weight_q;
    int price;
    int value_q;
    int value_mul;
    int hits;
    int condition_q;
    int n;
    int q;
    int r;
    char text[32];
    int game_item, game_mat, game_weight, game_value, game_condition, metal_weight, metal_value, metal_condition;

    if (!out) {
        return 0;
    }
    out->quarters = 0;
    out->value = 0;
    out->condition = 0;
    out->cif = -1;
    item_kind = -1;
    mat_kind = -1;
    item = find_row(f, "ITEM", armour_id, &item_kind);
    mat = find_row(f, "MATL", material_id, &mat_kind);
    if (item < 0 || mat < 0) {
        return 0;
    }
    text[0] = 0;
    if (!field_at(f, item_kind, item, "weight", text, (int)sizeof(text)) || !parse_milli(text, &milli)) {
        return 0;
    }
    quarters = (milli * 4 + 1) / 1000;
    text[0] = 0;
    if (!field_at(f, mat_kind, mat, "weight_q", text, (int)sizeof(text)) || !parse_i(text, &weight_q)) {
        return 0;
    }
    game_item = game_template(f, GAME_GROUP_ARMOUR, armour_id - LEGACY_ARMOUR_FIRST, &game_weight, &game_value, &game_condition);
    game_mat = game_metal(f, material_id, &metal_weight, &metal_value, &metal_condition);
    if (game_item) {
        quarters = game_weight;
    }
    if (game_mat) {
        weight_q = metal_weight;
    }
    n = quarters * weight_q;
    q = n / 4;
    r = n % 4;
    if (r < 0) {
        r = -r;
    }
    if (r > 2 || (r == 2 && (q & 1))) {
        q++;
    }
    out->quarters = q;
    text[0] = 0;
    price = 0;
    value_q = 0;
    value_mul = 1;
    if (field_at(f, item_kind, item, "price", text, (int)sizeof(text))) {
        parse_i(text, &price);
    }
    text[0] = 0;
    if (field_at(f, mat_kind, mat, "value_q", text, (int)sizeof(text))) {
        parse_i(text, &value_q);
    }
    text[0] = 0;
    if (field_at(f, mat_kind, mat, "value_mul", text, (int)sizeof(text))) {
        parse_i(text, &value_mul);
    }
    if (game_item) {
        price = game_value;
    }
    if (game_mat) {
        value_q = metal_value;
    }
    out->value = price * value_mul * value_q;
    text[0] = 0;
    hits = 0;
    condition_q = 0;
    if (field_at(f, item_kind, item, "hit_points", text, (int)sizeof(text))) {
        parse_i(text, &hits);
    }
    text[0] = 0;
    if (field_at(f, mat_kind, mat, "condition_q", text, (int)sizeof(text))) {
        parse_i(text, &condition_q);
    }
    if (game_item) {
        hits = game_condition;
    }
    if (game_mat) {
        condition_q = metal_condition;
    }
    out->condition = hits * condition_q / 4;
    return 1;
}

int made_variant(const DatFile *f, int armour_id, int material_id, int *low, int *high)
{
    int kind;
    int row;
    const char *lo;
    const char *hi;
    char text[16];
    int a;
    int b;

    if (low) {
        *low = 0;
    }
    if (high) {
        *high = 0;
    }
    kind = -1;
    row = find_row(f, "ARMR", armour_id, &kind);
    if (row < 0) {
        return 0;
    }
    lo = "plate_low";
    hi = "plate_high";
    if (material_id == 10) {
        lo = "leather_low";
        hi = "leather_high";
    } else if (material_id == 11) {
        lo = "chain_low";
        hi = "chain_high";
    }
    text[0] = 0;
    if (!field_at(f, kind, row, lo, text, (int)sizeof(text)) || !parse_i(text, &a)) {
        return 0;
    }
    text[0] = 0;
    if (!field_at(f, kind, row, hi, text, (int)sizeof(text)) || !parse_i(text, &b)) {
        return 0;
    }
    if (low) {
        *low = a;
    }
    if (high) {
        *high = b;
    }
    return 1;
}

int made_picture(const DatFile *f, int armour_id, int material_id, int variant, int man, int shape,
                 int *archive, int *record)
{
    int item_kind;
    int item;
    int low;
    int high;
    int player;
    char text[16];

    if (archive) {
        *archive = 0;
    }
    if (record) {
        *record = 0;
    }
    if (!made_variant(f, armour_id, material_id, &low, &high)) {
        return 0;
    }
    if (variant < low) {
        variant = low;
    }
    if (variant > high) {
        variant = high;
    }
    item_kind = -1;
    item = find_row(f, "ITEM", armour_id, &item_kind);
    if (item < 0) {
        return 0;
    }
    text[0] = 0;
    player = 0;
    if (!field_at(f, item_kind, item, "player_record", text, (int)sizeof(text)) || !parse_i(text, &player)) {
        return 0;
    }
    if (archive) {
        *archive = (man ? 249 : 245) + shape;
    }
    if (record) {
        *record = player + variant;
    }
    return 1;
}
