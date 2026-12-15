/*
 * Battle action targets, protection checks and combined attacks.
 *
 * battle_build_action_target_packet copies the rule bytes from g_battle_action_table,
 * updates the acting BattleRosterRecord's target word and builds a
 * BattleDispatchDescriptor. Its ten parallel entries carry IDs, power selectors and
 * hit inputs. battle_evaluate_combined_attack_amounts fills in amounts and accuracy
 * for the caller to resolve.
 *
 * Tune the base luck threshold of 5 in battle_actor_roll_luck_advantage. Keep the two
 * protection masks in sync when changing an immunity. D_801F6A78 holds five class
 * change rules. For area attacks, edit the 4, 2 and 3 point weights in
 * battle_choose_best_pattern_target separately from the offsets and six draws in
 * battle_expand_target_pattern. The latter also chooses which power formula each
 * target gets.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_position_lookup.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_types.h"
#include "game/character_equipment_preview.h"
#include "game/class_comparison.h"
#include "game/equipment_data.h"
#include "game/loader_scene.h"

/* === Local record and table layouts === */

typedef struct BattleObj {
    u8 unk00[0x18];
    s32 unk18;
    u8 unk1C[0x28];
    s32 unk44;
} BattleObj;

/*
 * Each row matches a secondary class and trigger kind, then tests minimum STR and VIT
 * for the destination class.
 */
typedef struct {
    u8 cls;
    u8 to;
    u8 str;
    u8 vit;
    u8 kind;
} ClassChange22;

/*
 * In this view of a roster slot, unk48 is the primary class word and cls is the
 * secondary class word.
 */
typedef struct BattleUnit {
    struct BattleObj *obj;
    u8 unk04[0x1C];
    u16 hp;
    u16 maxHp;
    u16 str;
    u16 vit;
    u8 unk28[6];
    u16 dex;
    u8 unk30;
    u8 unk31[2];
    u8 unk33;
    u8 unk34[2];
    u16 items[4];
    u8 unk3E;
    u8 unk3F;
    u32 flags;
    u8 unk44[4];
    s32 unk48;
    s32 cls;
    s32 unk50;
    s32 lane;
    s32 unk58;
    u8 unk5C[0xC];
    s32 target;
    s32 actsUsed;
    s32 actsMax;
    u8 unk74[4];
    u8 actionKind;
    u8 unk79[3];
    s32 attack;
    s32 unk80;
    u8 unk84[0x10];
    s32 unk94;
    u8 unk98[0x60];
} BattleUnit;

typedef struct FormationOffset {
    int column;
    int row;
} FormationOffset;

typedef struct FormationSearch {
    int column;
    int row;
    BattleRosterRecord *pattern9_actors[10];
    BattleRosterRecord *pattern10_actors[10];
} FormationSearch;

/*
 * Copy bytes +0x02 through +0x09 of a 16 byte action. Packet header byte 8 is derived
 * later.
 */
typedef struct BattleActionEntry {
    u8 prefix[2];
    u8 header[8];
    u8 tail[6];
} BattleActionEntry;

/*
 * Combination bytes in order are input code, group, kind, selection mark and original
 * index. The sort operates on copies of these five byte records.
 */
typedef struct ResolutionRecord {
    u8 bytes[5];
} ResolutionRecord;

typedef int (*Comparator)(const void *, const void *);

