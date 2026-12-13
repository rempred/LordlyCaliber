/* Item effect programs: bounded forward-only branches and base character effects.
 * Query stores rolled results; apply never rerolls. Battle actors are not accepted. */
#include "item-context.h"
extern u32 lc_tree_index[];
extern u8 lc_tree_state[];
extern u32 lc_item_visual_index[];
extern u8 lc_item_native_pixels[], lc_item_native_palettes[];
extern s32 rand(void);
extern void osWritebackDCache(void *, s32);
extern s32 lc_base_effect(u8, s32, u16, u8);

typedef struct {
    s32 amount;
    u8 op, percent, pad[2];
} Step;
typedef struct {
    u16 item;
    u8 count, valid;
    Step steps[16];
} Plan;
#define PLANS ((Plan *)lc_tree_state)
#define CONTEXT (*(s32 *)(lc_tree_state + 30000))
static s32 hp(s32 id) {
    return id < 100 ? g_player_character_records[id].record.hp : g_player_soldier_pool.hp[id - 100];
}
static s32 status(s32 id) {
    return id < 100 ? g_player_character_records[id].record.status_flags
                    : g_player_soldier_pool.status_flags[id - 100];
}
static s32 maximum(s32 id) {
    return id < 100 ? g_player_character_records[id].record.max_hp : g_player_soldier_pool.max_hp;
}
static s32 limit(s32 id) {
    s32 n, cap;
    if (id < 100)
        return maximum(id);
    n = func_00040FF4(0, id);
    cap = maximum(id) / 3 * n;
    if (n == 3)
        cap += maximum(id) % 3;
    return cap;
}
static s32 clamp(s32 v, s32 cap) {
    if (v < 0)
        return 0;
    if (v > cap)
        return cap;
    return v;
}
int lc_tree_has(int item) {
    return item > 0 && item < 45 && lc_tree_index[item] != 0;
}
/* Preview only a deterministic heal. Painting a menu must never roll RNG or prepare a plan. */
int lc_fixed_heal(int item, int id) {
    const u8 *step;
    int amount;
    if (!lc_tree_has(item) || id <= 0 || id >= 220)
        return -1;
    step = (const u8 *)lc_tree_index[item];
    if (step[0] != 1 || step[16] || *(const s16 *)(step + 2) != *(const s16 *)(step + 4))
        return -1;
    amount = *(const s16 *)(step + 2);
    return step[1] ? maximum(id) * amount / 100 : amount;
}
void lc_tree_context(int context) {
    CONTEXT = context;
}
/* Copy into the menu's own resource buffers. Keep their ownership/lifetime and
 * every icon beyond the four sparkle frames. Both colour variants receive the
 * selected palette; the two result-icon palettes remain native. Selecting an
 * untouched item restores the original sheet, so custom artwork cannot leak. */
void lc_item_visual_select(int item, u8 *pixels, u8 *palettes) {
    const u8 *custom = 0;
    int i;
    if (!pixels || !palettes)
        return;
    if (item > 0 && item < 45)
        custom = (const u8 *)lc_item_visual_index[item];
    for (i = 0; i < 2048; i++)
        pixels[i] = custom ? custom[i] : lc_item_native_pixels[i];
    for (i = 0; i < 128; i++)
        palettes[i] = lc_item_native_palettes[i];
    if (custom)
        for (i = 0; i < 32; i++)
            palettes[i] = palettes[96 + i] = custom[2048 + i];
    osWritebackDCache(pixels, 2048);
    osWritebackDCache(palettes, 128);
}
static u16 *item_stat(CharacterRecord *row, unsigned index) {
    if (index == 0)
        return &row->strength;
    if (index == 1)
        return &row->vitality;
    if (index == 2)
        return &row->intelligence;
    if (index == 3)
        return &row->mentality;
    if (index == 4)
        return &row->agility;
    return &row->dexterity;
}

