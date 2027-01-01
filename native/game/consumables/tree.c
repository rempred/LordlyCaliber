/* Item effect programs: bounded forward-only branches and base character effects.
 * Query stores rolled results; apply never rerolls. Battle actors are not accepted.
 * Runs in strict 4 MiB RAM using only resident engine symbols. */
#include "item-context.h"
#include "game/army_org.h"
#include "game/clock420.h"
#include "native-services.h"

#ifndef LC_CUSTOM_STORY_FLAGS_ADDR
#define LC_CUSTOM_STORY_FLAGS_ADDR 0U
#endif
#ifndef LC_CONSUMABLE_COUNT
#define LC_CONSUMABLE_COUNT 45
#endif
#ifndef LC_BAG_CAPACITY
#define LC_BAG_CAPACITY 40
#endif
#ifndef LC_EQUIP_INV_CAPACITY
#define LC_EQUIP_INV_CAPACITY 278
#endif

typedef struct {
    u16 equipment_id;
    u8 equipped_count;
    u8 total_count;
} LcEquipInv;

extern u32 lc_tree_index[];
extern u8 lc_tree_state[];
extern u32 lc_item_visual_index[];
extern u8 lc_item_native_pixels[], lc_item_native_palettes[];
extern s32 rand(void);
extern void func_0002de50(u32, u8 *, u32);
extern void osWritebackDCache(void *, s32);
#ifndef LC_TREE_WAVE_A
extern s32 lc_base_effect(u8, s32, u16, u8);
#endif
extern u32 g_player_goth;
extern u8 g_chaos_frame;
extern Clock420 g_stage_clock_hour;
extern LcEquipInv g_equipment_inventory[];
extern u8 *g_army_org_workspace;

static s32 lc_svc_event_flag_test(s16 flag) {
    return ((s32 (*)(s16))lc_native_services[LC_NSVC_EVENT_FLAG_TEST])(flag);
}
static void lc_svc_event_flag_set(s32 flag, s32 value) {
    ((void (*)(s32, s32))lc_native_services[LC_NSVC_EVENT_FLAG_SET])(flag, value);
}
static s32 lc_svc_find_equip_index(s32 equipment_id) {
    return ((s32 (*)(s32))lc_native_services[LC_NSVC_FIND_EQUIP_INDEX])(equipment_id);
}
static u8 lc_svc_equip_get_rank(u16 equipment_id) {
    return ((u8 (*)(u16))lc_native_services[LC_NSVC_EQUIP_GET_RANK])(equipment_id);
}
static s32 lc_svc_func_00040ff4(s32 a, s32 b) {
    return ((s32 (*)(s32, s32))lc_native_services[LC_NSVC_FUNC_00040FF4])(a, b);
}
static u8 lc_svc_item_get_target_mode(s32 item_id) {
    return ((u8 (*)(s32))lc_native_services[LC_NSVC_ITEM_GET_TARGET_MODE])(item_id);
}
static void lc_svc_char_apply_level_up(CharacterRecord *c) {
    ((void (*)(CharacterRecord *))lc_native_services[LC_NSVC_CHAR_APPLY_LEVEL_UP])(c);
}

typedef struct {
    s32 amount;
    u8 op, flags, step_pc, pad;
} Step;
typedef struct {
    u16 item, char_id;
    u8 count, valid;
    Step steps[16];
} PlanSlot;
#define PLANS ((PlanSlot *)(lc_tree_state + 64))
#define CONTEXT (*(s32 *)lc_tree_state)
#define BATCH_STATE (*(u32 *)(lc_tree_state + 4))
#define BATCH_ITEM (*(u32 *)(lc_tree_state + 8))
#define VISUAL_DIRTY (*(u32 *)(lc_tree_state + 12))
#define BATCH_PREP_MASK ((u32 *)(lc_tree_state + 16))
#define BATCH_DONE_MASK ((u32 *)(lc_tree_state + 36))

void lc_tree_begin(void) {
    int i;
    BATCH_STATE = 0;
    BATCH_ITEM = 0;
    for (i = 0; i < 16; i++)
        PLANS[i].valid = 0;
    for (i = 0; i < 5; i++) {
        BATCH_PREP_MASK[i] = 0;
        BATCH_DONE_MASK[i] = 0;
    }
}