extern u8 D_801936E0;
static u8 s_pad_801F6904[12] = { 0 };
s8 g_battle_terrain_movement_modifiers[7][27] = {
    { 0, 1, 1, 0, 0, -1, 0, 0, 0, 1, 1, 0, 0, -1, 0, 0, 0, 0, -2, -5, 0, 0, 0, 1, -1, -1, 0 },
    { 0, 1, 1, 0, -3, 0, -4, -4, -2, 1, 1, -2, -3, 0, -4, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0 },
    { 0, 1, 1, 0, -2, 2, -3, -4, -2, 1, 1, 1, -1, 2, -1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 0 },
    { 0, 1, 1, 0, 0, 1, -1, 2, -2, 1, 1, -1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0 },
    { 0, 1, 1, 0, -2, 2, -3, -3, -1, 1, 1, 2, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 0 },
    { 0, 1, 1, 0, -1, 1, 1, -2, 0, 1, 1, -1, -1, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};
s8 D_801F69D0[11][2] = {
    { 76, 5 }, { 51, 4 }, { 26, 3 }, { 6, 2 }, { 1, 1 },
    { 0, 0 }, { -5, -1 }, { -25, -2 }, { -50, -3 }, { -75, -4 },
    { -100, -5 },
};
s8 D_801F69E8[11][2] = {
    { -51, 5 }, { -26, 4 }, { -11, 3 }, { -4, 2 }, { -1, 1 },
    { 0, 0 }, { 2, -1 }, { 9, -2 }, { 24, -3 }, { 49, -4 },
    { 100, -5 },
};
s8 D_801F6A00[4] = { -1, 0, 1, 0 };
s8 D_801F6A04[7][2] = {
    { 51, 3 }, { 21, 2 }, { 6, 1 }, { -5, 0 },
    { -20, -1 }, { -50, -2 }, { -100, -3 },
};
s8 g_battle_element_affinity_table[5][5] = {
    { 0, 0, 0, 0, 0 },
    { 0, 4, 0, -4, 0 },
    { 0, 0, 4, 0, -4 },
    { 0, -4, 0, 4, 0 },
    { 0, 0, -4, 0, 4 },
};
s8 g_battle_attack_row_modifiers[6][3] = {
    { 5, 0, -5 }, { -5, 0, 5 }, { 5, 0, -5 },
    { -5, 0, 5 }, { -5, 0, 5 }, { 5, 0, -5 },
};
s8 D_801F6A44[7][7] = {
    { 0, 0, 0, 0, 0, 0, 0 },
    { 0, 2, 0, -2, 0, 0, 0 },
    { 0, 0, 2, 0, -2, 0, 0 },
    { 0, -2, 0, 2, 0, 0, 0 },
    { 0, 0, -2, 0, 2, 0, 0 },
    { 0, 0, 0, 0, 0, 2, -2 },
    { 0, 0, 0, 0, 0, -2, 2 },
};

static ClassChange22 D_801F6A78[] = {
    { 78, 79, 104, 129, 0 },
    { 79, 80, 144, 185, 1 },
    { 45, 47, 0, 0, 2 },
    { 46, 47, 0, 0, 2 },
    { 47, 48, 0, 0, 1 },
};
static FormationOffset D_801F6A94[] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
static FormationOffset D_801F6ABC[] = { { 0, 0 }, { -1, 0 }, { 0, -1 }, { -1, -1 } };
static FormationOffset D_801F6ADC[] = {
    { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
    { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 },
};
static u8 D_801F6B24[8] = { 4, 8, 8, 8, 8, 0, 0, 0 };
static u8 D_801F6B2C[8] = { 6, 3, 3, 3, 3, 0, 0, 0 };
static u8 D_801F6B34[8] = { 0, 9, 9, 9, 9, 0, 0, 0 };
static u8 D_801F6B3C[4] = { 0, 0, 0, 0 };
static u8 D_801F6B40[12] = { 4, 2, 2, 2, 2, 7, 7, 7, 7, 0, 0, 0 };
static u8 D_801F6B4C[12] = { 6, 5, 5, 5, 5, 3, 3, 3, 3, 0, 0, 0 };

/* Each list of candidate centers ends with 0xFF. */
static u8 s_centers_801F6B58[4] = { 0x34, 0xFF, 0x00, 0x00 };
static u8 s_centers_801F6B5C[4] = { 0x34, 0x15, 0x35, 0xFF };
static u8 s_centers_801F6B60[4] = { 0x35, 0xFF, 0x00, 0x00 };
static u8 s_centers_801F6B64[4] = { 0x34, 0x17, 0x38, 0xFF };
static u8 s_centers_801F6B68[8] = { 0x34, 0x35, 0x18, 0x38, 0x39, 0xFF, 0x00, 0x00 };
static u8 s_centers_801F6B70[4] = { 0x35, 0x19, 0x39, 0xFF };
static u8 s_centers_801F6B74[4] = { 0x38, 0xFF, 0x00, 0x00 };
static u8 s_centers_801F6B78[4] = { 0x38, 0x1B, 0x39, 0xFF };
static u8 s_centers_801F6B7C[4] = { 0x39, 0xFF, 0x00, 0x00 };
static const u8 *const D_801F6B80[9] = {
    s_centers_801F6B58, s_centers_801F6B5C, s_centers_801F6B60,
    s_centers_801F6B64, s_centers_801F6B68, s_centers_801F6B70,
    s_centers_801F6B74, s_centers_801F6B78, s_centers_801F6B7C,
};
static const u8 s_centers_801F6BA4[4] = { 0x4C, 0xFF, 0x00, 0x00 };
static const u8 s_centers_801F6BA8[4] = { 0x4C, 0x27, 0x4D, 0xFF };
static const u8 s_centers_801F6BAC[4] = { 0x4D, 0xFF, 0x00, 0x00 };
static const u8 s_centers_801F6BB0[4] = { 0x4C, 0x29, 0x50, 0xFF };
static const u8 s_centers_801F6BB4[8] = { 0x4C, 0x4D, 0x2A, 0x50, 0x51, 0xFF, 0x00, 0x00 };
static const u8 s_centers_801F6BBC[4] = { 0x4D, 0x2B, 0x51, 0xFF };
static const u8 s_centers_801F6BC0[4] = { 0x50, 0xFF, 0x00, 0x00 };
static const u8 s_centers_801F6BC4[4] = { 0x50, 0x2D, 0x51, 0xFF };
static const u8 s_centers_801F6BC8[4] = { 0x51, 0xFF, 0x00, 0x00 };
static const u8 *const D_801F6BCC[9] = {
    s_centers_801F6BA4, s_centers_801F6BA8, s_centers_801F6BAC,
    s_centers_801F6BB0, s_centers_801F6BB4, s_centers_801F6BBC,
    s_centers_801F6BC0, s_centers_801F6BC4, s_centers_801F6BC8,
};

extern BattleActionEntry g_battle_action_table[];

int rand(void);
u16 battle_actor_find_weapon(void *record);
s32 equipment_get_inflict_flags(s32 equipment_id);
u8 equipment_get_protect_flags(s32 equipment_id);
s32 battle_class_has_status_immunity(s32 a, s32 cls, s32 flag);
s32 battle_get_clash_flag_08(void);
s32 battle_get_session_flags(void);
void *battle_roster_lookup_actor(unsigned int actor_index);
int battle_roster_find_actor_index(void *actor);
unsigned int func_00022e60(void);
int battle_attack_id_to_effect_id(u8 action);
int func_00201550(int action_value);
int battle_effect_id_is_32_to_35_or_103(int action_value);
int battle_roster_xor_side_zero_checks(u8 actor_index, u8 target_index);
BattleRosterRecord *battle_select_highest_threat_candidate(BattleRosterRecord *actor, BattleRosterRecord **candidates, int count, u8 mode);
int battle_compute_dexterity_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
void func_002101DC(void *base, int count, int size, Comparator compare);
int battle_compare_first_byte(const void *left, const void *right);
u8 battle_get_resolution_kind(int id);
int battle_lookup_combined_attack_kind_mask(u8 *keys, int count);
int battle_lookup_combined_attack_group_mask(u8 *keys, int count);
int battle_lookup_combined_attack_code_and_pattern(u8 *keys, int count, u8 *mode);
int battle_get_session_class_selector(void);

int battle_compare_combination_records_by_group(const void *left, const void *right);
int battle_compare_combination_records_by_kind(const void *left, const void *right);

/* === Luck and effect protection === */

/*
 * Roll for the source's luck advantage over target using only roster luck. The
 * threshold is 5 plus half the signed difference, truncated toward zero. Return zero
 * without drawing for a nonpositive threshold. Otherwise return whether a roll modulo
 * 100 falls below it, with no upper clamp. The critical hit path in turn resolution
 * doubles the computed amount on success.
 */
int battle_actor_roll_luck_advantage(BattleRosterRecord *source, BattleRosterRecord *target)
{
    int chance = (source->luck - target->luck) / 2 + 5;
    if (chance > 0) {
        return rand() % 100 < chance;
    }
    return 0;
}

/*
 * Return the source weapon's inflict bits after removing protections from the
 * target's equipment and both classes. A missing weapon starts with no bits. This
 * only computes the mask. The caller applies any resulting effects.
 */
s32 battle_compute_unblocked_weapon_inflict_mask(void *source, void *target)
{
    u8 infliction_mask;
    u8 protection_mask;
    u16 equipment_id = battle_actor_find_weapon(source);
    infliction_mask = 0;
    protection_mask = 0;
    if (equipment_id != 0) {
        infliction_mask = equipment_get_inflict_flags((u16)equipment_id);
    }
    /*
     * OR protect bytes from all four nonempty target slots. One matching item
     * suffices.
     */
    if (((BattleRosterRecord *)target)->equipment_slot_0 != 0) {
        protection_mask = equipment_get_protect_flags(((BattleRosterRecord *)target)->equipment_slot_0);
    }
    if (((BattleRosterRecord *)target)->equipment_slot_1 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)target)->equipment_slot_1);
    }
    if (((BattleRosterRecord *)target)->equipment_slot_2 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)target)->equipment_slot_2);
    }
    if (((BattleRosterRecord *)target)->equipment_slot_3 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)target)->equipment_slot_3);
    }
    /*
     * D_801CD19C tests either class. Selectors 4, 8, 2 and 0x10 set protection bits
     * 0x02, 0x04, 0x08 and 0x20 respectively.
     */
    if (battle_class_has_status_immunity(((BattleRosterRecord *)target)->primary_class_id.word, ((BattleRosterRecord *)target)->secondary_class_id.word, 4)) {
        protection_mask |= 2;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)target)->primary_class_id.word, ((BattleRosterRecord *)target)->secondary_class_id.word, 8)) {
        protection_mask |= 4;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)target)->primary_class_id.word, ((BattleRosterRecord *)target)->secondary_class_id.word, 2)) {
        protection_mask |= 8;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)target)->primary_class_id.word, ((BattleRosterRecord *)target)->secondary_class_id.word, 0x10)) {
        protection_mask |= 0x20;
    }
    infliction_mask &= ~protection_mask;
    return infliction_mask;
}