static int retail(int item, int id, int context) {
    CharacterRecord *c = id < 100 ? &g_player_character_records[id].record : 0;
    if (item <= 3)
        return hp(id) > 0 && hp(id) < limit(id) && (context == 0 || !(status(id) & 4));
    if (item == 6)
        return hp(id) > 0 && (status(id) & 4) != 0;
    if (item == 7)
        return id < 100 && hp(id) == 0;
    if (id >= 100)
        return context == 1 && (item == 4 || item == 5);
    if (item == 9)
        return c->level < 99;
    if (item == 10)
        return c->max_hp < 999;
    if (item >= 11 && item <= 16)
        return *item_stat(c, item - 11) < 999;
    if (item == 17)
        return c->alignment < 100;
    if (item == 18)
        return c->alignment > 0;
    return 1;
}
static int predicate(int op, int value, int id, int context) {
    CharacterRecord *c = id < 100 ? &g_player_character_records[id].record : 0;
    switch (op) {
    case 0:
        return retail(value, id, context);
    case 1:
        return hp(id) > 0;
    case 2:
        return hp(id) == 0;
    case 3:
        return hp(id) < limit(id);
    case 4:
        return (status(id) & 4) != 0;
    case 5:
        return id < 100;
    case 6:
        return id >= 100;
    case 7:
        return hp(id) * 100 < maximum(id) * value;
    case 8:
        return id < 100 && c->secondary_class_id == value;
    case 9:
        return id < 100 && c->fatigue >= value;
    case 10:
        return id < 100 && c->alignment >= value;
    case 11:
        return id < 100 && c->luck >= value;
    case 12:
        return context == 0;
    case 13:
        return context == 1;
    }
    return 0;
}
/* Stat effects share the same bounds for eligibility, the result number and application. */
static s32 stat_change(int op, int amount, CharacterRecord *c) {
    s32 before, minimum = op == 6 ? 1 : 0, maximum = op >= 13 ? 100 : 999;
    if (op == 6)
        before = c->max_hp;
    else if (op <= 12)
        before = *item_stat(c, op - 7);
    else if (op == 13)
        before = c->alignment;
    else
        before = c->luck;
    return minimum + clamp(before + amount - minimum, maximum - minimum) - before;
}
static int possible(int op, int lo, int hi, int id, int percent) {
    CharacterRecord *c = id < 100 ? &g_player_character_records[id].record : 0;
    if (op == 1)
        return hp(id) > 0 && hp(id) < limit(id) && (percent ? maximum(id) * hi / 100 : hi) > 0;
    if (op == 3)
        return (status(id) & 4) != 0;
    if (id >= 100)
        return 0;
    if (op == 2)
        return c->fatigue > 0 && hi > 0;
    if (op == 4)
        return hp(id) == 0;
    if (op == 5)
        return c->level < 99;
    return stat_change(op, lo, c) != 0 || stat_change(op, hi, c) != 0;
}
/* Conditions are checked against the activation state; actions apply in order. */
int lc_tree_prepare(int item, int id, int context, int query) {
    const u8 *code;
    const u8 *n;
    int pc = 0, steps = 0, count = 0, op, lo, hi, value, first = 0, shown = 0;
    Plan *plan;
    if (id <= 0 || id >= 220 || !lc_tree_has(item))
        return 0;
    plan = &PLANS[id];
    if (query) {
        plan->item = item;
        plan->count = 0;
        plan->valid = 1;
    }
    code = (const u8 *)lc_tree_index[item];
    while (steps++ < 140) {
        n = code + pc * 16;
        op = n[0];
        if (!op)
            break;
        if (op == 127) {
            pc = *(const u16 *)(n + 4);
            continue;
        }
        if (op >= 128) {
            value = predicate(op - 128, *(const u16 *)(n + 2), id, context);
            if (n[1])
                value = !value;
            pc = value ? pc + 1 : *(const u16 *)(n + 4);
            continue;
        }
        lo = *(const s16 *)(n + 2);
        hi = *(const s16 *)(n + 4);
        pc++;
        if (!query) {
            if (possible(op, lo, hi, id, n[1]))
                return 1;
            continue;
        }
        if (id >= 100 && op != 1 && op != 3)
            continue;
        if (count >= 16) {
            plan->valid = 0;
            return 0;
        }
        value = lo;
        if (hi != lo)
            value = lo + (u32)rand() % (hi - lo + 1);
        if (op == 5 && lo == hi)
            rand(); /* Retail level-up preparation advances RNG. */
        plan->steps[count].op = op;
        plan->steps[count].percent = n[1];
        plan->steps[count].amount = value;
        if (!shown && possible(op, lo, hi, id, n[1])) {
            first = value;
            shown = 1;
            if ((op == 1 || op == 4) && n[1])
                first = maximum(id) * value / 100;
            if (op == 1)
                first = clamp(first, limit(id) - hp(id));
            else if (op == 2)
                first = clamp(first, g_player_character_records[id].record.fatigue);
            else if (op == 3)
                first = 0;
            else if (op == 4) {
                first = clamp(first, maximum(id));
                if (first < 1)
                    first = 1;
            } else if (op == 5)
                first = clamp(first, 99 - g_player_character_records[id].record.level);
            else
                first = stat_change(op, value, &g_player_character_records[id].record);
        }
        count++;
    }
    if (query)
        plan->count = count;
    return query ? first : 0;
}
int lc_tree_allowed(int item, int id, int context) {
    return lc_tree_prepare(item, id, context, 0);
}
static void apply_step(int id, Step *s) {
    CharacterRecord *c = id < 100 ? &g_player_character_records[id].record : 0;
    int n = s->amount, op = s->op, value, i;
    if (op == 1) {
        if (hp(id) == 0)
            return;
        if (s->percent)
            n = maximum(id) * n / 100;
        value = clamp(hp(id) + n, limit(id));
        if (id < 100)
            c->hp = value;
        else
            g_player_soldier_pool.hp[id - 100] = value;
        return;
    }
    if (op == 3) {
        if (id < 100)
            c->status_flags &= ~4;
        else
            g_player_soldier_pool.status_flags[id - 100] &= ~4;
        return;
    }
    if (id >= 100)
        return;
    if (op == 2) {
        c->fatigue = clamp(c->fatigue - n, 255);
        return;
    }
    if (op == 4) {
        if (c->hp == 0) {
            value = s->percent ? c->max_hp * n / 100 : n;
            if (value < 1)
                value = 1;
            c->hp = clamp(value, c->max_hp);
            c->status_flags &= ~4;
        }
        return;
    }
    if (op == 5) {
        for (i = 0; i < n && c->level < 99; i++)
            character_apply_level_up(c);
        return;
    }
    n = stat_change(op, n, c);
    if (op == 6) {
        c->max_hp += n;
        if (c->hp > c->max_hp)
            c->hp = c->max_hp;
        return;
    }
    if (op <= 12) {
        *item_stat(c, op - 7) += n;
        return;
    }
    if (op == 13)
        c->alignment += n;
    else if (op == 14)
        c->luck += n;
}
s32 lc_tree_effect(u8 apply, s32 value, u16 item, u8 id) {
    Plan *p;
    int i;
    if (!lc_tree_has(item))
        return lc_base_effect(apply, value, item, id);
    if (id == 0 || id >= 220)
        return 0;
    if (!apply)
        return lc_tree_prepare(item, id, CONTEXT, 1);
    p = &PLANS[id];
    if (!p->valid || p->item != item)
        return 0;
    p->valid = 0;
    for (i = 0; i < p->count; i++)
        apply_step(id, &p->steps[i]);
    return value;
}