static PlanSlot *find_plan(int item, int id) {
    int i;
    for (i = 0; i < 16; i++) {
        PlanSlot *slot = &PLANS[i];
        if (slot->valid && slot->char_id == id && slot->item == item)
            return slot;
    }
    return 0;
}

static int is_squad_once_op(int op) {
    return (op >= 25 && op <= 29) || op == 31 || op == 32;
}

static int mask_test_and_set(u32 *mask, int bit) {
    u32 word, flag;
    if (bit < 0 || bit >= 160)
        return 0;
    word = (u32)bit >> 5;
    flag = 1U << ((u32)bit & 31U);
    if (mask[word] & flag)
        return 1;
    mask[word] |= flag;
    return 0;
}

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
    n = lc_svc_func_00040ff4(0, id);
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
static s32 clamp_range(s32 v, s32 lo, s32 hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}
int lc_tree_has(int item) {
    return item > 0 && item < LC_CONSUMABLE_COUNT && lc_tree_index[item] != 0;
}
int lc_tree_display_kind(int item) {
    const u8 *code;
    int pc;
    if (!lc_tree_has(item))
        return 0;
    code = (const u8 *)lc_tree_index[item];
    for (pc = 0; pc < 64; pc++) {
        const u8 *n = code + pc * 16;
        int op = n[0];
        if (!op)
            break;
        if (op == 1)
            return 1;
        if (op == 5)
            return 9;
        if (op == 6)
            return 10;
        if (op >= 7 && op <= 12)
            return op + 4;
        if (op == 13)
            return *(const s16 *)(n + 4) < 0 ? 18 : 17;
        if (op == 14)
            return 19;
    }
    return 0;
}
void lc_tree_context(int context) {
    CONTEXT = context;
}
static void visual_copy(u32 rom, u8 *dst, int size) {
    u8 raw[80];
    u8 *chunk = (u8 *)(((u32)raw + 15) & ~15U);
    int i, j;
    for (i = 0; i < size; i += 64) {
        func_0002de50(rom + i, chunk, 64);
        for (j = 0; j < 64; j++)
            dst[i + j] = chunk[j];
    }
}