/*
 * Return 1 if effect passes the record's equipment and class protections, else 0. The
 * same mask as the weapon path is built here, but this test picks one bit per effect.
 * Unlisted effects pass.
 */
s32 battle_effect_passes_protection_check(s32 effect, void *record)
{
    u8 protection_mask = 0;
    s32 result;
    if (((BattleRosterRecord *)record)->equipment_slot_0 != 0) {
        protection_mask = equipment_get_protect_flags(((BattleRosterRecord *)record)->equipment_slot_0);
    }
    if (((BattleRosterRecord *)record)->equipment_slot_1 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)record)->equipment_slot_1);
    }
    if (((BattleRosterRecord *)record)->equipment_slot_2 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)record)->equipment_slot_2);
    }
    if (((BattleRosterRecord *)record)->equipment_slot_3 != 0) {
        protection_mask |= equipment_get_protect_flags(((BattleRosterRecord *)record)->equipment_slot_3);
    }
    /*
     * For selector 0x10, the class table tests bit 0x01 and this mask records the
     * result at 0x20.
     */
    if (battle_class_has_status_immunity(((BattleRosterRecord *)record)->primary_class_id.word, ((BattleRosterRecord *)record)->secondary_class_id.word, 4)) {
        protection_mask |= 2;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)record)->primary_class_id.word, ((BattleRosterRecord *)record)->secondary_class_id.word, 8)) {
        protection_mask |= 4;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)record)->primary_class_id.word, ((BattleRosterRecord *)record)->secondary_class_id.word, 2)) {
        protection_mask |= 8;
    }
    if (battle_class_has_status_immunity(((BattleRosterRecord *)record)->primary_class_id.word, ((BattleRosterRecord *)record)->secondary_class_id.word, 0x10)) {
        protection_mask |= 0x20;
    }
    /*
     * Effects 4, 3, 8 and 10 are blocked by 0x02, 0x08, 0x04 and 0x20 respectively.
     */
    switch ((u32)effect) {
        case 4:
            result = protection_mask & 2;
            break;
        case 3:
            result = protection_mask & 8;
            break;
        case 8:
            result = protection_mask & 4;
            break;
        case 10:
            result = protection_mask & 0x20;
            break;
        default:
            return 1;
    }
    if (result != 0) {
        result = 0;
    } else {
        result = 1;
    }
    return result;
}

/* === Triggered class changes === */

/*
 * Return the first qualifying destination class for actor and trigger kind, or zero.
 * The five rows use the current secondary class and unmodified STR and VIT. For side
 * zero, a failed inventory check ends the entire search. No item is reserved and the
 * actor's class stays unchanged here.
 */
s32 battle_find_triggered_class_change(BattleRosterRecord *actor, s32 kind)
{
    u32 change;
    u16 equipment[4];
    u16 slot;
    u16 inventory_index;
    /*
     * Clash flag 0x08, nonzero session flags or a nonzero D_801936E0 disable the
     * search.
     */
    if (battle_get_clash_flag_08() != 0) {
        return 0;
    }
    if (battle_get_session_flags() != 0) {
        return 0;
    }
    if (D_801936E0 != 0) {
        return 0;
    }
    for (change = 0; change < 5; change++) {
        if (D_801F6A78[change].cls != actor->secondary_class_id.word) {
            continue;
        }
        if (D_801F6A78[change].kind != kind) {
            continue;
        }
        /*
         * Equal stats meet the minimum. Gear bonuses are absent from these
         * comparisons.
         */
        if (D_801F6A78[change].str > actor->strength) {
            continue;
        }
        if (D_801F6A78[change].vit > actor->vitality) {
            continue;
        }
        if (battle_actor_is_side_zero(actor)) {
            /*
             * Use the destination ID for both class arguments when looking up
             * defaults.
             */
            equipment[0] = (u16)class_get_default_equipment_slot_0(D_801F6A78[change].to, D_801F6A78[change].to);
            equipment[1] = (u16)class_get_default_equipment_slot_1(D_801F6A78[change].to, D_801F6A78[change].to);
            equipment[2] = (u16)class_get_default_equipment_slot_2(D_801F6A78[change].to, D_801F6A78[change].to);
            equipment[3] = (u16)class_get_default_equipment_slot_3(D_801F6A78[change].to, D_801F6A78[change].to);
            for (slot = 0; slot < 4; slot++) {
                if (equipment[slot] == 0) {
                    continue;
                }
                /*
                 * Reject indices at or above 0x117 before testing either exemption.
                 * This includes the missing item index 0x1FF.
                 */
                inventory_index = (u16)inventory_find_equipment_index((u16)(equipment[slot]));
                if (inventory_index >= EQUIPMENT_INVENTORY_CHECK_LIMIT) {
                    return 0;
                }
                /*
                 * A match in any default slot of the old secondary class skips the
                 * spare copy test. The old ID also fills both class arguments.
                 */
                if (equipment[slot] == (u16)class_get_default_equipment_slot_0((u8)(actor->secondary_class_id.word), (u8)(actor->secondary_class_id.word))) {
                    continue;
                }
                if (equipment[slot] == (u16)class_get_default_equipment_slot_1((u8)(actor->secondary_class_id.word), (u8)(actor->secondary_class_id.word))) {
                    continue;
                }
                if (equipment[slot] == (u16)class_get_default_equipment_slot_2((u8)(actor->secondary_class_id.word), (u8)(actor->secondary_class_id.word))) {
                    continue;
                }
                if (equipment[slot] == (u16)class_get_default_equipment_slot_3((u8)(actor->secondary_class_id.word), (u8)(actor->secondary_class_id.word))) {
                    continue;
                }
                /* An item already equipped in any actual slot also qualifies. */
                if (equipment[slot] == actor->equipment_slot_0 || equipment[slot] == actor->equipment_slot_1 || equipment[slot] == actor->equipment_slot_2 ||
                    equipment[slot] == actor->equipment_slot_3) {
                    continue;
                }
                /*
                 * Each remaining ID needs total count above equipped count. Repeated
                 * IDs each see the same counts.
                 */
                if (g_equipment_inventory[inventory_index].total_count <= g_equipment_inventory[inventory_index].equipped_count) {
                    return 0;
                }
            }
        }
        return D_801F6A78[change].to;
    }
    return 0;
}