void lc_item_visual_select(int item, u8 *pixels, u8 *palettes) {
    u32 custom_rom = 0, source;
    int i, aligned;
    if (!pixels || !palettes)
        return;
    if (item > 0 && item < LC_CONSUMABLE_COUNT)
        custom_rom = lc_item_visual_index[item];
    if (!custom_rom && !VISUAL_DIRTY)
        return;
    source = custom_rom ? custom_rom : (u32)lc_item_native_pixels;
    aligned = ((u32)pixels & 15U) == 0 && ((u32)palettes & 15U) == 0;
    if (aligned) {
        func_0002de50(source, pixels, 2048);
        func_0002de50((u32)lc_item_native_palettes, palettes, 128);
    } else {
        visual_copy(source, pixels, 2048);
        visual_copy((u32)lc_item_native_palettes, palettes, 128);
        osWritebackDCache(pixels, 2048);
    }
    if (custom_rom) {
        u8 raw[48];
        u8 *palette = (u8 *)(((u32)raw + 15) & ~15U);
        func_0002de50(custom_rom + 2048, palette, 32);
        for (i = 0; i < 32; i++)
            palettes[i] = palettes[96 + i] = palette[i];
    }
    if (!aligned || custom_rom)
        osWritebackDCache(palettes, 128);
    VISUAL_DIRTY = custom_rom != 0;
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

static int story_flag_read(int flag) {
    if (flag >= 0 && flag < 256)
        return lc_svc_event_flag_test((s16)flag) != 0;
    if (LC_CUSTOM_STORY_FLAGS_ADDR != 0U && flag >= 256 && flag < 768) {
        const u8 *cf = (const u8 *)LC_CUSTOM_STORY_FLAGS_ADDR;
        u32 idx = (u32)(flag - 256);
        return ((cf[idx >> 3] >> (idx & 7U)) & 1U) != 0;
    }
    return 0;
}

static void story_flag_write(int flag, int on) {
    if (flag >= 0 && flag < 256) {
        lc_svc_event_flag_set(flag, on ? 1 : 0);
        return;
    }
    if (LC_CUSTOM_STORY_FLAGS_ADDR != 0U && flag >= 256 && flag < 768) {
        u8 *cf = (u8 *)LC_CUSTOM_STORY_FLAGS_ADDR;
        u32 idx = (u32)(flag - 256);
        if (on)
            cf[idx >> 3] |= (u8)(1U << (idx & 7U));
        else
            cf[idx >> 3] &= (u8)~(1U << (idx & 7U));
    }
}

static int find_member_squad(int id) {
    int s, slot;
    if (CONTEXT == 0 && g_army_org_workspace != 0) {
        ArmyOrgWorkspace *ws = ARMY_ORG_WORKSPACE;
        for (s = 0; s < 30; s++) {
            for (slot = 0; slot < 9; slot++) {
                if (ws->squads[s].members[slot] == (u8)id)
                    return s;
            }
        }
    }
    for (s = 0; s < 30; s++) {
        for (slot = 0; slot < 5; slot++) {
            if (g_squad_records[s].members[slot] == (u8)id)
                return s;
        }
    }
    return -1;
}

static s32 read_squad_unity(int id) {
    int s = find_member_squad(id);
    if (s < 0)
        return -1;
    if (CONTEXT == 0 && g_army_org_workspace != 0)
        return ARMY_ORG_WORKSPACE->squads[s].field_1F;
    return g_squad_records[s].field_0C;
}

static void write_squad_unity(int id, int unity) {
    int s, slot;
    u8 clamped = (u8)clamp(unity, 100);
    if (CONTEXT == 0 && g_army_org_workspace != 0) {
        ArmyOrgWorkspace *ws = ARMY_ORG_WORKSPACE;
        for (s = 0; s < 30; s++) {
            for (slot = 0; slot < 9; slot++) {
                if (ws->squads[s].members[slot] == (u8)id) {
                    ws->squads[s].field_1F = clamped;
                    break;
                }
            }
        }
    }
    for (s = 0; s < 30; s++) {
        for (slot = 0; slot < 5; slot++) {
            if (g_squad_records[s].members[slot] == (u8)id) {
                g_squad_records[s].field_0C = clamped;
                break;
            }
        }
    }
}

static void lc_unequip_item(u16 item_id) {
    s32 idx;
    if (!item_id)
        return;
    idx = lc_svc_find_equip_index((s32)item_id);
    if (idx < 0 || idx >= LC_EQUIP_INV_CAPACITY)
        return;
    if (g_equipment_inventory[idx].equipped_count > 0)
        g_equipment_inventory[idx].equipped_count--;
    if (!lc_svc_equip_get_rank(item_id) && g_equipment_inventory[idx].total_count > 0)
        g_equipment_inventory[idx].total_count--;
    if (g_equipment_inventory[idx].total_count == 0)
        g_equipment_inventory[idx].equipment_id = 0;
}

static void lc_add_equip_item(u16 item_id) {
    s32 idx, i;
    if (!item_id)
        return;
    idx = lc_svc_find_equip_index((s32)item_id);
    if (idx >= 0 && idx < LC_EQUIP_INV_CAPACITY) {
        if (g_equipment_inventory[idx].total_count < 99)
            g_equipment_inventory[idx].total_count++;
        if (g_equipment_inventory[idx].equipped_count < 99)
            g_equipment_inventory[idx].equipped_count++;
        return;
    }
    for (i = 0; i < LC_EQUIP_INV_CAPACITY; i++) {
        if (g_equipment_inventory[i].equipment_id == 0) {
            g_equipment_inventory[i].equipment_id = item_id;
            g_equipment_inventory[i].total_count = 1;
            g_equipment_inventory[i].equipped_count = 1;
            return;
        }
    }
}

static int item_inventory_can_grant(u16 item_id) {
    int i;
    if (item_id == 0 || item_id >= LC_CONSUMABLE_COUNT)
        return 0;
    for (i = 0; i < LC_BAG_CAPACITY; i++) {
        if (g_item_inventory[i].id == item_id)
            return g_item_inventory[i].count < 99;
    }
    for (i = 0; i < LC_BAG_CAPACITY; i++) {
        if (g_item_inventory[i].id == 0)
            return 1;
    }
    return 0;
}

static void item_inventory_grant(u16 item_id, int qty) {
    int i, cur;
    if (item_id == 0 || item_id >= LC_CONSUMABLE_COUNT || qty <= 0)
        return;
    for (i = 0; i < LC_BAG_CAPACITY; i++) {
        if (g_item_inventory[i].id == item_id) {
            cur = (int)g_item_inventory[i].count + qty;
            g_item_inventory[i].count = (u8)(cur > 99 ? 99 : cur);
            return;
        }
    }
    for (i = 0; i < LC_BAG_CAPACITY; i++) {
        if (g_item_inventory[i].id == 0) {
            g_item_inventory[i].id = item_id;
            g_item_inventory[i].assigned = 0;
            g_item_inventory[i].count = (u8)(qty > 99 ? 99 : qty);
            return;
        }
    }
}

static int supports_soldier(int op) {
    return op == 1 || op == 3 || op == 15 || op == 16 ||
           (op >= 25 && op <= 32);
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

static int predicate(int op, int value, int id, int context, int allow_rng) {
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
    case 14:
        return allow_rng ? ((u32)rand() % 100U < (u32)value) : (value > 0);
    case 15:
        return id < 100 && c->level >= value;
    case 16:
        return id < 100 && c->element == value;
    case 17:
        return id < 100 && (value ? c->gender != 0 : c->gender == 0);
    case 18:
        return id < 100 && (c->status_flags & CHARACTER_STATUS_SQUAD_LEADER) != 0;
    case 19:
        return id < 100 && c->secondary_class_id >= CLASS_ID_UNDEAD_FIRST &&
               c->secondary_class_id < CLASS_ID_UNDEAD_END;
    case 20:
        return story_flag_read(value);
    case 21:
        return (int)g_chaos_frame >= value;
    case 22:
        return (u32)(g_stage_clock_hour.hours - 6U) >= 12U;
    }
    return 0;
}

/* Preview only a deterministic heal. Walks forward-only deterministic IF wrappers
 * without calling RNG or preparing a plan. */
int lc_fixed_heal(int item, int id) {
    const u8 *code;
    const u8 *n;
    int pc = 0, steps = 0, op, lo, hi, amount = -1, heals = 0, val;
    if (!lc_tree_has(item) || id <= 0 || id >= 220)
        return -1;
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
            if (op - 128 == 14)
                return -1; /* Random chance cannot be deterministically previewed. */
            val = predicate(op - 128, *(const u16 *)(n + 2), id, CONTEXT, 0);
            if (n[1])
                val = !val;
            pc = val ? pc + 1 : *(const u16 *)(n + 4);
            continue;
        }
        lo = *(const s16 *)(n + 2);
        hi = *(const s16 *)(n + 4);
        pc++;
        if (op == 1) {
            if (lo != hi || lo <= 0)
                return -1;
            heals++;
            if (heals > 1)
                return -1;
            amount = n[1] ? maximum(id) * lo / 100 : lo;
        } else if (op == 15) {
            heals++;
            if (heals > 1)
                return -1;
            amount = limit(id) - hp(id);
            if (amount < 0)
                amount = 0;
        } else if (op == 16) {
            return -1;
        }
    }
    return heals == 1 ? amount : -1;
}