/* === Roster indices and formation coordinates === */

/*
 * Write the column and row for actor_index. IDs 0 to 19 require an occupied roster
 * slot. IDs 20 to 46 encode three columns and 47 to 86 encode four, with columns
 * varying fastest. IDs from 87 write -1 to both outputs. Callers must exclude
 * negative IDs.
 */
void battle_target_to_formation_pos(s32 actor_index, s32 *out_formation_column, s32 *out_formation_row)
{
    if (actor_index < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);
        *out_formation_column = actor->formation_column;
        *out_formation_row = actor->formation_row;
    } else if (actor_index < 47) {
        actor_index -= 20;
        *out_formation_column = actor_index % 3;
        *out_formation_row = actor_index / 3;
    } else if (actor_index < 87) {
        actor_index -= 47;
        *out_formation_column = actor_index % 4;
        *out_formation_row = actor_index / 4;
    } else {
        *out_formation_column = -1;
        *out_formation_row = -1;
    }
}

/* Return the address at p + 0x14 + 3 * i without reading the entry. */
u8 *func_00237E18(u8 *p, s32 i)
{
  s32 new_var;
  return (u8 *) ((i * 3) + (new_var = (s32) (p + 0x14)));
}

/*
 * Write the actor's position or decode a three column cell relative to ID 20 into
 * search. The caller limits the cell range.
 */
static inline void resolve_small_grid_position(int target, FormationSearch *search)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int column = actor->formation_column;
        int row = actor->formation_row;
        search->column = column;
        search->row = row;
    } else {
        search->column = (target - 20) % 3;
        search->row = (target - 20) / 3;
    }
}

/*
 * Write an actor position or decode a four column center relative to ID 47. Expansion
 * sends only IDs at least 47 here. IDs from 87 produce (-1, -1).
 */
static inline void resolve_large_grid_position(int target, FormationSearch *search)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int column = actor->formation_column;
        int row = actor->formation_row;
        search->column = column;
        search->row = row;
    } else if (target < 87) {
        search->column = (target - 47) % 4;
        search->row = (target - 47) / 4;
    } else {
        search->column = -1;
        search->row = -1;
    }
}

/* === Pattern expansion === */

/*
 * Append actor_id and its power selector to packet. A zero halfword requests average
 * accuracy during evaluation. The caller must leave room for the new entry.
 */
static inline void append_target(BattleDispatchDescriptor *packet, int actor_id, u8 weight_byte)
{
    packet->ids[packet->count] = actor_id;
    packet->bytes[packet->count] = weight_byte;
    packet->halfwords[packet->count] = 0;
    packet->count++;
}

/*
 * Expand pattern around a roster ID or encoded target, appending to the current
 * packet count. Negative targets and unhandled patterns add nothing. Offset loops
 * skip missing actors and flag 0. They test neither side nor flag 12. The ten entry
 * capacity is unchecked here.
 */
void battle_expand_target_pattern(BattleDispatchDescriptor *packet, int pattern, int target)
{
    FormationSearch search;
    BattleRosterRecord *actor;
    unsigned int i;

    if (target < 0) {
        return;
    }

    if (target < 20) {
        int column;
        int row;
        actor = battle_roster_lookup_actor(target);
        column = actor->formation_column;
        row = actor->formation_row;
        search.column = column;
        search.row = row;
    } else if (target < 47) {
        resolve_small_grid_position(target, &search);
    } else {
        resolve_large_grid_position(target, &search);
    }

    switch (pattern) {
    /*
     * Patterns 1 and 8 keep the original ID for an empty cell. Selector 0 uses the
     * first power, while selector 6 in pattern 8 uses the sum of all three.
     */
    case 1:
        actor = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(actor)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(actor);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 0;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    /*
     * Patterns 2 and 3 share five offsets. The original offset index selects a byte
     * even when earlier cells were empty.
     */
    case 2:
        for (i = 0; i < 5; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6A94[i].column,
                search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B24)[i]);
            }
        }
        break;
    case 3:
        for (i = 0; i < 5; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6A94[i].column,
                search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B2C)[i]);
            }
        }
        break;
    /* Patterns 5 and 6 visit the same nine offsets with separate selector tables. */
    case 5:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B40)[i]);
            }
        }
        break;
    case 6:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B4C)[i]);
            }
        }
        break;
    /* Pattern 11 uses selector 0 for every occupied cell in the nine offsets. */
    case 11:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), 0);
            }
        }
        break;
    case 8:
        actor = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(actor)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(actor);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 6;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    /*
     * Patterns 9 and 10 each make six draws with replacement. Both assume at least
     * one qualifying actor in the nine cells.
     */
    case 9: {
        int candidate_count = 0;
        int draw;
        int total_weight;

        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                search.pattern9_actors[candidate_count++] = actor;
            }
        }
        /*
         * The first occupied entry in table order gets 40 roll values. Each later
         * entry gets 15. Empty cells have already been removed.
         */
        total_weight = (candidate_count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % total_weight;

            if (roll < 40) {
                actor = search.pattern9_actors[0];
            } else {
                actor = search.pattern9_actors[1 + (roll - 40) / 15];
            }
            append_target(packet, battle_roster_find_actor_index(actor), 0);
        }
        break;
    }
    case 10: {
        int candidate_count = 0;
        int draw;
        int total_weight;

        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                search.pattern10_actors[candidate_count++] = actor;
            }
        }
        /*
         * This second draw loop has its own weights and repeat count. Selected
         * entries remain available on the next draw.
         */
        total_weight = (candidate_count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % total_weight;

            if (roll < 40) {
                actor = search.pattern10_actors[0];
            } else {
                actor = search.pattern10_actors[1 + (roll - 40) / 15];
            }
            append_target(packet, battle_roster_find_actor_index(actor), 0);
        }
        break;
    }
    case 4:
    case 7:
        /*
         * Patterns 4 and 7 use five offsets below ID 47 and four for larger centers.
         * Each shape has a separate power selector table.
         */
        if (target < 47) {
            for (i = 0; i < 5; i++) {
                actor = battle_roster_find_actor_at_position(
                    search.column + D_801F6A94[i].column,
                    search.row + D_801F6A94[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                    append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B34)[i]);
                }
            }
        } else {
            for (i = 0; i < 4; i++) {
                actor = battle_roster_find_actor_at_position(
                    search.column + D_801F6ABC[i].column,
                    search.row + D_801F6ABC[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                    append_target(packet, battle_roster_find_actor_index(actor), ((const u8 *)D_801F6B3C)[i]);
                }
            }
        }
        break;
    }
}

/* === Lane checks and center scoring === */

/*
 * Return zero when a present actor with flag 0 clear blocks this column toward the
 * front. Side zero checks toward row 6 and the other side toward row 2. Front rows
 * and unlisted rows pass.
 */
static s32 battle_actor_has_clear_front_lane(BattleRosterRecord *actor)
{
    if (battle_actor_is_side_zero(actor)) {
        if (actor->formation_row == 6) {
            return 1;
        }
        if (actor->formation_row == 7) {
            return battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 6)) != 0;
        }
        if (actor->formation_row == 8) {
            if (!battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 7))) {
                return 0;
            }
            return battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 6)) != 0;
        }
    } else {
        if (actor->formation_row == 2) {
            return 1;
        }
        if (actor->formation_row == 1) {
            return battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 2)) != 0;
        }
        if (actor->formation_row == 0) {
            if (!battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 1))) {
                return 0;
            }
            return battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column, 2)) != 0;
        }
    }
    return 1;
}

/*
 * Decode a candidate ID into column and row for scoring. Actor IDs require valid
 * slots. Grid IDs use bases 20 and 47, with (-1, -1) for IDs from 87.
 */
static inline void formation_position(int target, int *column, int *row)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int actor_column = actor->formation_column;
        int actor_row = actor->formation_row;
        *column = actor_column;
        *row = actor_row;
    } else if (target < 47) {
        target -= 20;
        *column = target % 3;
        *row = target / 3;
    } else if (target < 87) {
        target -= 47;
        *column = target % 4;
        *row = target / 4;
    } else {
        *column = -1;
        *row = -1;
    }
}

/* Encode the actor's current cell as 20 + 3 * row + column. */
static inline int formation_target(BattleRosterRecord *actor)
{
    int row_offset = actor->formation_row * 3;
    int column_base = actor->formation_column + 20;
    return row_offset + column_base;
}

/* Scoring also excludes flag 12. The later expansion can still include that actor. */
#define ELIGIBLE_ACTOR(a) ((a) && !battle_actor_is_absent_or_has_flag_0(a) && !battle_actor_has_flag_12(a))

/*
 * Return a pattern center for the target roster index. Only the low bytes of
 * pattern_value and action_value matter. The side argument picks a fixed center for
 * some patterns. Others use the actor's cell or the first highest positive score.
 * Return -1 for a negative input or no positive score in a searched list.
 */