/* Stat effects share the same bounds for eligibility, the result number and application. */
static s32 stat_change(int op, int amount, CharacterRecord *c) {
    s32 before, minimum = op == 6 ? 1 : 0, maximum_val = op >= 13 ? 100 : 999;
    if (op == 6)
        before = c->max_hp;
    else if (op <= 12)
        before = *item_stat(c, op - 7);
    else if (op == 13)
        before = c->alignment;
    else
        before = c->luck;
    return minimum + clamp(before + amount - minimum, maximum_val - minimum) - before;
}

static int possible(int op, int lo, int hi, int id, int flags) {
    CharacterRecord *c = id < 100 ? &g_player_character_records[id].record : 0;
    int i;
    if (op == 1) {
        if (hp(id) == 0)
            return 0;
        if (hi > 0 && hp(id) < limit(id) && (flags ? maximum(id) * hi / 100 : hi) > 0)
            return 1;
        if (lo < 0 && hp(id) > 1)
            return 1;
        return 0;
    }
    if (op == 3)
        return (status(id) & 4) != 0;
    if (op == 15)
        return hp(id) > 0 && (hp(id) < limit(id) || (status(id) & 4) != 0 || (id < 100 && c->fatigue > 0));
    if (op == 16)
        return hp(id) > 1 && hi > 0;
    if (op == 25)
        return (hi > 0 && g_player_goth < 9999999U) || (lo < 0 && g_player_goth > 0U);
    if (op == 26)
        return (hi > 0 && g_chaos_frame < 100) || (lo < 0 && g_chaos_frame > 0);
    if (op == 27)
        return (lo >= 0 && lo < 256) || (LC_CUSTOM_STORY_FLAGS_ADDR != 0U && lo >= 256 && lo < 768);
    if (op == 28)
        return item_inventory_can_grant((u16)lo);
    if (op == 29)
        return (hi > 0 && g_player_soldier_pool.total_count < 200 && g_player_soldier_pool.reserve_count < 200) ||
               (lo < 0 && g_player_soldier_pool.reserve_count > 0);
    if (op == 30)
        return id >= 100 && hp(id) > 0 && hp(id) < g_player_soldier_pool.max_hp;
    if (op == 31) {
        s32 u = read_squad_unity(id);
        return u >= 0 && ((hi > 0 && u < 100) || (lo < 0 && u > 0));
    }
    if (op == 32)
        return 1;
    if (id >= 100)
        return 0;
    if (op == 2)
        return (hi > 0 && c->fatigue > 0) || (lo < 0 && c->fatigue < 100);
    if (op == 4)
        return hp(id) == 0;
    if (op == 5)
        return c->level < 99;
    if (op == 17)
        return c->fatigue < 100 && hi > 0;
    if (op == 18)
        return c->level < 99 && hi > 0;
    if (op == 19)
        return c->level > 1 && hi > 0;
    if (op == 20)
        return lo >= 0 && lo <= 6 && c->element != (u8)lo;
    if (op == 21)
        return lo >= 1 && lo <= 255 && c->secondary_class_id != (u8)lo;
    if (op == 22) {
        for (i = 0; i < 6; i++) {
            s32 v = *item_stat(c, i);
            if ((hi > 0 && v < 999) || (lo < 0 && v > 0))
                return 1;
        }
        return 0;
    }
    if (op == 23)
        return c->alignment != (u8)clamp(lo, 100);
    if (op == 24)
        return c->luck != (u8)clamp(lo, 100);
    return stat_change(op, lo, c) != 0 || stat_change(op, hi, c) != 0;
}