int battle_choose_best_pattern_target(int target, int pattern_value, int side, int action_value)
{
    unsigned char pattern = pattern_value;
    unsigned char action = action_value;
    BattleRosterRecord *actor;
    const unsigned char *candidates;
    int position, column, row;
    int cross_weight, square_weight;
    unsigned int best_score;
    int i;
    int best_target;

    if (target < 0)
        return -1;
    actor = battle_roster_lookup_actor(target);
    /* Patterns 1 to 3 and 8 to 10 keep the actor's cell. */
    if ((unsigned char)(pattern - 1) < 2 || pattern == 3 ||
        (unsigned char)(pattern - 8) < 2 || pattern == 10)
        return formation_target(actor);
    /*
     * Patterns 5, 6, 11 and 12 use column 1 at row 1 for nonzero side or row 7 for
     * zero.
     */
    if ((unsigned char)(pattern - 5) < 2 || pattern == 11 || pattern == 12)
        return side ? 24 : 42;

    position = formation_target(actor);
    cross_weight = 1;
    /* Action 0x3A makes every square score zero. Crosses still score normally. */
    square_weight = action != 0x3A;
    /*
     * Position 38 starts the row 6 block. Each list is indexed relative to its own
     * base.
     */
    if (position < 38) {
        int index = position - 20;
        candidates = D_801F6B80[index];
    } else {
        int index = position - 38;
        candidates = D_801F6BCC[index];
    }
    best_score = 0;
    best_target = -1;
    /*
     * Only a strict improvement can replace the winner, so list order breaks positive
     * ties. Neither shape tests allegiance.
     */
    for (i = 0; candidates[i] != 0xFF; i++) {
        unsigned int score = 0;
        if (candidates[i] < 47) {
            /* Count 4 for the center and 2 per orthogonal neighbor, up to 12. */
            formation_position(candidates[i], &column, &row);
            actor = battle_roster_find_actor_at_position(column, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 4;
            actor = battle_roster_find_actor_at_position(column - 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column + 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column, row + 1);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            if (best_score < score) {
                best_score = score;
                best_target = candidates[i];
            }
        } else {
            /*
             * Count 3 per eligible corner at this column and row or one less on
             * either axis. A full square also scores 12 when enabled.
             */
            formation_position(candidates[i], &column, &row);
            actor = battle_roster_find_actor_at_position(column, row);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column - 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column - 1, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            if (best_score < score) {
                best_score = score;
                best_target = candidates[i];
            }
        }
    }
    return best_target;
}

/* === Action packet construction === */

/*
 * The signed word at roster offset +0x68 can hold -1, a roster index or a pattern
 * center.
 */
#define ACTOR_TARGET_INDEX(actor) (*(int *)(actor)->target_actor_index_bytes)

/*
 * Choose among count candidates using the actor's tactic. Tactic 2 takes the first
 * flag 9 actor if present. Otherwise tactics 0 through 3 use threat, passing the
 * effect mode to its flag checks. Unknown tactics return null.
 */
static inline BattleRosterRecord *choose_priority_target(BattleRosterRecord *actor,
                                                         BattleRosterRecord **candidates,
                                                         int count, u8 mode)
{
    int i;
    BattleRosterRecord **cursor;

    switch ((unsigned int)battle_actor_get_targeting_tactic(actor)) {
    case 0:
    case 1:
    case 3:
        return battle_select_highest_threat_candidate(actor, candidates, count, mode);
    found_priority:
        return *cursor;
    case 2:
        for (i = 0; i < count; i++) {
            cursor = &candidates[i];
            if (battle_actor_has_flag_9(*cursor)) {
                goto found_priority;
            }
        }
        return battle_select_highest_threat_candidate(actor, candidates, count, mode);
    }
    return 0;
}

/*
 * Write the actor's chosen roster index or -1. Start at rear row 0 for side zero or 8
 * for the other side. Packet modes 8, 10 and 4 use priority targeting. The rest use
 * the standard tactic selector.
 */
static inline void select_standard_target(BattleRosterRecord *actor, BattleDispatchDescriptor *packet)
{
    BattleRosterRecord *candidates[6];
    u8 mode = packet->header[1];
    BattleRosterRecord *chosen;

    /* The packet effect mode and the actor's targeting tactic are separate inputs. */
    if (mode == 8 || mode == 10 || mode == 4) {
        u8 selected_mode = packet->header[1];
        int count = battle_collect_column_target_candidates(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
        if (count != 0) {
            chosen = choose_priority_target(actor, candidates, count, selected_mode);
            goto assign_target;
        } else {
            ACTOR_TARGET_INDEX(actor) = -1;
        }
    } else {
        int count = battle_collect_column_target_candidates(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
        if (count != 0) {
            chosen = battle_select_candidate_by_targeting_mode(actor, candidates, count);
        assign_target:
            ACTOR_TARGET_INDEX(actor) = battle_roster_find_actor_index(chosen);
        } else {
            ACTOR_TARGET_INDEX(actor) = -1;
        }
    }
}

/*
 * Initialize packet, copy the eight action header bytes and reset the actor's target
 * to -1. Header byte 0 equal to zero stops here. Otherwise store the pattern in
 * header byte 8 and either fill entries directly or choose a center and expand it.
 * Some selections draw random numbers.
 */
void battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor)
{
    u8 action_value;
    u8 pattern;

    bzero(packet, sizeof(*packet));
    packet->header[0] = g_battle_action_table[action].header[0];
    packet->header[1] = g_battle_action_table[action].header[1];
    packet->header[2] = g_battle_action_table[action].header[2];
    packet->header[3] = g_battle_action_table[action].header[3];
    packet->header[4] = g_battle_action_table[action].header[4];
    packet->header[5] = g_battle_action_table[action].header[5];
    packet->header[6] = g_battle_action_table[action].header[6];
    packet->header[7] = g_battle_action_table[action].header[7];
    ACTOR_TARGET_INDEX(actor) = -1;
    if (packet->header[0] == 0) {
        return;
    }

    /*
     * Convert action to an effect ID. For category 3, the low nibble of the effect
     * record's second byte supplies the pattern.
     */
    action_value = battle_attack_id_to_effect_id(action);
    if ((u8)attack_get_category(action) == 3) {
        pattern = func_00201550(action_value);
    } else {
        /*
         * Header values 2 through 6 map to patterns 6, 2, 12, 10 and 5. Other nonzero
         * values use 1.
         */
        switch (packet->header[0]) {
        case 2:
            pattern = 6;
            break;
        case 3:
            pattern = 2;
            break;
        case 4:
            pattern = 12;
            break;
        case 5:
            pattern = 10;
            break;
        case 6:
            pattern = 5;
            break;
        case 1:
        case 7:
        case 8:
        case 9:
        case 10:
        default:
            pattern = 1;
            break;
        }
    }
    packet->header[8] = pattern;

    /*
     * Pattern 14 takes the first present actor on this side in roster order,
     * including the acting unit. Keep its roster ID without converting to a cell.
     */
    if (pattern == 14) {
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            if (!battle_actor_is_absent_or_has_flag_0(candidate) &&
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(candidate)) {
                ACTOR_TARGET_INDEX(actor) = i;
                packet->count = 1;
                packet->ids[0] = i;
                ((u8 *)packet->values)[0] = 0;
                return;
            }
        }
        return;
    }

    /*
     * Pattern 12 writes opponents directly and leaves the actor's target word at -1.
     * Only opponents in the actor's column need a clear front lane.
     */
    if (pattern == 12) {
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            if (battle_actor_is_absent_or_has_flag_0(candidate) ||
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(candidate)) {
                continue;
            }
            if (actor->formation_column == candidate->formation_column && !battle_actor_has_clear_front_lane(candidate)) {
                continue;
            }
            packet->ids[packet->count] = i;
            /*
             * Equipment category 14 or 15 selects halfword 1. Other opponents get 2.
             * Evaluation converts these to hit numerators 0 and 100.
             */
            if (battle_actor_has_equipment_category_14_or_15(candidate)) {
                packet->halfwords[packet->count] = 1;
            } else {
                packet->halfwords[packet->count] = 2;
            }
            packet->count++;
        }
        return;
    }

    /*
     * Effect IDs 32 through 35 and 103 seek the highest recoverable HP fraction. The
     * actor can qualify for its own search.
     */
    if (battle_effect_id_is_32_to_35_or_103(action_value)) {
        int actor_index = battle_roster_find_actor_index(actor);
        int best_score = -1;
        int best_index = -1;
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            int score;

            /*
             * The XOR of the two side checks rejects opponents. Also skip flags 0 and
             * 12 and secondary classes 45 through 48.
             */
            if (!candidate || battle_actor_is_absent_or_has_flag_0(candidate) ||
                battle_actor_has_flag_12(candidate) || battle_roster_xor_side_zero_checks(actor_index, i) ||
                battle_actor_secondary_class_is_45_to_48(candidate)) {
                continue;
            }
            /*
             * Limit a proposed gain of 999, then divide by HP after that gain. This
             * integer percentage assumes a nonzero sum. Class 1 uses its current
             * group capacity.
             */
            score = battle_actor_limit_hp_gain(candidate, 999);
            score = score * 100 / (candidate->hp + score);
            /*
             * On a tie a low bit of 1 lowers the saved score so the new index wins.
             */
            if (best_score == score) {
                best_score -= rand() & 1;
            }
            if (best_score < score) {
                best_score = score;
                best_index = i;
            }
        }
        ACTOR_TARGET_INDEX(actor) = best_index;
        /*
         * Invert the side argument for this same side search. Patterns 5 and 6 on the
         * ordinary path go straight to the opposite fixed center.
         */
        ACTOR_TARGET_INDEX(actor) = battle_choose_best_pattern_target(
            ACTOR_TARGET_INDEX(actor), pattern, !battle_actor_is_side_zero(actor), action_value);
    } else if ((u8)(pattern - 5) < 2) {
        ACTOR_TARGET_INDEX(actor) = battle_actor_is_side_zero(actor) ? 24 : 42;
    } else {
        select_standard_target(actor, packet);
        ACTOR_TARGET_INDEX(actor) = battle_choose_best_pattern_target(
            ACTOR_TARGET_INDEX(actor), pattern, battle_actor_is_side_zero(actor), action_value);
    }

    battle_expand_target_pattern(packet, pattern, ACTOR_TARGET_INDEX(actor));
}

/*
 * Write three powers against target. The required first actor chooses DEX for kinds 4
 * and 5 or magic otherwise, even for the other participants. Missing partners
 * contribute zero.
 *
 * Let H and L be the larger and smaller of the first two powers, and Z the third. The
 * final assignments give these outputs.
 *     Z <= L       (H, L, Z)
 *     L < Z <= H   (Z, L, L)
 *     Z > H        (Z, H, L)
 * For example, (100, 40, 70) becomes (70, 40, 40).
 */
static inline void collect_attack_powers(BattleRosterRecord *first, BattleRosterRecord *second,
                                         BattleRosterRecord *third, BattleRosterRecord *target,
                                         int *power0, int *power1, int *power2)
{
    int highest;
    int middle;
    int lowest;
    int swap;

    if ((u32)(first->action_kind - 4) < 2) {
        highest = first != (void *)0 ? battle_compute_dexterity_attack_power(first, target) : 0;
        middle = second != (void *)0 ? battle_compute_dexterity_attack_power(second, target) : 0;
        lowest = third != (void *)0 ? battle_compute_dexterity_attack_power(third, target) : 0;
    } else {
        highest = first != (void *)0 ? battle_compute_magic_attack_power(first, target) : 0;
        middle = second != (void *)0 ? battle_compute_magic_attack_power(second, target) : 0;
        lowest = third != (void *)0 ? battle_compute_magic_attack_power(third, target) : 0;
    }

    if (highest < middle) {
        swap = highest;
        highest = middle;
        middle = swap;
        if (middle < lowest) {
            swap = middle;
            middle = lowest;
            lowest = swap;
            /*
             * Only the new value of swap is conditional. The two following copies
             * always run inside this branch.
             */
            if (highest < middle) {
                swap = highest;
            }
            highest = middle;
            middle = swap;
        }
    } else if (middle < lowest) {
        swap = middle;
        middle = lowest;
        lowest = swap;
        /*
         * When highest >= middle, swap still holds the smaller of the first two
         * powers.
         */
        if (highest < middle) {
            swap = highest;
        }
        highest = middle;
        middle = swap;
    }

    *power0 = highest;
    *power1 = middle;
    *power2 = lowest;
}

/*
 * Convert integer base_power to float and return actor's primary amount against
 * target, with fixed amount zero and the supplied flags. Variation still runs for the
 * flags used below.
 */
static inline int compute_combined_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,
                                                 int base_power, int flags)
{
    return battle_compute_attack_amount(actor, target, (float)base_power, 0, 0, flags);
}

/*
 * Fill descriptor values and replace halfword selectors with hit numerators for each
 * roster target. A lone first actor also works. The mean uses consecutive actors from
 * first through third and integer division. Power is recalculated per target,
 * including repeated IDs. This stage leaves HP unchanged.
 */
void battle_evaluate_combined_attack_amounts(BattleDispatchDescriptor *descriptor, BattleRosterRecord *first,
                                             BattleRosterRecord *second, BattleRosterRecord *third)
{
    int average;
    int target_index;
    int flags = 0;

    /*
     * A missing second excludes third from the mean. The zero mean for a null first
     * does not make that pointer valid for collect_attack_powers.
     */
    if (first != (void *)0) {
        average = battle_compute_accuracy_power(first);
        if (second != (void *)0) {
            average += battle_compute_accuracy_power(second);
            if (third != (void *)0) {
                average += battle_compute_accuracy_power(third);
                average /= 3;
            } else {
                average /= 2;
            }
        }
    } else {
        average = 0;
    }

    /*
     * Header byte 1 equal to 2 bypasses resistance via flag 0x01. Defense still
     * applies.
     */
    if (descriptor->header[1] == 2) {
        flags |= 1;
    }

    for (target_index = 0; target_index < descriptor->count; target_index++) {
        BattleRosterRecord *target;
        int power[3];
        int amount;
        int modifier;

        /*
         * Keep formation IDs untouched. Remaining entries must identify valid actors.
         */
        if (descriptor->ids[target_index] >= 20) {
            continue;
        }
        target = battle_roster_lookup_actor(descriptor->ids[target_index]);
        collect_attack_powers(first, second, third, target, &power[0], &power[1], &power[2]);

        /*
         * Selectors 0 through 8 combine integer powers before defense, variation and
         * the amount limits. Unknown selectors leave zero without an amount
         * calculation.
         */
        amount = 0;
        switch (descriptor->bytes[target_index]) {
        case 0:
            amount = compute_combined_attack_amount(first, target, power[0], flags);
            break;
        case 1:
            /* Selector 1 halves the first power before calling the amount routine. */
            amount = compute_combined_attack_amount(first, target, power[0] / 2, flags);
            break;
        case 2:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] / 2, flags);
            break;
        case 3:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1] + power[2]) / 2, flags);
            break;
        case 4:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1], flags);
            break;
        case 5:
            /*
             * Only the third contribution is halved here. Selector 3 halves the
             * entire sum.
             */
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] + power[2] / 2, flags);
            break;
        case 6:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] + power[2], flags);
            break;
        case 7:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1]) / 2, flags);
            break;
        case 8:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1]) / 4, flags);
            break;
        case 9:
            /*
             * Selector 9 halves the final amount, allowing a clamped 1 to become 0.
             */
            amount = compute_combined_attack_amount(first, target, power[0], flags) / 2;
            break;
        }

        /*
         * Halfword 0 uses the mean, 2 supplies 100 and all others give zero. These
         * are numerators for battle_compute_hit_chance, so 100 alone does not
         * guarantee a hit.
         */
        modifier = 0;
        switch (descriptor->halfwords[target_index]) {
        case 0:
            modifier = average;
            break;
        case 1:
            modifier = 0;
            break;
        case 2:
            modifier = 100;
            break;
        }

        descriptor->values[target_index] = amount;
        descriptor->halfwords[target_index] = modifier;
    }
}