static int tree_can_apply(const u8 *code, int pc, int id, int context, int depth) {
    int steps = 0;
    if (depth > 10)
        return 0;
    while (steps++ < 140) {
        const u8 *n = code + pc * 16;
        int op = n[0];
        if (!op)
            return 0;
        if (op == 127) {
            pc = *(const u16 *)(n + 4);
            continue;
        }
        if (op >= 128) {
            int pred = op - 128;
            int val = *(const u16 *)(n + 2);
            int false_pc = *(const u16 *)(n + 4);
            if (pred == 14) {
                int inv = n[1] != 0;
                int can_then = inv ? (val < 100) : (val > 0);
                int can_else = inv ? (val > 0) : (val < 100);
                if (can_then && tree_can_apply(code, pc + 1, id, context, depth + 1))
                    return 1;
                if (can_else && tree_can_apply(code, false_pc, id, context, depth + 1))
                    return 1;
                return 0;
            }
            val = predicate(pred, val, id, context, 0);
            if (n[1])
                val = !val;
            pc = val ? pc + 1 : false_pc;
            continue;
        }
        if (possible(op, *(const s16 *)(n + 2), *(const s16 *)(n + 4), id, n[1]))
            return 1;
        pc++;
    }
    return 0;
}

/* Conditions are checked against the activation state; actions apply in order. */
int lc_tree_prepare(int item, int id, int context, int query) {
    const u8 *code;
    const u8 *n;
    int pc = 0, steps = 0, count = 0, op, lo, hi, value, first = 0, shown = 0;
    int squad_mode;
    PlanSlot *plan;
    int slot;
    if (id <= 0 || id >= 220 || !lc_tree_has(item))
        return 0;
    code = (const u8 *)lc_tree_index[item];
    if (!query)
        return tree_can_apply(code, 0, id, context, 0);
    squad_mode = (lc_svc_item_get_target_mode(item) != 1);
    if (!squad_mode || BATCH_STATE != 1 || BATCH_ITEM != (u32)item) {
        lc_tree_begin();
        BATCH_STATE = 1;
        BATCH_ITEM = (u32)item;
    }
    plan = find_plan(item, id);
    if (!plan) {
        for (slot = 0; slot < 16 && PLANS[slot].valid; slot++) {}
        if (slot == 16)
            return 0;
        plan = &PLANS[slot];
    }
    plan->char_id = id;
    plan->item = item;
    plan->count = 0;
    plan->valid = 1;
    while (steps++ < 140) {
        int node_pc = pc;
        n = code + pc * 16;
        op = n[0];
        if (!op)
            break;
        if (op == 127) {
            pc = *(const u16 *)(n + 4);
            continue;
        }
        if (op >= 128) {
            value = predicate(op - 128, *(const u16 *)(n + 2), id, context, 1);
            if (n[1])
                value = !value;
            pc = value ? pc + 1 : *(const u16 *)(n + 4);
            continue;
        }
        lo = *(const s16 *)(n + 2);
        hi = *(const s16 *)(n + 4);
        pc++;
        if (id >= 100 && !supports_soldier(op))
            continue;
        if (squad_mode && is_squad_once_op(op) && mask_test_and_set(BATCH_PREP_MASK, node_pc))
            continue;
        if (count >= 16) {
            plan->valid = 0;
            return 0;
        }
        value = lo;
        if (hi != lo)
            value = lo + (int)((u32)rand() % (u32)(hi - lo + 1));
        if (op == 5 && lo == hi)
            rand(); /* Retail level-up preparation advances RNG. */
        plan->steps[count].op = (u8)op;
        plan->steps[count].flags = n[1];
        plan->steps[count].step_pc = (u8)node_pc;
        plan->steps[count].pad = 0;
        plan->steps[count].amount = value;
        if (!shown && possible(op, lo, hi, id, n[1])) {
            first = value;
            shown = 1;
            if ((op == 1 || op == 4 || op == 16) && n[1])
                first = maximum(id) * value / 100;
            if (op == 1) {
                if (first >= 0)
                    first = clamp(first, limit(id) - hp(id));
                else
                    first = -clamp(-first, hp(id) > 1 ? hp(id) - 1 : 0);
            } else if (op == 2) {
                if (first >= 0)
                    first = clamp(first, g_player_character_records[id].record.fatigue);
                else
                    first = -clamp(-first, 100 - g_player_character_records[id].record.fatigue);
            } else if (op == 3 || op == 20 || op == 21 || op == 27 || op == 28 || op == 32) {
                first = 0;
            } else if (op == 4) {
                first = clamp(first, maximum(id));
                if (first < 1)
                    first = 1;
            } else if (op == 5) {
                first = clamp(first, 99 - g_player_character_records[id].record.level);
            } else if (op == 15) {
                first = limit(id) - hp(id);
                if (first < 0)
                    first = 0;
            } else if (op == 16) {
                first = -clamp(first, hp(id) > 1 ? hp(id) - 1 : 0);
            } else if (op == 17) {
                first = clamp(first, 100 - g_player_character_records[id].record.fatigue);
            } else if (op == 18) {
                first = value;
            } else if (op == 19) {
                first = -clamp(value, g_player_character_records[id].record.level - 1);
            } else if (op == 22) {
                first = value;
            } else if (op == 23) {
                first = clamp(value, 100) - (int)g_player_character_records[id].record.alignment;
            } else if (op == 24) {
                first = clamp(value, 100) - (int)g_player_character_records[id].record.luck;
            } else if (op == 25 || op == 26 || op == 29 || op == 31) {
                first = value;
            } else if (op == 30) {
                first = g_player_soldier_pool.max_hp - hp(id);
                if (first < 0)
                    first = 0;
            } else {
                first = stat_change(op, value, &g_player_character_records[id].record);
            }
        }
        count++;
    }
    plan->count = (u8)count;
    return first;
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
        if (s->flags)
            n = maximum(id) * n / 100;
        if (n < 0)
            value = clamp_range(hp(id) + n, 1, limit(id));
        else
            value = clamp(hp(id) + n, limit(id));
        if (id < 100)
            c->hp = (u16)value;
        else
            g_player_soldier_pool.hp[id - 100] = (u16)value;
        return;
    }
    if (op == 3) {
        if (id < 100)
            c->status_flags &= ~4;
        else
            g_player_soldier_pool.status_flags[id - 100] &= ~4;
        return;
    }
    if (op == 15) {
        if (hp(id) == 0)
            return;
        if (id < 100) {
            c->hp = c->max_hp;
            c->fatigue = 0;
            c->status_flags &= ~4;
        } else {
            g_player_soldier_pool.hp[id - 100] = (u16)limit(id);
            g_player_soldier_pool.status_flags[id - 100] &= ~4;
        }
        return;
    }
    if (op == 16) {
        if (hp(id) <= 1)
            return;
        if (s->flags)
            n = maximum(id) * n / 100;
        value = clamp_range(hp(id) - n, 1, limit(id));
        if (id < 100)
            c->hp = (u16)value;
        else
            g_player_soldier_pool.hp[id - 100] = (u16)value;
        return;
    }
    if (op == 25) {
        s32 next_goth = (s32)g_player_goth + n;
        if (next_goth < 0)
            next_goth = 0;
        if (next_goth > 9999999)
            next_goth = 9999999;
        g_player_goth = (u32)next_goth;
        return;
    }
    if (op == 26) {
        g_chaos_frame = (u8)clamp((s32)g_chaos_frame + n, 100);
        return;
    }
    if (op == 27) {
        story_flag_write(n, s->flags != 0);
        return;
    }
    if (op == 28) {
        item_inventory_grant((u16)n, s->flags ? (int)s->flags : 1);
        return;
    }
    if (op == 29) {
        if (n > 0) {
            s32 room_t = 200 - (s32)g_player_soldier_pool.total_count;
            s32 room_r = 200 - (s32)g_player_soldier_pool.reserve_count;
            s32 room = room_t < room_r ? room_t : room_r;
            s32 add = n < room ? n : room;
            if (add > 0) {
                g_player_soldier_pool.total_count += (u8)add;
                g_player_soldier_pool.reserve_count += (u8)add;
            }
        } else if (n < 0) {
            s32 sub = -n;
            if (sub > (s32)g_player_soldier_pool.reserve_count)
                sub = (s32)g_player_soldier_pool.reserve_count;
            if (sub > (s32)g_player_soldier_pool.total_count)
                sub = (s32)g_player_soldier_pool.total_count;
            g_player_soldier_pool.reserve_count -= (u8)sub;
            g_player_soldier_pool.total_count -= (u8)sub;
        }
        return;
    }
    if (op == 30) {
        if (id >= 100 && hp(id) > 0 && hp(id) < g_player_soldier_pool.max_hp) {
            s32 shortfall = 3 - lc_svc_func_00040ff4(0, id);
            g_player_soldier_pool.hp[id - 100] = g_player_soldier_pool.max_hp;
            if (shortfall > 0) {
                s32 tot = (s32)g_player_soldier_pool.total_count + shortfall;
                g_player_soldier_pool.total_count = (u8)(tot > 200 ? 200 : tot);
            }
        }
        return;
    }
    if (op == 31) {
        s32 u = read_squad_unity(id);
        if (u >= 0)
            write_squad_unity(id, u + n);
        return;
    }
    if (op == 32) {
        if (s->flags) {
            g_stage_clock_hour.hours = (u16)(((u32)g_stage_clock_hour.hours + (u32)clamp(n, 23)) % 24U);
        } else {
            g_stage_clock_hour.hours = (u16)(clamp(n, 23));
            g_stage_clock_hour.minutes = 0;
            g_stage_clock_hour.seconds = 0;
        }
        return;
    }
    if (id >= 100)
        return;
    if (op == 2) {
        c->fatigue = (u8)clamp((s32)c->fatigue - n, 100);
        return;
    }
    if (op == 4) {
        if (c->hp == 0) {
            value = s->flags ? c->max_hp * n / 100 : n;
            if (value < 1)
                value = 1;
            c->hp = (u16)clamp(value, c->max_hp);
            c->status_flags &= ~4;
        }
        return;
    }
    if (op == 5) {
        for (i = 0; i < n && c->level < 99; i++)
            lc_svc_char_apply_level_up(c);
        return;
    }
    if (op == 17) {
        c->fatigue = (u8)clamp((s32)c->fatigue + n, 100);
        return;
    }
    if (op == 18) {
        s32 xp;
        if (c->level >= 99 || n <= 0)
            return;
        xp = (s32)g_player_character_records[id].experience + n;
        while (xp >= 100 && c->level < 99) {
            xp -= 100;
            lc_svc_char_apply_level_up(c);
        }
        g_player_character_records[id].experience = (u8)(c->level >= 99 ? 0 : xp);
        return;
    }
    if (op == 19) {
        for (i = 0; i < n && c->level > 1; i++) {
            CharacterClassRecord *cls = &g_class_records[c->secondary_class_id];
            c->level--;
            c->max_hp = (u16)clamp_range((s32)c->max_hp - (s32)cls->max_hp_growth, 1, 999);
            if (c->hp > c->max_hp)
                c->hp = c->max_hp;
            c->strength = (u16)clamp_range((s32)c->strength - (s32)cls->strength_growth, 1, 999);
            c->vitality = (u16)clamp_range((s32)c->vitality - (s32)cls->vitality_growth, 1, 999);
            c->intelligence = (u16)clamp_range((s32)c->intelligence - (s32)cls->intelligence_growth, 1, 999);
            c->mentality = (u16)clamp_range((s32)c->mentality - (s32)cls->mentality_growth, 1, 999);
            c->agility = (u16)clamp_range((s32)c->agility - (s32)cls->agility_growth, 1, 999);
            c->dexterity = (u16)clamp_range((s32)c->dexterity - (s32)cls->dexterity_growth, 1, 999);
        }
        return;
    }
    if (op == 20) {
        c->element = (u8)clamp(n, 6);
        return;
    }
    if (op == 21) {
        u8 old_sec = c->secondary_class_id;
        u8 next_cls = (u8)clamp_range(n, 1, 254);
        CharacterClassRecord *old_rec = &g_class_records[old_sec];
        CharacterClassRecord *new_rec = &g_class_records[next_cls];
        if (old_sec == next_cls)
            return;
        lc_add_equip_item(new_rec->default_equipment_slot_0);
        lc_add_equip_item(new_rec->default_equipment_slot_1);
        lc_add_equip_item(new_rec->default_equipment_slot_2);
        lc_add_equip_item(new_rec->default_equipment_slot_3);
        lc_unequip_item(old_rec->default_equipment_slot_0);
        lc_unequip_item(old_rec->default_equipment_slot_1);
        lc_unequip_item(old_rec->default_equipment_slot_2);
        lc_unequip_item(old_rec->default_equipment_slot_3);
        lc_unequip_item(c->equipment_slot_0);
        lc_unequip_item(c->equipment_slot_1);
        lc_unequip_item(c->equipment_slot_2);
        lc_unequip_item(c->equipment_slot_3);
        c->equipment_slot_0 = 0;
        c->equipment_slot_1 = 0;
        c->equipment_slot_2 = 0;
        c->equipment_slot_3 = 0;
        if (c->primary_class_id == old_sec)
            c->primary_class_id = next_cls;
        c->secondary_class_id = next_cls;
        return;
    }
    if (op == 22) {
        for (i = 0; i < 6; i++) {
            u16 *st = item_stat(c, (unsigned)i);
            *st = (u16)clamp((s32)*st + n, 999);
        }
        return;
    }
    if (op == 23) {
        c->alignment = (u8)clamp(n, 100);
        return;
    }
    if (op == 24) {
        c->luck = (u8)clamp(n, 100);
        return;
    }
    n = stat_change(op, n, c);
    if (op == 6) {
        c->max_hp = (u16)(c->max_hp + n);
        if (c->hp > c->max_hp)
            c->hp = c->max_hp;
        return;
    }
    if (op <= 12) {
        *item_stat(c, (unsigned)(op - 7)) = (u16)(*item_stat(c, (unsigned)(op - 7)) + n);
        return;
    }
    if (op == 13)
        c->alignment = (u8)(c->alignment + n);
    else if (op == 14)
        c->luck = (u8)(c->luck + n);
}

s32 lc_tree_effect(u8 apply, s32 value, u16 item, u8 id) {
    PlanSlot *p;
    int i, squad_mode;
    if (!lc_tree_has(item))
#ifdef LC_TREE_WAVE_A
        return 0;
#else
        return lc_base_effect(apply, value, item, id);
#endif
    if (id == 0 || id >= 220)
        return 0;
    if (!apply)
        return lc_tree_prepare(item, id, CONTEXT, 1);
    p = find_plan(item, id);
    if (!p)
        return 0;
    p->valid = 0;
    squad_mode = (lc_svc_item_get_target_mode(item) != 1);
    if (BATCH_ITEM == (u32)item)
        BATCH_STATE = 2;
    for (i = 0; i < p->count; i++) {
        if (squad_mode && is_squad_once_op(p->steps[i].op) &&
            mask_test_and_set(BATCH_DONE_MASK, (int)p->steps[i].step_pc))
            continue;
        apply_step(id, &p->steps[i]);
    }
    return value;
}