/* === Combined action selection === */

/*
 * Copy kind bytes from all three eligible slots to keys and return keys. The lookup
 * also receives the active count, which may be only two.
 */
static inline u8 *gather_eligible(ResolutionRecord *eligible, u8 *keys)
{
    keys[0] = eligible[0].bytes[2];
    keys[1] = eligible[1].bytes[2];
    keys[2] = eligible[2].bytes[2];
    return keys;
}

/*
 * Copy the three group bytes from selected into keys and return keys for the second
 * mask lookup.
 */
static inline u8 *gather_selected(ResolutionRecord *selected, u8 *keys)
{
    keys[0] = selected[0].bytes[1];
    keys[1] = selected[1].bytes[1];
    keys[2] = selected[2].bytes[1];
    return keys;
}

/*
 * Resolve up to three input codes. Fill each record's group, kind, mark and original
 * index. Filter by allowed kinds, then by two masks in separate sort orders. Fewer
 * than two survivors at any stage returns 0xFF without writing out_mode.
 *
 * The last lookup returns the combined code or 0xFF and supplies the pattern to
 * out_mode when nonnull. Selection marks are written before the final count check and
 * can remain set even when resolution fails.
 */
u8 battle_resolve_combined_action_code(ResolutionRecord *records, u32 count, u8 *out_mode)
{
    ResolutionRecord eligible[3], selected[3];
    u8 keys[3], mode;
    u32 index, stage_count;
    u8 kept, mask, result, second_mask;

    /*
     * Preserve the source index in byte 4 so a sorted copy can mark its original
     * record.
     */
    for (index = 0; index < count; index++) {
        /*
         * The group comes from code ranges in func_0025FD00. The kind comes from byte
         * 0 of the two byte effect record.
         */
        records[index].bytes[1] = func_0025FD00(records[index].bytes[0]);
        records[index].bytes[2] = battle_get_resolution_kind(records[index].bytes[0]);
        records[index].bytes[3] = 0;
        records[index].bytes[4] = index;
    }
    stage_count = 0;
    for (index = 0; index < count; index++) {
        u8 kind = records[index].bytes[2];
        /* Only resolution kinds 1, 3 and 5 enter the first lookup. */
        if (((kind == 1) | (kind == 3)) || kind == 5) {
            eligible[stage_count++] = records[index];
        }
    }
    if (stage_count < 2) {
        return 0xFF;
    }
    /*
     * Mask bits correspond to positions after the kind sort. The lookup keeps the
     * last nonzero mask it encounters, starting from zero.
     */
    func_002101DC(eligible, stage_count, sizeof(ResolutionRecord), battle_compare_combination_records_by_kind);
    mask = battle_lookup_combined_attack_kind_mask(gather_eligible(eligible, keys), stage_count);
    kept = 0;
    bzero(selected, sizeof(selected));
    for (index = 0; index < stage_count; index++) {
        if ((mask >> index) & 1) {
            selected[kept++] = eligible[index];
        }
    }
    if (kept < 2) {
        return 0xFF;
    }
    stage_count = kept;
    /*
     * Reorder the survivors by group. Read the next mask from its low bit upward in
     * this new order.
     */
    func_002101DC(selected, kept, sizeof(ResolutionRecord), battle_compare_combination_records_by_group);
    second_mask = battle_lookup_combined_attack_group_mask(gather_selected(selected, keys), stage_count);
    kept = 0;
    for (index = 0; index < stage_count; index++, second_mask >>= 1) {
        if (second_mask & 1) {
            /*
             * Reuse keys for the actual codes and mark byte 3 in the unsorted input.
             */
            keys[kept++] = selected[index].bytes[0];
            records[selected[index].bytes[4]].bytes[3] = 1;
        }
    }
    if (kept < 2) {
        return 0xFF;
    }
    /*
     * The last table takes codes in ascending byte order. Result and pattern start at
     * 0xFF and 0 respectively. Each matching node can replace either with a byte
     * other than 0xFF.
     */
    func_002101DC(keys, kept, 1, battle_compare_first_byte);
    result = battle_lookup_combined_attack_code_and_pattern(keys, kept, &mode);
    if (out_mode) {
        *out_mode = mode;
    }
    return result;
}

/* === Result selector === */

/*
 * Test actor against the session class selector and the supplied result flags. Return
 * zero for bit 0x8000, selector zero or a side mismatch. Bit 0x0400 must be set for
 * side zero and clear for side one. Return 1 only if the selector test then passes.
 */
s32 battle_actor_matches_result_selector(BattleUnit *actor, u32 flags)
{
    s32 r = 0;
    s32 k = battle_get_session_class_selector();
    if (flags & 0x8000) {
        return 0;
    }
    if (battle_actor_is_side_zero(actor) && (flags & 0x400)) {
        r = 1;
    }
    if (battle_actor_is_side_one(actor) && !(flags & 0x400)) {
        r = 1;
    }
    if (k == 0) {
        r = 0;
    }
    if (r) {
        /*
         * Selector 0xFF requires actor flag 9. Other selectors compare the low byte
         * of the primary class at +0x48 using class equivalence groups.
         */
        if (k == 0xFF) {
            if (!battle_actor_has_flag_9(actor)) {
                r = 0;
            }
        } else if (!class_ids_are_equivalent(actor->unk48, k)) {
            r = 0;
        }
    }
    return r;
}

/* === Combination sort callbacks === */

/*
 * Return the signed difference of the two unsigned group bytes for ascending order.
 */
int battle_compare_combination_records_by_group(const void *left, const void *right)
{
    const unsigned char *a = left;
    const unsigned char *b = right;

    return a[1] - b[1];
}

/* Return the signed difference of the two unsigned kind bytes for ascending order. */
int battle_compare_combination_records_by_kind(const void *left, const void *right)
{
    const unsigned char *a = left;
    const unsigned char *b = right;

    return a[2] - b[2];
}
