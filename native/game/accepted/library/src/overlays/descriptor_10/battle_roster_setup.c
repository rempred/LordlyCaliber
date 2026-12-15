/*
 * Battle roster construction and the rules shared by action selection and playback.
 *
 * battle_roster_build_scene_actors reads the two BattleSideSource records, g_squad_records and
 * the corresponding character and soldier pools. It fills BattleRosterRecord slots in
 * g_battle_scene_context, assigns formation cells and action limits, and submits the child
 * nodes used for poses. Slot presence, position lookup and action eligibility each use
 * different tests.
 *
 * For formation spacing, change both 0x26 coordinate helpers and the two 38 multipliers in
 * battle_roster_setup_actor_at_formation_position. For soldier healing, start at
 * battle_actor_limit_hp_gain. The divisor 3 also controls the number of child pairs. For extra
 * actions, keep apply_peer_attack_bonus and battle_actor_apply_class_33_peer_attack_bonus in
 * sync. battle_scene_reset_actor_actions restores the base count separately.
 *
 * Initial status depends on the side source flag 0x02 and class immunity selector 4. Change the
 * test in battle_roster_build_scene_actors to alter eligibility and func_0020FC7C to alter
 * which active flag takes visual priority.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_callbacks.h"
#include "game/battle_clash.h"
#include "game/battle_position_lookup.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/battle_scene_color.h"
#include "game/battle_scene_units.h"
#include "game/boot_archive_record.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_selector.h"
#include "game/combat_types.h"
#include "game/equipment_data.h"
#include "game/resource_arena.h"
#include "game/scene_projection.h"

typedef void (*Callback)(s16);

typedef union DrawMatrix {
    unsigned int words[16];
    double alignment;
} DrawMatrix;

typedef struct SupplementActor SupplementActor;

typedef struct SupplementChild SupplementChild;

typedef union {
    s16 halves[4];
    u8 bytes[8];
} Tint20B;

/* The child handle at +0x18 doubles as the pool occupancy test. Pose data starts at +0x44. */
struct SupplementChild {
    BattleChildCallback callback;
    s32 scaled_x, scaled_y, scaled_z;
    u8 unk10[4];
    u8 field_14, unk15[3];
    s32 handle;
    s16 x, y, z;
    u8 unk22[6];
    s16 x_28, y_2A, z_2C;
    u8 unk2E[6];
    s16 field_34;
    Tint20B tint;
    u8 unk3E[2];
    SupplementActor *actor;
    Func001F0E64Record record;
    SupplementChild *primary;
    u8 unk94[0x2C];
};

/*
 * The first six pointers are three primaries followed by their partners. The last two point to
 * the status effects at actor offsets +0x18 and +0x1C.
 */
struct SupplementActor {
    SupplementChild *child0, *child1, *child2, *child3, *child4, *child5;
    SupplementChild *child_18, *child_1C;
    u16 hp, max_hp, field_24[9];
    u16 equipment_slot_0, equipment_slot_1, equipment_slot_2, equipment_slot_3;
    unsigned char field_3E[2];
    u32 flags, field_44;
    int primary_class_id, secondary_class_id, resource, formation_column, formation_row;
    int x, y, z, field_68, field_6C, action_limit;
    unsigned char field_74[0x24];
    int screen_x, screen_y;
    unsigned char field_A0[11], field_AB, field_AC;
};

typedef struct SupplementBoundsRecord {
    unsigned char field_00[0x40];
    u32 flags;
    int field_44, field_48, field_4C, resource;
} SupplementBoundsRecord;

typedef struct CombatPoseBounds {
    int low04, low08, high04, high08;
} CombatPoseBounds;

typedef struct {
    u16 next;
    u16 a;
    u16 b;
    u8 unk06[2];
    s32 c;
    u8 unk0C[0x78];
} Node20B;

typedef struct {
    int words[20];
} Func0020F3D4Block;

extern u8 D_800E9C12;
extern u16 D_80197B60;
extern u8 D_80197B62;
extern u8 D_801CFC8C[];
extern float D_801CE8EC;
extern float D_801CE8F0;
extern float D_801CE8F4;
extern float D_801D06FC;
extern float D_801D0700;
extern float D_801D0704;
extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0730;
extern float D_801D083C;
extern BattleCallbacks D_801CFC74;
static s8 s_801CFC90[] = { -1, -1, 0, 1, 2, 0, 0, 0 };
static u8 D_801CFC98[] = { 6, 3, 0, 7, 4, 1, 8, 5, 2, 0, 0, 0 };
static u8 D_801CFCA4[] = { 8, 7, 6, 5, 4, 3, 2, 1, 0, 0, 0, 0 };
static u8 D_801CFCB0[] = { 2, 5, 8, 1, 4, 7, 0, 3, 6, 0, 0, 0 };
static u32 s_801CFCBC = 0;
u8 *D_801CFCC0 = 0;
static u32 s_801CFCC4[3] = { 0 };
u8 D_801CFCD0[] = {
    0, 0, 4, 0, 2, 0, 0, 0,
    0, 0, 4, 0, 2, 0, 0, 0,
    0, 2, 0, 0, 1, 2, 0, 0,
};
u8 D_801CFCE8[] = { 0, 16, 0, 0, 0, 0, 0, 0 };

extern s8 D_801CFC70;
extern s32 D_801CE8FC;
extern int D_801CEDFC[6];
static const double D_801D05B0;
static const double D_801D05B8;
static const double D_801D05C0;
static const double D_801D05C8;
static const double D_801D05D0;
static const double D_801D05D8;
void *D_801D0824;
extern Node20B *D_801D0708;
extern s16 g_battle_effect_free_head;
extern u16 g_battle_effect_active_head;
extern u16 g_battle_effect_active_tail;
extern Node20B *g_battle_effect_pool;
s32 D_801D0834;
static const double SIDE1_REMAP_BANDS[6];
static const double SIDE0_REMAP_BANDS[6];
static const ResourceArchiveTemplate D_801D0640;

int class_get_row_attack_id(int,int,int);
unsigned char attack_resolve_effective_category(unsigned char *,int,int,int,unsigned char,unsigned short,unsigned short,unsigned short,unsigned short);
u8 class_get_unit_size(s32 a, s32 b);
void guTranslate(void *matrix, float x, float y, float z);
void guScale(void *matrix, float x, float y, float z);
extern void func_00028740(void *, void *, void *);
extern void func_00023018(void *, float, float, float);
extern void guMtxL2F(float [4][4], DrawMatrix *);
extern u32 func_002050AC(u32 handle, u32 directoryIndex, u32 selected,
                         u8 *out0, u8 *out1, u8 *out2);
extern float func_001FF7EC(short, short);
extern int func_002015C8(int, int, int, int);
extern u32 func_00204F34(int, int, int, int, u32, u32,
                       unsigned char *, unsigned char *, unsigned char *);
extern CombatPoseBounds func_00205378(int, int);
extern void battle_scene_append_primary_node(void *node);
extern void battle_scene_append_secondary_node(void *node);
extern void battle_actor_advance_child_poses(void *actor);
extern u8 class_get_leadership(int primary_class, int secondary_class);
extern void func_00207658(int *sources, int *contexts, int *flag8s, int *flag10s, int *variants, u32 count);
extern void func_002073CC(int kind, int param);
extern int battle_class_has_status_immunity(int primary_class, int secondary_class, int mode);
extern void battle_load_lookup_tables(void);
extern void battle_free_lookup_tables(void);
void *resource_alloc(unsigned int);
void *resource_free(void *p);
u32 resource_read_header_size(u32 id);
void *resource_dma_read(void *dst, unsigned int id);
u32 func_0000ABE0(const u8 *p);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);

unsigned char battle_formation_row_to_rank(int index);
unsigned short battle_actor_find_weapon(void *object);
void *battle_roster_lookup_actor(unsigned int actor_index);
static inline SupplementChild *func_0020F2A8(s32 handle, s32 x, s32 y, s32 z);
s32 battle_count_soldiers_from_hp(s32 a, s32 b);
void func_0020FC7C(BattleRosterRecord *actor);

/* === Battle callbacks and attack element === */

/* Install the default table for subsequent dispatches through D_801D0810. */
void battle_install_default_callbacks(void) {
    D_801D0810 = &D_801CFC74;
}

/* Return the active f0 result, or 1 when that slot is empty. */
s32 battle_call_callback_f0(void) {
    if (D_801D0810->f0 != ((void *)0)) {
        return D_801D0810->f0();
    }
    return 1;
}

/* Forward the supplied frame address to f1 when installed. */
void battle_dispatch_frame_address(s32 frame_address) {
    if (D_801D0810->f1 != ((void *)0)) {
        D_801D0810->f1(frame_address);
    }
}

/* Pass the state selector unchanged to the optional f2 callback. */
void battle_dispatch_state_selector(s32 selector) {
    if (D_801D0810->f2 != ((void *)0)) {
        D_801D0810->f2(selector);
    }
}

/* Pass the low signed halfword to f3, or clear D_801CFC70 if f3 is absent. */
void battle_call_callback_f3(s32 value)
{
    Callback callback = D_801D0810->f3;

    if (callback != 0) {
        callback((s16)value);
    } else {
        D_801CFC70 = 0;
    }
}

/* Call f4 with the halfword value and full argument if the table supplies it. */
void battle_call_callback_f4(s16 value, s32 argument) {
    if (D_801D0810->f4 != ((void *)0)) {
        D_801D0810->f4(value, argument);
    }
}

/*
 * Return the element for this actor's row attack. Callback f5 overrides the entire lookup.
 * Without it, primary class 0x101 always uses the actor's own element.
 */
s32 battle_actor_resolve_row_attack_element(BattleRosterRecord *u) {
    u8 a;
    u8 k;
    u8 t;
    if (D_801D0810->f5 != ((void *)0)) {
        return D_801D0810->f5(u);
    }
    if (u->primary_class_id.word == 0x101) {
        return u->element;
    }
    /* Use the low class bytes and the rank mapped from the current formation row. */
    a = (unsigned char)class_get_row_attack_id((unsigned char)(u->primary_class_id.word),(unsigned char)(u->secondary_class_id.word),(unsigned char)(battle_formation_row_to_rank(u->formation_row)));
    k = (unsigned char)attack_get_category((unsigned char)(a));
    /*
     * Only categories 3, 4 and 5 take the special paths. Attacks 0x31 and 0x32 inherit the
     * actor element directly.
     */
    if ((u8)(k - 3) < 2 || k == 5) {
        if ((u8)(a - 0x31) < 2) {
            return u->element;
        }
        if (a == 0x91) {
            t = (unsigned char)equipment_get_element((unsigned short)(battle_actor_find_weapon(u)));
            /* For attack 0x91 only weapon results 0 through 14 override the actor. */
            if (t >= 15) {
                return u->element;
            }
            return t;
        }
        /*
         * The helper receives the address of a. The final equipment lookup uses the resulting
         * byte.
         */
        attack_resolve_effective_category(&a,(unsigned char)(u->primary_class_id.word),(unsigned char)(u->secondary_class_id.word),(unsigned char)(a),(unsigned char)(u->element),(unsigned short)(u->equipment_slot_0),(unsigned short)(u->equipment_slot_1),(unsigned short)(u->equipment_slot_2),(unsigned short)(u->equipment_slot_3));
    }
    return attack_get_effective_element(a, u->equipment_slot_0, u->equipment_slot_1, u->equipment_slot_2, u->equipment_slot_3);
}

/* === Formation coordinates and battle flags === */

/* Map columns 0, 1, 2 to world Z values of -38, 0, 38. No range check is made. */
int battle_formation_column_to_world_z(int column) {
    return (column - 1) * 0x26;
}

/* Center world X on row 4 with a step of 38. Rows 0 and 8 give -152 and 152. */
int battle_formation_row_to_world_x(int row) {
    return (row - 4) * 0x26;
}

/* Return 0 or 0x40 from the clash flags. Persuasion eligibility requires this mask. */
int battle_get_clash_flag_40(void)
{
    return g_battle_clash_descriptor.flags & 0x40;
}

/* Return 0 or 8 from the clash flags. This mask selects the scene environment override. */
int battle_get_clash_flag_08(void)
{
    return g_battle_clash_descriptor.flags & 8;
}

/* Read the full session halfword. Bit 0x8000 restricts side zero to squad slot zero. */
int battle_get_session_flags(void)
{
    return D_80197B60;
}

/* Return the separate class selector byte immediately after the session flags. */
int battle_get_session_class_selector(void)
{
    return D_80197B62;
}

/*
 * Return 0 for a null actor, otherwise 0 or 2 from that side's source flags. The actor's own
 * bit 1 is a separate status test.
 */
u8 battle_actor_get_side_source_flag_02(BattleUnit *u) {
    BattleSideSource *p;
    if (u == ((void *)0)) {
        return 0;
    }
    p = battle_actor_is_side_zero(u) ? &g_battle_side0_source : (&g_battle_side0_source + 1);
    return p->flags & 2;
}

/* Return true only when D_800E9C12 equals 1. */
int func_0020BFE4(void) {
    return D_800E9C12 == 1;
}

/* === Actor side and class tests === */

/* Return battle flag bit 8 for a supplied actor, or zero for null. */
inline int battle_actor_is_side_one(void *record)
{
    if (record == 0) {
        return 0;
    }

    return (((BattleRosterRecord *)record)->battle_flags >> 8) & 1;
}

/* Require a nonnull actor with bit 8 clear. A missing actor belongs to neither side. */
int battle_actor_is_side_zero(void *object)
{
    if (object == 0) {
        return 0;
    }

    return ((((BattleRosterRecord *)object)->battle_flags >> 8) ^ 1) & 1;
}

/* Read the second art selection flag, bit 10, as 0 or 1. Null yields zero. */
int battle_actor_has_flag_10(void *object)
{
    if (object == 0) {
        return 0;
    }

    return (((BattleRosterRecord *)object)->battle_flags >> 10) & 1;
}

/* Inline side zero test with the same null exclusion. */
static inline int battle_actor_is_side_zero_inline(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }

    return ((((BattleRosterRecord *)record)->battle_flags >> 8) ^ 1) & 1;
}

/*
 * Return 1 if exactly one roster index resolves to side zero. A missing row paired with a side
 * zero row also passes.
 */
s32 battle_roster_xor_side_zero_checks(u8 a, u8 b) {
    return battle_actor_is_side_zero_inline(battle_roster_lookup_actor(a)) ^ battle_actor_is_side_zero_inline(battle_roster_lookup_actor(b));
}

/* Read bit 12, which excludes an actor from both action scans. Null yields zero. */
inline s32 battle_actor_has_flag_12(void *record) {
    BattleRosterRecord *u = record;
    if (u == ((void *)0)) {
        return 0;
    }
    return (u->battle_flags >> 12) & 1;
}

/* Return the leader bit imported from character status 0x02, or zero for null. */
inline int battle_actor_has_flag_9(void *record)
{
    if (record == 0) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 9) & 1;
}

/* Test the full secondary class word for the soldier grouping rule. Null returns zero. */
inline s32 battle_actor_secondary_class_is_one(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }
    return ((const BattleRosterRecord *)record)->secondary_class_id.word == 1;
}

/* The roster views share the owner-context word at +0x4C. */
/* Select the extra offset pair for secondary classes 10, 25 and 123. Null returns zero. */
s32 battle_actor_secondary_class_is_10_25_or_123(void *row)
{
    s32 ownerContext;
    s32 paired;

    if (row == 0) {
        return 0;
    }
    ownerContext = ((const BattleRosterRecord *)row)->secondary_class_id.word;
    /* Keep the null return and the ordinary-context default separate for KMC. */
    paired = 0;
    /* Retail evaluates the first two equality tests before branching. */
    if (((ownerContext == 10) | (ownerContext == 25)) || ownerContext == 123) {
        paired = 1;
    }
    return paired;
}

/* Return 1 only for a supplied actor with secondary class 0x47 or 0x48. */
int battle_actor_secondary_class_is_71_or_72(BattleRosterRecord *record)
{
    if (record == 0) {
        return 0;
    }
    return (unsigned int)record->secondary_class_id.word - 0x47U < 2U;
}

/* Whether value is one of 0x2D to 0x30. */
s32 battle_class_is_undead(s32 value)
{
    s32 result = 0;

    /* These four IDs span CLASS_ID_UNDEAD_FIRST up to the exclusive CLASS_ID_UNDEAD_END. */
    if ((u32)(value - 0x2D) < 2 || value == 0x2F || value == 0x30) {
        result = 1;
    }
    return result;
}

/* Keep the argument as the row carrier; a pointer local changes KMC null-branch layout. */
/* Test the actor's secondary class against the undead interval. Null returns zero. */
s32 battle_actor_secondary_class_is_45_to_48(void *u) {
    s32 c;
    s32 r;
    if (u == ((void *)0)) {
        return 0;
    }
    c = ((BattleRosterRecord *)u)->secondary_class_id.word;
    r = 0;
    if ((u32)(c - 45) < 2 || c == 47) {
        r = 1;
    } else if (c == 48) {
        r = 1;
    }
    return r;
}

/* Return 1 for secondary IDs 2 through 35. Null and values outside this range return zero. */
s32 battle_actor_secondary_class_is_2_to_35(BattleUnit *u) {
    if (u == ((void *)0)) {
        return 0;
    }
    return (u32)(u->cls - 2) < 0x22;
}

/* Return 1 for secondary IDs 56 through 68 or the separate ID 164. Null returns zero. */
s32 battle_actor_secondary_class_is_56_to_68_or_164(BattleUnit *u) {
    s32 c;
    s32 r;
    if (u == ((void *)0)) {
        return 0;
    }
    c = u->cls;
    r = 0;
    if ((u32)(c - 56) < 13) {
        r = 1;
    } else if (c == 164) {
        r = 1;
    }
    return r;
}

/*
 * Test the primary word at +0x48. These three classes keep the original formation token in the
 * side one character pass. Null returns zero.
 */
s32 battle_actor_primary_class_is_135_136_or_161(void *record) {
    BattleUnit *u;
    s32 c;
    s32 r;
    if (record == ((void *)0)) {
        return 0;
    }
    u = record;
    c = u->unk48;
    r = 0;
    if ((u32)(c - 135) < 2) {
        r = 1;
    } else if (c == 161) {
        r = 1;
    }
    return r;
}

/* Return 1 if the two low class bytes select unit size 2. Null returns zero. */
s32 battle_actor_unit_size_is_two(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }
    return class_get_unit_size(((const BattleRosterRecord *)record)->primary_class_id.bytes.low, ((const BattleRosterRecord *)record)->secondary_class_id.bytes.low) == 2;
}

/* === Status bits and equipment === */

/* Treat null as excluded. Otherwise return bit 0 even when current HP is zero. */
inline s32 battle_actor_is_absent_or_has_flag_0(void *u) {
    if (u == ((void *)0)) {
        return 1;
    }
    return (((BattleRosterRecord *)u)->battle_flags) & 1;
}

/* Return flag 0x20 as a boolean, or zero for null. */
s32 battle_actor_has_flag_5(void *record) {
    BattleRosterRecord *u = record;
    if (u == ((void *)0)) {
        return 0;
    }
    return (u->battle_flags >> 5) & 1;
}

/* Read bit 3, the first status pose choice in func_0020FC7C. Null returns zero. */
s32 battle_actor_has_flag_3(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 3) & 1;
}

/* Read bit 2, which the initial side and immunity checks can set. Null returns zero. */
s32 battle_actor_has_flag_2(void *record) {
    if (record == ((void *)0)) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 2) & 1;
}

/* Return the petrification bit imported from character status 0x04, or zero for null. */
inline int battle_actor_has_flag_1(void *record)
{
    if (record == 0) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 1) & 1;
}

/* Read bit 4, the last status pose choice. Null returns zero. */
s32 battle_actor_has_flag_4(void *record) {
    BattleRosterRecord *u = record;
    if (u == ((void *)0)) {
        return 0;
    }
    return (u->battle_flags >> 4) & 1;
}

/* Whether value is one of 0x20 to 0x23, or 0x67. */
s32 battle_effect_id_is_32_to_35_or_103(s32 value)
{
    s32 result = 0;

    /* The input is an effect ID. Attack IDs use a separate numbering scheme. */
    if ((u32)(value - 0x20) < 2 || value == 0x22) {
        result = 1;
    } else if (value == 0x23 || value == 0x67) {
        result = 1;
    }
    return result;
}

/* Compare the full input with 12. Higher bits participate in the comparison. */
int func_0020C3A8(int value)
{
    return value == 0xC;
}

/* Keep the argument as the row carrier; a pointer local enlarges the KMC frame. */
/* Test a valid actor's four slots in order and stop at the first category 14 or 15. */
s32 battle_actor_has_equipment_category_14_or_15(void *u) {
    s32 r;
    if ((u8)(equipment_get_category(((BattleRosterRecord *)u)->equipment_slot_0) - 14) < 2) {
        r = 1;
    } else if ((u8)(equipment_get_category(((BattleRosterRecord *)u)->equipment_slot_1) - 14) < 2) {
        r = 1;
    } else if ((u8)(equipment_get_category(((BattleRosterRecord *)u)->equipment_slot_2) - 14) < 2) {
        r = 1;
    } else {
        r = (u8)(equipment_get_category(((BattleRosterRecord *)u)->equipment_slot_3) - 14) < 2;
    }
    return r;
}

/*
 * Return the first weapon ID in slots 0 through 3, or zero if none qualifies.
 * equipment_find_weapon accepts categories 1 through 13 and 24.
 */
unsigned short battle_actor_find_weapon(void *object)
{
    BattleRosterRecord *actor = object;

    return equipment_find_weapon(actor->equipment_slot_0, actor->equipment_slot_1,
                                 actor->equipment_slot_2, actor->equipment_slot_3);
}

/* === Roster access and pose queries === */

/* Look up one of the 20 scene roster slots with a nonzero primary class word. */
void *battle_roster_lookup_actor(unsigned int actor_index)
{
    unsigned int roster_byte_offset;
    unsigned char *scene_bytes;

    if (actor_index >= 20) {
        goto fail;
    }

    /*
     * The roster starts at scene +0x1C4 with stride 0xF8. Out of range and empty entries both
     * return null. HP and status do not affect presence.
     */
    scene_bytes = (unsigned char *)g_battle_scene_context;
    roster_byte_offset = actor_index * sizeof(BattleRosterRecord);
    if (((BattleRosterRecord *)(scene_bytes + roster_byte_offset + 0x1C4))->primary_class_id.word == 0) {
        goto fail;
    }

    return &scene_bytes[roster_byte_offset + 0x1C4];

fail:
    return 0;
}

/* Project the local point (0, 30, 0) at XYZ and write optional screen X and inverted Y. */
void func_0020C4B8(int x, int y, int z, int *outX, int *outY)
{
    float output[2];
    float point[3];
    float matrix[4][4];
    float first[3];
    float second[3];
    float third[3];
    DrawMatrix scaleMatrix;
    DrawMatrix translationMatrix;
    DrawMatrix combinedMatrix;
    float scale;

    guTranslate(&translationMatrix, (float)x, (float)y, (float)z);
    guScale(&scaleMatrix, 0.63f, 0.63f, 0.63f);
    func_00028740(&scaleMatrix, &translationMatrix, &translationMatrix);
    func_00023018(&combinedMatrix, D_801CE8EC, D_801CE8F0, D_801CE8F4);
    func_00028740(&combinedMatrix, &translationMatrix, &scaleMatrix);
    scale = D_801D06FC;
    guScale(&translationMatrix, scale, scale, scale);
    func_00028740(&scaleMatrix, &translationMatrix, &combinedMatrix);
    /* Chained stores retain the shared floating zero across guMtxL2F.
     * Separate assignments instead use integer zero stores in this compiler.
     */
    output[0] = output[1] = 0.0f;
    point[0] = point[2] = 0.0f;
    point[1] = 30.0f;
    guMtxL2F(matrix, &combinedMatrix);
    first[0] = D_801D0730;
    first[1] = D_801D083C;
    first[2] = D_801D0700;
    second[0] = D_801D0720;
    second[1] = D_801D072C;
    second[2] = D_801D0704;
    third[2] = third[0] = 0.0f;
    third[1] = 1.0f;
    func_00210200(output, point, matrix, first, second, third, D_801D0710);
    if (outX != 0) {
        *outX = (int)output[0];
    }
    if (outY != 0) {
        *outY = 240 - (int)output[1];
    }
}

/*
 * Scan the handle script in t up to command zero. Write the last two first operands of command
 * 1 to prev and last in order. Missing values stay zero.
 */
void func_0020C6C4(u8 *t, s32 *prev, s32 *last) {
    u8 c;
    u8 d1;
    u8 d2;
    s32 i = 0;
    u8 r;
    *last = 0;
    *prev = 0;
    for (;;) {
        /* Mode bit 0 switches the directory from 0x26 to 0x58, a difference of 50. */
        r = func_002050AC((*(u32 *)((u8 *)(t) + (0))), (t[0x48] & 1) ? 0x58 : 0x26, i, &c, &d1, &d2);
        if (r == 0) {
            break;
        }
        i++;
        if (r == 1) {
            *prev = *last;
            *last = c;
        }
    }
}

/* Return the occupied row for an index below 20, otherwise null. */
static inline BattleRosterRecord *battle_roster_lookup_actor_inline(u32 actor_index) {
    u8 *scene_bytes = (u8 *)g_battle_scene_context;
    s32 roster_byte_offset;
    if (actor_index < 20) {
        roster_byte_offset = actor_index * sizeof(BattleRosterRecord);
        if (((BattleRosterRecord *)(scene_bytes + roster_byte_offset + 0x1C4))->primary_class_id.word != 0) {
            return (BattleRosterRecord *)(scene_bytes + (roster_byte_offset + 0x1C4));
        }
    }
    return 0;
}

/* Find the first occupied side one leader by slot, or null. HP and status are unfiltered. */
BattleRosterRecord *battle_roster_find_first_side_one_with_flag_9(void) {
    s32 actor_index;
    BattleRosterRecord *actor;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_side_one(actor) && battle_actor_has_flag_9(actor)) {
            return actor;
        }
    }
    return ((void *)0);
}

/* Find the first occupied side zero leader by slot, or null. HP and status are unfiltered. */
BattleRosterRecord *battle_roster_find_first_side_zero_with_flag_9(void) {
    s32 actor_index;
    BattleRosterRecord *actor;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_side_zero_inline(actor) && battle_actor_has_flag_9(actor)) {
            return actor;
        }
    }
    return ((void *)0);
}

/* Find the first actor with battle flag bit 8 set. */
BattleUnit *battle_roster_find_first_side_one(void) {
    s32 actor_index;
    BattleUnit *actor;
    /* Scan the entire roster in order. A leader flag is optional and a miss returns null. */
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = (BattleUnit *)battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_side_one(actor)) {
            return actor;
        }
    }
    return ((void *)0);
}

/* Use secondary class 1 to identify actors whose starting fatigue is cleared. */
static inline int actor_has_secondary_class_one(BattleRosterRecord *actor)
{
    if (!actor) {
        return 0;
    }
    return actor->secondary_class_id.word == 1;
}

/* === Starting stats and paired children === */

/* Initialize a battle actor from a scenario roster member. */
void battle_roster_init_actor_from_scenario_member(BattleRosterRecord *actor, int member_index)
{
    CharacterRecord *scenario_character = &g_scenario_character_records[member_index];
    u32 secondary_class_id;

    /*
     * Start from a cleared actor and copy the indexed 0x34 byte record. Unlike an army row,
     * this source has no experience byte, so experience stays zero.
     */
    bzero(actor, sizeof(*actor));
    actor->primary_class_id.word = scenario_character->primary_class_id;
    secondary_class_id = scenario_character->secondary_class_id;
    actor->member_index = member_index;
    actor->secondary_class_id.word = secondary_class_id;
    actor->level = scenario_character->level;
    actor->element = scenario_character->element;
    actor->max_hp = scenario_character->max_hp;
    actor->hp = scenario_character->hp;
    actor->strength = scenario_character->strength;
    actor->vitality = scenario_character->vitality;
    actor->intelligence = scenario_character->intelligence;
    actor->mentality = scenario_character->mentality;
    actor->agility = scenario_character->agility;
    actor->dexterity = scenario_character->dexterity;
    actor->luck = scenario_character->luck;
    /* Keep a reference copy of the starting alignment. */
    actor->alignment = actor->reference_alignment = scenario_character->alignment;
    actor->equipment_slot_0 = scenario_character->equipment_slot_0;
    actor->equipment_slot_1 = scenario_character->equipment_slot_1;
    actor->equipment_slot_2 = scenario_character->equipment_slot_2;
    actor->equipment_slot_3 = scenario_character->equipment_slot_3;
    actor->fatigue = scenario_character->fatigue;
    /* Secondary class 1 starts with zero fatigue regardless of the template value. */
    if (actor_has_secondary_class_one(actor)) {
        actor->fatigue = 0;
    }
    /* Map squad leader 0x02 to battle bit 9 and petrified 0x04 to battle bit 1. */
    if (scenario_character->status_flags & 2) {
        actor->battle_flags |= 0x200;
    }
    if (scenario_character->status_flags & 4) {
        actor->battle_flags |= 2;
    }
    /* Set bits 8 and 10 together here. The side zero pass clears both after import. */
    actor->battle_flags |= 0x500;
}

/*
 * Install a primary and secondary at slot 0 through 2, each displaced from the actor by (dx,
 * dy, dz). Both refer back to the primary and use the actor's body resource.
 */
void battle_actor_create_child_pair(u8 *record, s32 slot, s32 dx, s32 dy, s32 dz) {
    SupplementActor *actor = (SupplementActor *)record;
    SupplementChild *primary;
    SupplementChild *secondary;

    primary = func_0020F2A8(actor->resource, actor->x + dx, actor->y + dy, actor->z + dz);
    primary->field_14 = 0;
    ((BattleRosterRecord *)record)->primary_children[slot] = primary;
    secondary = func_0020F2A8(actor->resource, actor->x + dx, actor->y + dy, actor->z + dz);
    secondary->field_14 = 0;
    ((BattleRosterRecord *)record)->secondary_children[slot] = secondary;
    secondary->actor = actor;
    primary->callback = func_001F7148;
    primary->actor = actor;
    secondary->callback = func_001F89B4;
    /* The primary starts at 255 and its partner uses the environment's secondary alpha. */
    primary->field_34 = 0xFF;
    secondary->field_34 = D_801CE8FC;
    primary->record.field_00 = secondary->record.field_00 = actor->resource;
    secondary->primary = primary;
    primary->primary = primary;
}

/*
 * Set u's limit to the row count plus one for a distinct peer t of secondary class 33 with bits
 * 0 and 1 clear. The caller supplies the peer. This entry point checks neither side nor
 * leadership and leaves the limit unchanged on failure.
 */
void battle_actor_apply_class_33_peer_attack_bonus(BattleUnit *u, BattleUnit *t) {
    u32 f;
    if (t != ((void *)0)) {
        if (u != t) {
            if (t->cls == 33) {
                f = t->flags;
                if (!(f & 1)) {
                    if (!((f >> 1) & 1)) {
                        /*
                         * Narrow the base to a byte before adding one. Repeated calls replace
                         * the limit.
                         */
                        u->actsMax = (u8)class_get_row_attack_count((u8)u->unk48, (u8)u->cls, battle_formation_row_to_rank(u->unk58)) + 1;
                    }
                }
            }
        }
    }
}

/* === Formation placement and child modes === */

/* Read the side bit for body art selection. Null yields zero. */
static __inline__ int flag8(SupplementActor *actor)
{
    return actor ? (actor->flags >> 8) & 1 : 0;
}

/* Test for side zero when choosing the sign of the paired offsets. */
static __inline__ int flag8clear(SupplementActor *actor)
{
    if (!actor) return 0;
    return ((actor->flags >> 8) ^ 1) & 1;
}

/* Read battle bit 1 for the initial pose request. Null yields zero. */
static __inline__ int flag1(SupplementActor *actor)
{
    if (!actor) return 0;
    return (actor->flags >> 1) & 1;
}

/* Use HP groups for a nonnull actor with secondary class 1. */
static __inline__ int kind1(SupplementActor *actor)
{
    if (!actor) return 0;
    return actor->secondary_class_id == 1;
}

/* Select the offset pair layout for secondary classes 10, 25 and 123. */
static __inline__ int offset_kind(SupplementActor *actor)
{
    if (!actor) return 0;
    {
        int value = actor->secondary_class_id;
        int result = 0;
        if (((value == 0xA) | (value == 0x19)) || value == 0x7B) result = 1;
        return result;
    }
}

/* The shifted slots view addresses a primary and its partner three pointers later. */
#define set_pair_mode(slots, number) { \
    SupplementChild *first = (slots)->child0; \
    SupplementChild *second = (slots)->child3; \
    int value = (number); \
    second->record.field_48 = value; \
    first->record.field_48 = value; \
}

/* Coordinate additions retain the low 32 bits before the signed call ABI. */
#define COORD(field, delta) ((int)((u32)actor->field + (u32)(delta)))

/* Allocate a child at XYZ with the supplied resource and clear byte +0x14. */
static __inline__ SupplementChild *allocate_child(int resource, int x, int y, int z)
{
    SupplementChild *child = func_0020F2A8(resource, x, y, z);
    child->field_14 = 0;
    return child;
}

/* Link the pair to the actor and primary. Set the callbacks, factors and resource. */
static __inline__ void finish_pair(SupplementActor *actor,
    SupplementChild *primary, SupplementChild *secondary,
    BattleChildCallback primary_callback, BattleChildCallback secondary_callback,
    int primary_effect_factor, int secondary_effect_factor)
{
    secondary->actor = actor;
    primary->actor = actor;
    primary->callback = primary_callback;
    secondary->callback = secondary_callback;
    primary->field_34 = primary_effect_factor;
    secondary->field_34 = secondary_effect_factor;
    secondary->record.field_00 = actor->resource;
    primary->record.field_00 = secondary->record.field_00;
    secondary->primary = primary;
    primary->primary = primary;
}

/* The loop keeps the primary callback as a parameter and the other constants
 * local to preserve the measured temporary lifetimes. */
/* Finish a soldier pair with a fixed secondary callback and primary factor of 255. */
static __inline__ void finish_loop_pair(SupplementActor *actor,
    SupplementChild *primary, SupplementChild *secondary,
    BattleChildCallback primary_callback,
    int secondary_effect_factor)
{
    secondary->actor = actor;
    primary->actor = actor;
    primary->callback = primary_callback;
    secondary->callback = func_001F89B4;
    primary->field_34 = 255;
    secondary->field_34 = secondary_effect_factor;
    secondary->record.field_00 = actor->resource;
    primary->record.field_00 = secondary->record.field_00;
    secondary->primary = primary;
    primary->primary = primary;
}

#define FINISH_PAIR() finish_pair(actor, primary, secondary, func_001F7148, func_001F89B4, 255, secondary_effect_factor)

/* Both calls reload actor coordinates; a shared captured position would hide
 * the allocator's opportunity to change them between calls. */
#define ALLOC_PAIR(slot, dx, dy, dz) { \
    SupplementChild *primary, *secondary; \
    int secondary_effect_factor; \
    primary = allocate_child(actor->resource, COORD(x, dx), COORD(y, dy), COORD(z, dz)); \
    ((SupplementChild **)actor)[(slot)] = primary; \
    secondary = allocate_child(actor->resource, COORD(x, dx), COORD(y, dy), COORD(z, dz)); \
    secondary_effect_factor = D_801CE8FC; \
    ((SupplementChild **)actor)[(slot) + 3] = secondary; \
    FINISH_PAIR(); \
}

/*
 * Given a formation cell, set the base action limit. Nonzero mode suppresses pose mode 2 for
 * soldiers and selects the extra layout for primary 0x87.
 */
/* Populate an actor's position, class resources, equipment defaults and child pairs. */
void battle_roster_setup_actor_at_formation_position(BattleRosterRecord *record, int mode)
{
    SupplementActor *actor = (SupplementActor *)record;
    int screen_x, screen_y;
    int formation_row = actor->formation_row;
    int primary_class_id = actor->primary_class_id;
    int secondary_class_id = actor->secondary_class_id;
    int formation_column = actor->formation_column;
    int action_limit, secondary_effect_factor;
    SupplementChild *primary, *secondary;
    SupplementChild **cursor, **end;

    /*
     * Rank 0 selects front, 1 middle and all other rank bytes rear. A related primary supplies
     * the count unless it is 0xFF. The secondary supplies the fallback.
     */
    action_limit = class_get_row_attack_count((unsigned char)primary_class_id, (unsigned char)secondary_class_id,
                            (unsigned char)battle_formation_row_to_rank(formation_row));
    /* Center the grid at row 4 and column 1. Keep both steps in sync with the world helpers. */
    actor->x = (int)(((u32)formation_row - 4u) * 38u);
    actor->action_limit = (unsigned char)action_limit;
    actor->field_AC = 255;
    actor->field_AB = 255;
    actor->z = (int)(((u32)formation_column - 1u) * 38u);
    /* Sample Y with signed halfword X and Z and truncate the floating result. */
    actor->y = (int)func_001FF7EC((short)actor->x,
                                 (short)actor->z);
    /* This lookup passes bit 8 twice. The later resource sort passes bit 10 then bit 8. */
    actor->resource = func_002015C8(primary_class_id, secondary_class_id, flag8(actor), flag8(actor));
    /* A nonzero item overrides its class default independently in each of the four slots. */
    if (!actor->equipment_slot_0) actor->equipment_slot_0 = class_get_default_equipment_slot_0((unsigned char)primary_class_id, (unsigned char)secondary_class_id);
    if (!actor->equipment_slot_1) actor->equipment_slot_1 = class_get_default_equipment_slot_1((unsigned char)primary_class_id, (unsigned char)secondary_class_id);
    if (!actor->equipment_slot_2) actor->equipment_slot_2 = class_get_default_equipment_slot_2((unsigned char)primary_class_id, (unsigned char)secondary_class_id);
    if (!actor->equipment_slot_3) actor->equipment_slot_3 = class_get_default_equipment_slot_3((unsigned char)primary_class_id, (unsigned char)secondary_class_id);
    func_0020C4B8(actor->x, actor->y, actor->z, &screen_x, &screen_y);
    actor->screen_x = screen_x;
    actor->screen_y = screen_y;

    /*
     * Test secondary classes first. The primary class layouts below apply only if both
     * secondary tests fail.
     */
    if (kind1(actor)) {
        int pair_index = 0;
        int pair_count = battle_count_soldiers_from_hp(actor->hp, actor->max_hp);
        while (pair_index < pair_count) {
            /* Shared indexed addresses retain one cursor per array. */
            /*
             * D_801CEDFC holds three X,Z pairs. Shifting the actor view by four bytes selects
             * the next primary and its corresponding secondary.
             */
            const int *offsets = D_801CEDFC + pair_index * 2;
            SupplementActor *slots = (SupplementActor *)((unsigned char *)actor + pair_index * 4);
            SupplementChild *primary, *secondary;
            int secondary_effect_factor;
            int dx = offsets[0], dz = offsets[1];
            primary = allocate_child(actor->resource, COORD(x, dx), actor->y, COORD(z, dz));
            slots->child0 = primary;
            secondary = allocate_child(actor->resource, COORD(x, dx), actor->y, COORD(z, dz));
            secondary_effect_factor = D_801CE8FC;
            slots->child3 = secondary;
            finish_loop_pair(actor, primary, secondary, func_001F7148, secondary_effect_factor);
            /* A zero setup mode enables pose mode 2 for both children of every active group. */
            if (!mode) {
                set_pair_mode(slots, 2);
            }
            pair_index++;
        }
    } else if (offset_kind(actor)) {
        SupplementChild *primary, *secondary;
        int dx, dz;
        /* Mirror the second pair's X and Z offsets by side. Only that pair gets mode 3. */
        if (flag8clear(actor)) { dx = -8; dz = 8; }
        else { dx = 8; dz = -8; }
        ALLOC_PAIR(0, 0, 0, 0);
        ALLOC_PAIR(1, dx, 0, dz);
        set_pair_mode((SupplementActor *)((unsigned char *)actor + 4), 3);
    } else if (actor->primary_class_id == 0x87) {
        if (!mode) {
            ALLOC_PAIR(0, 0, 0, 0);
        } else {
            /*
             * Nonzero mode shifts Z after projection. The two pairs sit at X + 1 and Y + 57,
             * with Z offsets of +38 and -38 from the shifted actor.
             */
            int previous_world_z = actor->z;
            actor->z = (int)((u32)previous_world_z + 10u);
            primary = allocate_child(actor->resource, COORD(x, 1), COORD(y, 57),
                                    (int)((u32)previous_world_z + 48u));
            actor->child0 = primary;
            secondary = allocate_child(actor->resource, COORD(x, 1), COORD(y, 57), COORD(z, 38));
            secondary_effect_factor = D_801CE8FC;
            actor->child3 = secondary;
            FINISH_PAIR();
            actor->child0->record.field_48 = 1;
            ALLOC_PAIR(1, 1, 57, -38);
            actor->child1->record.field_48 = 1;
            /*
             * Exclude this layout from action eligibility. Both 0x87 layouts also set bit 11.
             */
            actor->flags |= 0x1000;
        }
        actor->flags |= 0x800;
    } else {
        int kind = actor->primary_class_id;
        if (kind == 0x88) goto shifted_pair;
        if (kind != 0xA1) goto base_pair;
shifted_pair:
        /* Primary 0x88 and 0xA1 add a second pair one step toward negative X. */
        ALLOC_PAIR(0, 0, 0, 0);
        ALLOC_PAIR(1, -38, 0, 0);
        actor->child1->record.field_48 = 1;
        actor->flags |= 0x800;
        goto children_done;
base_pair:
        ALLOC_PAIR(0, 0, 0, 0);
        set_pair_mode(actor, 2);
    }
children_done:
    /* Retained slots participate even when this branch created fewer pairs. */
    cursor = (SupplementChild **)actor;
    end = cursor + 3;
    do {
        if (*cursor) {
            int selected = flag1(actor);
            /* Bit 1 requests selector 38. A request of zero can be varied by the child mode. */
            func_001F0E64(&(*cursor)->record,
                           selected ? 38u : 0u);
        }
        cursor++;
    } while (cursor < end);
}

/* Read the attack rank in D_801CFC8C using the formation row as an unchecked index. */
unsigned char battle_formation_row_to_rank(int index)
{
    return D_801CFC8C[index];
}

/* === Soldier groups and healing === */

/*
 * Count active groups from current HP a and maximum HP b. For b >= 3, let q = floor(b / 3).
 * Nonpositive HP gives zero. Positive HP gives min(3, ceil(a / q)).
 */
s32 battle_count_soldiers_from_hp(s32 a, s32 b) {
    s32 q = b / 3;
    s32 n = 0;
    /*
     * The cap applies after the loop. If b is 0, 1 or 2 and a is positive, the loop never ends.
     */
    while (a > 0) {
        a -= q;
        n++;
    }
    a = 3;
    if (n < 4) {
        a = n;
    }
    return a;
}

/*
 * Return the HP ceiling for b groups with maximum HP a. Exactly three groups receive the entire
 * maximum, including the division remainder. Other counts use b * (a / 3) without a range
 * check.
 */
s32 battle_get_soldier_group_hp_capacity(s32 a, s32 b) {
    s32 q;
    q = a / 3;
    if (b == 3) {
        return a;
    } else {
        return q * b;
    }
}

/* Only secondary class 1 uses the group ceiling when computing an HP gain. */
static __inline__ int is_secondary_class_one(BattleRosterRecord *actor)
{
    if (!actor) return 0;
    return actor->secondary_class_id.word == 1;
}

/*
 * Count surviving groups for healing. With q = floor(max_hp / 3), the second group starts at q
 * + 1 HP and the third at 2 * q + 1. Positive HP requires max_hp >= 3.
 */
static __inline__ int active_groups(int hp, int max_hp)
{
    int third = max_hp / 3;
    int groups = 0;
    int capped;

    while (hp > 0) {
        hp -= third;
        groups++;
    }
    capped = 3;
    if (groups < 4) capped = groups;
    groups = capped;
    return groups;
}

/* Assign the remainder to group three, matching battle_get_soldier_group_hp_capacity. */
static __inline__ int group_capacity(int max_hp, int groups)
{
    int third = max_hp / 3;
    if (groups == 3) return max_hp;
    return third * groups;
}

/*
 * Return min(amount, cap - current HP) without changing the actor. Ordinary actors use max HP.
 * Soldiers can heal only within their surviving groups. The result can be negative if amount is
 * negative or current HP exceeds the cap.
 */
int battle_actor_limit_hp_gain(void *record, int amount)
{
    BattleRosterRecord *actor = record;
    int cap;

    if (is_secondary_class_one(actor)) {
        int max_hp = actor->max_hp;
        /*
         * At max HP 101, HP 33 has ceiling 33, HP 34 has ceiling 66 and HP 67 has ceiling 101.
         * At zero HP the soldier ceiling is zero.
         */
        int groups = active_groups(actor->hp, max_hp);
        cap = group_capacity(max_hp, groups);
    } else {
        cap = actor->max_hp;
    }
    /* Playback adds this limited amount to HP but passes the original amount to the effect. */
    if (cap < actor->hp + amount) amount = cap - actor->hp;
    return amount;
}

/* === Pose bounds and formation searches === */

/* Extract one art flag from the bounds view or return zero for null. */
static __inline__ int bounds_flag(SupplementBoundsRecord *record, int bit)
{
    if (!record) return 0;
    return (record->flags >> bit) & 1;
}

/*
 * Return 38 for primary 0x101. Otherwise find the first command with low byte 1 in selector
 * zero and negate its pose bound low08. The scan assumes a match exists.
 */
int battle_actor_get_pose_y_offset(SupplementBoundsRecord *record)
{
    CombatPoseBounds bounds;
    unsigned char output;
    u32 index = 0;
    u32 result;
    if (record->field_48 == 0x101) return 0x26;
    for (;;) {
        result = func_00204F34(record->field_48, record->field_4C,
                              bounds_flag(record, 10), bounds_flag(record, 8),
                              0, index, &output, 0, 0);
        if ((unsigned char)result == 1) break;
        index++;
    }
    bounds = func_00205378(record->resource, output);
    return (int)(0u - (u32)bounds.low08);
}

/* Find the roster index of the first eligible actor at this formation position. */
s32 battle_roster_find_actor_index_at_position(u32 formation_column, s32 formation_row) {
    s32 actor_index;
    BattleRosterRecord *actor;
    /*
     * Reject cells outside the 3 by 9 grid. A miss returns -1. Only bit 0 excludes an occupied
     * row here, so actors with bits 1 or 12 can still match.
     */
    if (formation_column >= 3 || formation_row < 0) {
        return -1;
    }
    if (formation_row >= 9) {
        return -1;
    }
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (actor != ((void *)0) && !(actor->battle_flags & 1) && actor->formation_column == formation_column && actor->formation_row == formation_row) {
            return actor_index;
        }
    }
    return -1;
}

/*
 * Compare the columns of two actors using the first actor's side. Side zero uses first > second
 * and side one uses first <= second, so ties pass only on side one.
 */
s32 battle_formation_compare_columns_by_side(void *first, void *second) {
    BattleRosterRecord *a = first;
    BattleRosterRecord *b = second;
    s32 r = a->formation_column > b->formation_column;
    if (battle_actor_is_side_one(a)) {
        r = !r;
    }
    return r;
}

/* Return the scene roster index for the supplied actor, or -1. */
s32 battle_roster_find_actor_index(void *actor) {
    s32 actor_index;
    BattleSceneContext *scene;
    if (actor == ((void *)0)) {
        return -1;
    }
    scene = g_battle_scene_context;
    /* Pointer identity also matches the address of an empty slot. */
    for (actor_index = 0; actor_index < 20; actor_index++) {
        if (&scene->roster[actor_index] == actor) {
            return actor_index;
        }
    }
    return -1;
}

/* Return the first eligible actor at this formation position. */
void *battle_roster_find_actor_at_position(u32 formation_column, s32 formation_row) {
    s32 actor_index;
    BattleRosterRecord *actor;
    /*
     * Use the same 3 by 9 bounds and bit 0 exclusion as the index search. Invalid cells and
     * misses return null.
     */
    if (formation_column >= 3 || formation_row < 0) {
        return ((void *)0);
    }
    if (formation_row >= 9) {
        return ((void *)0);
    }
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (actor != ((void *)0) && !(actor->battle_flags & 1) && actor->formation_column == formation_column && actor->formation_row == formation_row) {
            return actor;
        }
    }
    return ((void *)0);
}

/*
 * Return the cached scene tactic at +0x1C0 for side zero. All other inputs, including null,
 * read the side one squad's tactic at +0x17.
 */
s32 battle_actor_get_targeting_tactic(void *record) {
    if (battle_actor_is_side_zero_inline(record)) {
        return *(s32 *)((u8 *)g_battle_scene_context + 0x1C0);
    }
    return g_squad_records[(&g_battle_side0_source)[1].squad_index].field_17;
}

/* === Army records and formation remapping === */

/* Initialize a battle actor from an Army roster member, including experience. */
void battle_roster_init_actor_from_army_member(BattleRosterRecord *actor, s32 member_index)
{
    CharacterRecord56 *army_character;
    s32 secondary_class_id;
    s32 has_secondary_class_one;
    u8 alignment;

    /*
     * Each player row has a 0x34 byte CharacterRecord prefix and four extra bytes. Copy
     * existing stats into the cleared actor and retain an initial alignment for comparison.
     */
    army_character = &g_player_character_records[member_index];
    bzero(actor, sizeof(*actor));
    actor->primary_class_id.word = army_character->record.primary_class_id;
    secondary_class_id = army_character->record.secondary_class_id;
    actor->member_index = member_index;
    actor->secondary_class_id.word = secondary_class_id;
    actor->level = army_character->record.level;
    actor->element = army_character->record.element;
    actor->max_hp = army_character->record.max_hp;
    actor->hp = army_character->record.hp;
    actor->strength = army_character->record.strength;
    actor->vitality = army_character->record.vitality;
    actor->intelligence = army_character->record.intelligence;
    actor->mentality = army_character->record.mentality;
    actor->agility = army_character->record.agility;
    actor->dexterity = army_character->record.dexterity;
    actor->luck = army_character->record.luck;
    alignment = army_character->record.alignment;
    actor->reference_alignment = alignment;
    actor->alignment = alignment;
    actor->equipment_slot_0 = army_character->record.equipment_slot_0;
    actor->equipment_slot_1 = army_character->record.equipment_slot_1;
    actor->equipment_slot_2 = army_character->record.equipment_slot_2;
    actor->equipment_slot_3 = army_character->record.equipment_slot_3;
    actor->fatigue = army_character->record.fatigue;

    if (actor == 0) {
        has_secondary_class_one = 0;
    } else {
        has_secondary_class_one = actor->secondary_class_id.word == 1;
    }
    /* Class 1 ignores stored fatigue. The remaining mappings mirror scenario import. */
    if (has_secondary_class_one) {
        actor->fatigue = 0;
    }
    if (army_character->record.status_flags & 2) {
        actor->battle_flags |= 0x200;
    }
    if (army_character->record.status_flags & 4) {
        actor->battle_flags |= 2;
    }
    /* Experience occupies +0x35 in CharacterRecord56. */
    actor->experience = army_character->experience;
}

/* Dispatch descriptor +0xC0 child pointers up to the secondary count and return 1. */
int battle_scene_run_secondary_child_callbacks(void *descriptor)
{
    int i;
    for (i = 0; i < *(int *)((unsigned char *)g_battle_scene_context + 0x52BC); i++) {
        void *child = ((void **)((unsigned char *)descriptor + 0xC0))[i];
        BattleChildCallback callback = *(BattleChildCallback *)child;
        callback(child);
    }
    return 1;
}

/*
 * Remap the low position byte by angle. The three table intervals are [0.208, 0.375), [0.375,
 * 0.625) and [0.625, 0.791). Outside them return the original byte. Keep the scalar boundaries
 * and both side arrays aligned when changing facing rules.
 */
int battle_formation_remap_position_by_angle(int position, float angle)
{
    u8 index = position;
    double boundary = D_801D05B0;
    if (angle >= boundary) {
        boundary = D_801D05B8;
        if (angle < boundary) return D_801CFC98[index];
    } else {
        boundary = D_801D05C0;
    }
    if (angle >= boundary) {
        boundary = D_801D05C8;
        if (angle < boundary) return D_801CFCA4[index];
    } else {
        boundary = D_801D05D0;
    }
    if (angle >= boundary && angle < D_801D05D8) return D_801CFCB0[index];
    return index;
}

/*
 * Clear the destination and copy the supplied army row, including experience. The builder
 * passes row zero as a soldier template and later substitutes the pool member ID and HP.
 */
static inline void init_actor_from_player_character(BattleRosterRecord *actor,
                                                    CharacterRecord56 *character,
                                                    u32 member_index)
{
    CharacterRecord56 *source = character;
    u8 copied_alignment;
    int secondary_class_id;
    int is_secondary_class_one;

    bzero(actor, sizeof(*actor));
    actor->primary_class_id.word = source->record.primary_class_id;
    secondary_class_id = source->record.secondary_class_id;
    actor->member_index = member_index;
    actor->secondary_class_id.word = secondary_class_id;
    actor->level = source->record.level;
    actor->element = source->record.element;
    actor->max_hp = source->record.max_hp;
    actor->hp = source->record.hp;
    actor->strength = source->record.strength;
    actor->vitality = source->record.vitality;
    actor->intelligence = source->record.intelligence;
    actor->mentality = source->record.mentality;
    actor->agility = source->record.agility;
    actor->dexterity = source->record.dexterity;
    actor->luck = source->record.luck;
    copied_alignment = source->record.alignment;
    actor->reference_alignment = copied_alignment;
    actor->alignment = copied_alignment;
    actor->equipment_slot_0 = source->record.equipment_slot_0;
    actor->equipment_slot_1 = source->record.equipment_slot_1;
    actor->equipment_slot_2 = source->record.equipment_slot_2;
    actor->equipment_slot_3 = source->record.equipment_slot_3;
    actor->fatigue = source->record.fatigue;
    if (!actor) {
        is_secondary_class_one = 0;
    } else {
        is_secondary_class_one = actor->secondary_class_id.word == 1;
    }
    /* Keep this fatigue override and both status translations in step with army import. */
    if (is_secondary_class_one) {
        actor->fatigue = 0;
    }
    if (source->record.status_flags & 2) {
        actor->battle_flags |= 0x200;
    }
    if (source->record.status_flags & 4) {
        actor->battle_flags |= 2;
    }
    actor->experience = source->experience;
}

/* === Leader selection and action bonuses === */

/* Each search observes presence, side, and enable in their original order. */
/*
 * Return the first occupied bit 9 row on the requested side, or null. inverse_side 0 selects
 * side one and 1 selects side zero. Eligibility for a bonus is checked after this search.
 */
static inline BattleRosterRecord *find_peer_leader(int inverse_side)
{
    u8 *base = (u8 *)g_battle_scene_context;
    u8 *scan = base;
    u32 search = 0;
    int search_offset = 0;

    do {
        BattleRosterRecord *peer = 0;
        int side;
        int enabled;

        if (search < 20) {
            int present = ((BattleRosterRecord *)(scan + 0x1C4))->primary_class_id.word;
            if (present) {
                int actor_offset = search_offset + 0x1C4;
                peer = (BattleRosterRecord *)(base + actor_offset);
            }
        }
        if (!peer) {
            side = 0;
        } else {
            /* XOR with 1 inverts the side test. A null row never reaches this expression. */
            side = ((peer->battle_flags >> 8) ^ inverse_side) & 1;
        }
        if (side) {
            if (!peer) {
                enabled = 0;
            } else {
                enabled = (peer->battle_flags >> 9) & 1;
            }
            if (enabled) {
                return peer;
            }
        }
        scan += sizeof(BattleRosterRecord);
        search++;
        search_offset += sizeof(BattleRosterRecord);
    } while ((int)search < 20);

    return 0;
}

/*
 * Grant one extra action from a different leader of secondary class 33 with bits 0 and 1 clear.
 * A rejected first leader ends this attempt. Setup does not revisit earlier actors when another
 * leader appears later.
 */
static inline void apply_peer_attack_bonus(BattleRosterRecord *actor, int inverse_side)
{
    BattleRosterRecord *peer = find_peer_leader(inverse_side);

    if (!peer) {
        return;
    }
    if (actor == peer) {
        return;
    }
    if (peer->secondary_class_id.word != 0x21) {
        return;
    }
    if (peer->battle_flags & 1) {
        return;
    }
    if ((peer->battle_flags >> 1) & 1) {
        return;
    }

    /* Replace the limit with the byte count plus one. This bonus does not stack. */
    actor->action_limit =
        (u8)class_get_row_attack_count(actor->primary_class_id.bytes.low,
                                       actor->secondary_class_id.bytes.low,
                                       battle_formation_row_to_rank(actor->formation_row) & 0xFF) + 1;
}

/* Queue submission consumes the pointer slots, not their target objects. */
/* Append each nonnull child to its own list for the supplied pair index. */
static inline void submit_actor_child_slot(BattleRosterRecord *actor, int slot_index)
{
    if (actor->primary_children[slot_index]) {
        battle_scene_append_primary_node(actor->primary_children[slot_index]);
    }
    if (actor->secondary_children[slot_index]) {
        battle_scene_append_secondary_node(actor->secondary_children[slot_index]);
    }
}

/* Return the occupied actor at the supplied byte offset if index is below 20, else null. */
static inline BattleRosterRecord *scene_actor(u32 index, int offset)
{
    u8 *scene;

    if (index >= 20) {
        return 0;
    }
    scene = (u8 *)g_battle_scene_context;
    if (!((BattleRosterRecord *)(scene + offset + 0x1C4))->primary_class_id.word) {
        return 0;
    }
    return (BattleRosterRecord *)(scene + (offset + 0x1C4));
}

/* Keep the ordinal conversion: it retains GCC's unused predicate slot while
 * the zero-based caller counter shares its register with the later scans. */
/* The resource pass supplies visits 1 through 20 with a separate byte offset. */
static inline BattleRosterRecord *scene_actor_ordinal(u32 visit, int offset)
{
    u8 *scene;

    visit--;
    if (visit >= 20) {
        return 0;
    }
    scene = (u8 *)g_battle_scene_context;
    if (!((BattleRosterRecord *)(scene + offset + 0x1C4))->primary_class_id.word) {
        return 0;
    }
    return (BattleRosterRecord *)(scene + (offset + 0x1C4));
}

/* Adjacent half-open bands reuse the boundary already loaded on that path. */
/*
 * Use the side's angle and boundary pairs to choose a permutation of the input token. Angles
 * outside all three intervals preserve the input.
 */
static inline u8 remap_formation_token(float position, u8 input, const double *bands)
{
    double boundary = bands[0];

    if (position >= boundary) {
        boundary = bands[1];
        if (position < boundary) {
            return D_801CFC98[input];
        }
    } else {
        boundary = bands[2];
    }

    if (position >= boundary) {
        boundary = bands[3];
        if (position < boundary) {
            return D_801CFCA4[input];
        }
    } else {
        boundary = bands[4];
    }

    if (position >= boundary && position < bands[5]) {
        return D_801CFCB0[input];
    }

    return input;
}

/* Return the column within the three entries of a formation row. */
static inline u8 token_column(u8 token)
{
    return (u32)token % 3;
}

/* Return the row before applying the side zero reflection. */
static inline u8 token_row(u8 token)
{
    return (u32)token / 3;
}

/* Read the imported leader bit for the soldier setup mode. Null returns zero. */
static inline int actor_has_flag_9_inline(BattleRosterRecord *actor)
{
    if (!actor) {
        return 0;
    }
    return (actor->battle_flags >> 9) & 1;
}

/* === Building the two sides === */

/*
 * Build the scene roster in squad slot order, side one first. A nonzero selector admits zero HP
 * characters. Soldiers always require nonzero pool HP. Both passes submit child pairs as they
 * go, then prepare resources, apply initial status and advance poses.
 */
void battle_roster_build_scene_actors(int selector)
{
    /*
     * The resource pass scans 20 actor slots but has room for only 18 distinct entries.
     * Insertion has no separate capacity test.
     */
    int sources[18];
    int contexts[18];
    u32 resources[18];
    int variants[18];
    int flag10s[18];
    int flag8s[18];
    int leadership_latch;
    int actor_count;
    int slot;
    int index;
    BattleRosterRecord *actor;
    SquadRecord *squad;
    CharacterRecord *member_record;
    BattleSoldierPool *soldier_pool;
    /* The member index, resource count and final roster counter reuse one word.
     * Keep the separate byte load for the character initializer argument. */
    u32 member_index_or_count;
    u8 token;
    u32 actor_or_resource_index;

    /* The primary list runs the root callback to dispatch the secondary children. */
    g_battle_scene_context->root_node.callback = battle_scene_run_secondary_child_callbacks;
    g_battle_scene_context->root_node.coord_x = -0x11D0;
    g_battle_scene_context->root_node.coord_y = -0x11D0;
    g_battle_scene_context->root_node.coord_z = -0x11D0;
    battle_scene_append_primary_node(&g_battle_scene_context->root_node);
    actor_count = 0;
    leadership_latch = 0;

    /* Terrain zero skips side one entirely. Side zero is processed in either case. */
    if (g_battle_clash_descriptor.terrain) {
        for (slot = 0; slot < 5; slot++) {
            u8 squad_index = g_battle_clash_descriptor.side1.squad_index;
            u8 member_index;
            u8 member_index_arg;

            squad = &g_squad_records[squad_index];
            member_index = squad->members[slot];
            if (member_index) {
                float position;

                actor = &g_battle_scene_context->roster[actor_count];
                /*
                 * Squad index selects the data source on either side. Indices below 30 use
                 * player records and the player pool.
                 */
                if (squad_index < 30) {
                    member_record = &g_player_character_records[member_index].record;
                    soldier_pool = &g_player_soldier_pool;
                } else {
                    member_record = &g_scenario_character_records[member_index];
                    soldier_pool = &g_scenario_soldier_pool;
                }

                position = g_battle_clash_descriptor.side1.angle;
                token = remap_formation_token(position, squad->positions[slot], SIDE1_REMAP_BANDS);
                member_index_arg = squad->members[slot];
                member_index_or_count = member_index_arg;
                /* Member zero is empty. IDs 1 through 99 select characters directly. */
                if (member_index_or_count < 100) {
                    if ((member_record->hp != 0) | (selector != 0)) {
                        if (g_battle_clash_descriptor.side1.squad_index < 30) {
                            init_actor_from_player_character(
                                actor, &g_player_character_records[member_index_or_count], member_index_or_count);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, member_index_arg);
                        }
                        /*
                         * When +0x6084 is clear, discard petrified actors and reuse the
                         * destination slot.
                         */
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            bzero(actor, sizeof(*actor));
                            continue;
                        }
                        /*
                         * These three side one primary classes bypass angle remapping for
                         * characters.
                         */
                        if (actor->primary_class_id.word == 0x87 ||
                            actor->primary_class_id.word == 0x88 ||
                            actor->primary_class_id.word == 0xA1) {
                            token = squad->positions[slot];
                        }
                        /*
                         * Set side bit 8 and art bit 10, then use the token without reflection.
                         */
                        actor->battle_flags |= 0x500;
                        actor->formation_column = token_column(token);
                        actor->formation_row = token_row(token);
                        battle_roster_setup_actor_at_formation_position(actor, 0);
                        apply_peer_attack_bonus(actor, 0);
                        /*
                         * For 0x87, submit the first row now and build another at the same
                         * cell. The second import always uses the scenario table, even for a
                         * player squad.
                         */
                        if (actor->primary_class_id.word == 0x87) {
                            for (index = 0; index < 3; index++) {
                                submit_actor_child_slot(actor, index);
                            }
                            actor_count++;
                            actor = &g_battle_scene_context->roster[actor_count];
                            battle_roster_init_actor_from_scenario_member(actor, squad->members[slot]);
                            actor->formation_column = token_column(token);
                            actor->formation_row = token_row(token);
                            battle_roster_setup_actor_at_formation_position(actor, 1);
                            /*
                             * The additional row starts with no actions. The following leader
                             * test sees this row.
                             */
                            actor->action_limit = 0;
                            actor->actions_used = 0;
                        }
                        /*
                         * A leader with leadership byte 2 changes the setup mode of later
                         * soldiers on this side. This is independent of the class 33 action
                         * bonus.
                         */
                        if (actor_has_flag_9_inline(actor) &&
                            (class_get_leadership(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low) & 0xFF) == 2) {
                            leadership_latch = 1;
                        }
                    }
                } else {
                    /*
                     * The 120 pool slots correspond to IDs 100 through 219. No upper bound is
                     * checked here. Row zero supplies the common stats and equipment.
                     */
                    if (soldier_pool->hp[member_index_or_count - 100]) {
                        if (g_battle_clash_descriptor.side1.squad_index < 30) {
                            init_actor_from_player_character(actor, &g_player_character_records[0], 0);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, 0);
                        }
                        /*
                         * This exclusion checks the template before pool status can set battle
                         * bit 1.
                         */
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            bzero(actor, sizeof(*actor));
                            continue;
                        }
                        actor->battle_flags |= 0x500;
                        actor->formation_column = token_column(token);
                        actor->formation_row = token_row(token);
                        actor->member_index = squad->members[slot];
                        /* Current HP belongs to the pool slot. All slots share one maximum. */
                        actor->hp = soldier_pool->hp[actor->member_index - 100];
                        actor->max_hp = soldier_pool->max_hp;
                        if (soldier_pool->status_flags[actor->member_index - 100] & 4) {
                            actor->battle_flags |= 2;
                        }
                        battle_roster_setup_actor_at_formation_position(actor, leadership_latch);
                        apply_peer_attack_bonus(actor, 0);
                    }
                }
                /*
                 * A failed HP test still reaches submission and consumes a roster slot. On a
                 * cleared scene this leaves a hole. The explicit continue paths skip both
                 * steps.
                 */
                for (index = 0; index < 3; index++) {
                    submit_actor_child_slot(actor, index);
                }
                actor_count++;
            }
        }
    }

    {
        /* Continue after the side one rows, but start a fresh leadership test for side zero. */
        int roster_index = actor_count;
        leadership_latch = 0;

        for (slot = 0; slot < 5; slot++) {
            u8 squad_index = g_battle_clash_descriptor.side0.squad_index;
            u8 member_index;
            u8 member_index_arg;

            squad = &g_squad_records[squad_index];
            member_index = squad->members[slot];
            if (member_index) {
                float position;

                /* Session bit 15 admits only squad slot zero, even when that slot is empty. */
                if (D_80197B60 & 0x8000) {
                    if (slot != 0) {
                        continue;
                    }
                }
                actor = &g_battle_scene_context->roster[roster_index];
                if (squad_index < 30) {
                    member_record = &g_player_character_records[member_index].record;
                    soldier_pool = &g_player_soldier_pool;
                } else {
                    member_record = &g_scenario_character_records[member_index];
                    soldier_pool = &g_scenario_soldier_pool;
                }

                position = g_battle_clash_descriptor.side0.angle;
                token = remap_formation_token(position, squad->positions[slot], SIDE0_REMAP_BANDS);
                member_index_arg = squad->members[slot];
                member_index_or_count = member_index_arg;
                if (member_index_or_count < 100) {
                    if ((member_record->hp != 0) | (selector != 0)) {
                        if (g_battle_clash_descriptor.side0.squad_index < 30) {
                            init_actor_from_player_character(
                                actor, &g_player_character_records[member_index_or_count], member_index_or_count);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, member_index_arg);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            bzero(actor, sizeof(*actor));
                            continue;
                        }
                        /*
                         * Clear side and art bits together. Reflect the remapped column about 1
                         * and row about 4. There is no special primary class exception in this
                         * pass.
                         */
                        actor->battle_flags &= ~0x500;
                        actor->formation_column = 2 - token_column(token);
                        actor->formation_row = 8 - token_row(token);
                        battle_roster_setup_actor_at_formation_position(actor, 0);
                        apply_peer_attack_bonus(actor, 1);
                        if (actor_has_flag_9_inline(actor) &&
                            (class_get_leadership(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low) & 0xFF) == 2) {
                            leadership_latch = 1;
                        }
                    }
                } else {
                    /* Follow the same pool HP gate and row zero template rule for side zero. */
                    if (soldier_pool->hp[member_index_or_count - 100]) {
                        if (g_battle_clash_descriptor.side0.squad_index < 30) {
                            init_actor_from_player_character(actor, &g_player_character_records[0], 0);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, 0);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            bzero(actor, sizeof(*actor));
                            continue;
                        }
                        actor->battle_flags &= ~0x500;
                        actor->formation_column = 2 - token_column(token);
                        actor->formation_row = 8 - token_row(token);
                        actor->member_index = squad->members[slot];
                        actor->hp = soldier_pool->hp[actor->member_index - 100];
                        actor->max_hp = soldier_pool->max_hp;
                        /*
                         * Pool petrification is added after testing the template, just as on
                         * side one.
                         */
                        if (soldier_pool->status_flags[actor->member_index - 100] & 4) {
                            actor->battle_flags |= 2;
                        }
                        /*
                         * The latch affects soldier pose mode. The peer scan below sets the
                         * action bonus.
                         */
                        battle_roster_setup_actor_at_formation_position(actor, leadership_latch);
                        apply_peer_attack_bonus(actor, 1);
                    }
                }
                for (index = 0; index < 3; index++) {
                    submit_actor_child_slot(actor, index);
                }
                roster_index++;
            }
        }
    }

    /* Reuse the member counter for the number of distinct resource requests. */
    member_index_or_count = 0;
    {
        int sort_offset = 0;

        for (actor_or_resource_index = 0; actor_or_resource_index < 20;
             actor_or_resource_index++, sort_offset += sizeof(BattleRosterRecord)) {
            actor = scene_actor_ordinal(actor_or_resource_index + 1U, sort_offset);
            if (actor) {
                u32 key;
                u32 shift;
                int context;
                int variant;
                int flag10;
                int flag8;

                variant = equipment_find_weapon(actor->equipment_slot_0, actor->equipment_slot_1,
                                                actor->equipment_slot_2, actor->equipment_slot_3) & 0xFFFF;
                flag8 = (actor->battle_flags >> 8) & 1;
                flag10 = (actor->battle_flags >> 10) & 1;
                /*
                 * Deduplicate by primary word, weapon ID and both flags. The secondary word is
                 * saved but does not participate in this comparison.
                 */
                for (index = 0; index < member_index_or_count; index++) {
                    if (actor->primary_class_id.word == sources[index] && variant == variants[index] &&
                        flag10 == flag10s[index] && flag8 == flag8s[index]) {
                        break;
                    }
                }
                if (index < member_index_or_count) {
                    continue;
                }

                /*
                 * Sort by body resource key, inserting after equal keys. Keep all six arrays
                 * aligned.
                 */
                key = func_002015C8(actor->primary_class_id.word, actor->secondary_class_id.word, flag10, flag8);
                for (index = 0; index < member_index_or_count; index++) {
                    if (key < resources[index]) {
                        break;
                    }
                }
                for (shift = member_index_or_count; index < shift; shift--) {
                    sources[shift] = sources[shift - 1];
                    contexts[shift] = contexts[shift - 1];
                    resources[shift] = resources[shift - 1];
                    variants[shift] = variants[shift - 1];
                    flag10s[shift] = flag10s[shift - 1];
                    flag8s[shift] = flag8s[shift - 1];
                }
                sources[shift] = actor->primary_class_id.word;
                context = actor->secondary_class_id.word;
                member_index_or_count++;
                resources[shift] = key;
                variants[shift] = variant;
                flag10s[shift] = flag10;
                flag8s[shift] = flag8;
                contexts[shift] = context;
            }
        }
    }

    /* With no resources, skip the initial status and pose passes as well. */
    if (member_index_or_count) {
        actor_or_resource_index = 0;
        while (actor_or_resource_index < member_index_or_count) {
            u32 run = 1;

            /* Retail compares run with the total count even after actorIndex advances. */
            while (run < member_index_or_count &&
                   resources[actor_or_resource_index + run] == resources[actor_or_resource_index]) {
                run++;
            }
            /*
             * The run test can read beyond the populated prefix. Submission passes bit 8 before
             * bit 10, reversing their order in the key lookup.
             */
            func_00207658(sources + actor_or_resource_index, contexts + actor_or_resource_index,
                          flag8s + actor_or_resource_index, flag10s + actor_or_resource_index,
                          variants + actor_or_resource_index, run);
            actor_or_resource_index += run;
        }

        /* Prepare handle 5 for status children, then load the separate class lookup tables. */
        func_002073CC(5, 0);
        battle_load_lookup_tables();

        {
            int policy_offset;
            BattleRosterRecord *policy_actor;

            member_index_or_count = 0;
            policy_offset = 0;
            do {
                policy_actor = scene_actor(member_index_or_count, policy_offset);
                /*
                 * Exclude battle bit 1. Immunity selector 4 tests mask 0x02 at either class ID
                 * minus one in the class immunity table.
                 */
                if (policy_actor && !((policy_actor->battle_flags >> 1) & 1) &&
                    !battle_class_has_status_immunity(policy_actor->primary_class_id.word, policy_actor->secondary_class_id.word, 4)) {
                    int side = battle_actor_is_side_zero(policy_actor);
                    BattleSideSource *side_setup = &g_battle_side1_source;

                    if (side) {
                        side_setup--;
                    }
                    /*
                     * Side source 0x02 sets actor flag 0x04. Apply the active pose priority
                     * immediately.
                     */
                    if (side_setup->flags & 2) {
                        policy_actor->battle_flags |= 4;
                        func_0020FC7C(policy_actor);
                    }
                }
                member_index_or_count++;
                policy_offset += sizeof(BattleRosterRecord);
            } while ((int)member_index_or_count < 20);
        }

        battle_free_lookup_tables();

        {
            int update_offset;
            BattleRosterRecord *update_actor;

            actor_or_resource_index = 0;
            update_offset = 0;
            do {
                update_actor = scene_actor(actor_or_resource_index, update_offset);
                if (update_actor) {
                    /*
                     * Advance each occupied actor's pose scripts ten times before regular
                     * updates.
                     */
                    index = 0;
                    do {
                        battle_actor_advance_child_poses(update_actor);
                        index++;
                    } while (index < 10);
                }
                actor_or_resource_index++;
                update_offset += sizeof(BattleRosterRecord);
            } while ((int)actor_or_resource_index < 20);
        }
    }
}

/* === Effect storage and child updates === */

/*
 * Allocate 16 effect nodes, chain their indices in ascending order and start both active ends
 * at 0xFFFF. The free list begins at zero and also ends at 0xFFFF.
 */
void battle_effect_init_pool(void) {
    Node20B *n;
    s32 i;
    D_801D0834 = 16;
    /* The 0x8E0 bytes cover 16 nodes of 0x84 bytes plus the 0xA0 bytes at D_801D0708. */
    n = resource_alloc(0x8E0);
    D_801D0824 = n;
    g_battle_effect_pool = n;
    D_801D0708 = n + D_801D0834;
    for (i = 0; i < D_801D0834; i++) {
        n[i].c = 0;
        n[i].b = 0xFFFF;
        n[i].a = 0xFFFF;
    }
    for (i = 0; i < D_801D0834 - 1; i++) {
        g_battle_effect_pool[i].next = i + 1;
    }
    g_battle_effect_pool[i].next = 0xFFFF;
    bzero(D_801D0708, 0xA0);
    g_battle_effect_free_head = 0;
    g_battle_effect_active_tail = 0xFFFF;
    g_battle_effect_active_head = 0xFFFF;
}

/* Release the combined allocation through its saved base. The globals retain their values. */
void battle_effect_free_pool(void) {
    resource_free(D_801D0824);
}

/*
 * Initialize and return the supplied effect. Store XYZ as current and initial coordinates and
 * scale each input by 30. Start with the scene color and a white second color.
 */
void *battle_effect_init_position(EffectPosition *effect, int kind, int x, int y, int z)
{
    effect->kind = kind;
    effect->position[0] = effect->initial[0] = x;
    effect->position[2] = effect->initial[2] = z;
    effect->position[1] = effect->initial[1] = y;
    effect->scaled[0] = x * 30;
    effect->scaled[2] = z * 30;
    effect->scaled[1] = y * 30;
    effect->color[0] = func_001FFBFC();
    effect->color[1] = func_001FFCC8();
    effect->color[2] = func_001FFDA4();
    effect->second_color[2] = 255;
    effect->second_color[1] = 255;
    effect->second_color[0] = 255;
    effect->flag = 0;
    return effect;
}

/*
 * Take the first free child from the 80 records at scene +0x1524. Clear it and initialize its
 * handle, position, scaled coordinates and tint. Exhaustion spins indefinitely.
 */
static inline SupplementChild *func_0020F2A8(s32 handle, s32 x, s32 y, s32 z) {
    u32 i;
    SupplementChild *child;

    for (i = 0; i < 80; i++) {
        if (((SupplementChild *)g_battle_scene_context->field_1524)[i].handle == 0) {
            break;
        }
    }
    while (i >= 80) {
    }
    child = &((SupplementChild *)g_battle_scene_context->field_1524)[i];
    bzero(child, sizeof(SupplementChild));
    child->handle = handle;
    /* The two coordinate triples retain halfwords. The scaled words use the full inputs. */
    child->x = child->x_28 = x;
    child->z = child->z_2C = z;
    child->y = child->y_2A = y;
    child->scaled_x = x * 0x1E;
    child->scaled_z = z * 0x1E;
    child->scaled_y = y * 0x1E;
    child->tint.bytes[2] = func_001FFBFC();
    child->tint.bytes[3] = func_001FFCC8();
    child->tint.bytes[4] = func_001FFDA4();
    child->tint.bytes[7] = 0xFF;
    child->tint.bytes[6] = 0xFF;
    child->tint.bytes[5] = 0xFF;
    child->tint.bytes[1] = 0;
    return child;
}

/*
 * Advance each occupied actor's poses and mirror the primary state to paired children. Update
 * tint counters, clear expired color offsets and release finished status children. Increment
 * scene +0x6080 once per call.
 */
void func_0020F3D4(void)
{
    int roster_byte_offset;
    unsigned int actor_index;
    unsigned int clearIndex;
    unsigned char *actor;
    BattleSceneContext *scene_bytes;
    unsigned char *clear_primary_child;
    unsigned char *child;
    unsigned char *secondary_child;
    unsigned char **primary_slot;
    unsigned char **clear_primary_slot;
    unsigned int value;
    int count;

    actor_index = 0;
    roster_byte_offset = 0;
    do {
        actor = 0;
        if (actor_index < 20U) {
            value = (unsigned int)g_battle_scene_context;
            if (((BattleRosterRecord *)((unsigned char *)value + roster_byte_offset + 0x1C4))->primary_class_id.word != 0) {
                actor = (unsigned char *)value + (roster_byte_offset + 0x1C4);
            }
        }
        if (actor != 0) {
            battle_actor_advance_child_poses(actor);
            primary_slot = (unsigned char **)actor;
            do {
                child = *primary_slot;
                if (child != 0) {
                    /*
                     * The partner sits three pointers later. Copy 20 words starting at pose
                     * offset +0x44.
                     */
                    secondary_child = primary_slot[3];
                    if (secondary_child != 0) {
                        *(Func0020F3D4Block *)(secondary_child + 0x44) =
                            *(Func0020F3D4Block *)(child + 0x44);
                    }
                    child = *primary_slot;
                    if (child != 0) {
                        /*
                         * Raise +0x36 only while below +0x37. The two extra children use the
                         * same rule.
                         */
                        value = child[0x36];
                        if (value < child[0x37]) {
                            child[0x36] = value + 1;
                        }
                    }
                }
                primary_slot++;
            } while (primary_slot < (unsigned char **)(actor + 0xC));

            child = ((unsigned char **)actor)[6];
            if (child != 0) {
                value = child[0x36];
                if (value < child[0x37]) {
                    child[0x36] = value + 1;
                }
            }
            child = ((unsigned char **)actor)[7];
            if (child != 0) {
                value = child[0x36];
                if (value < child[0x37]) {
                    child[0x36] = value + 1;
                }
            }

            /*
             * Only a transition to zero clears the three signed color offsets on each primary.
             */
            count = *(int *)(actor + 0xA0);
            if (count != 0) {
                count--;
                *(int *)(actor + 0xA0) = count;
                if (count == 0) {
                    clearIndex = 0;
                    clear_primary_slot = (unsigned char **)actor;
                    do {
                        clear_primary_child = *clear_primary_slot;
                        clearIndex++;
                        if (clear_primary_child != 0) {
                            *(short *)(clear_primary_child + 0x32) = 0;
                            *(short *)(clear_primary_child + 0x30) = 0;
                            *(short *)(clear_primary_child + 0x2E) = 0;
                        }
                        clear_primary_slot++;
                    } while (clearIndex < 3U);
                }
            }

            /*
             * A zero selector at child +0x48 releases the handle at +0x18 and unlinks the
             * extra.
             */
            child = ((unsigned char **)actor)[6];
            if (child != 0 && *(short *)(child + 0x48) == 0) {
                *(int *)(child + 0x18) = 0;
                ((unsigned char **)actor)[6] = 0;
            }
            child = ((unsigned char **)actor)[7];
            if (child != 0 && *(short *)(child + 0x48) == 0) {
                *(int *)(child + 0x18) = 0;
                ((unsigned char **)actor)[7] = 0;
            }
        }
        actor_index++;
        roster_byte_offset += 0xF8;
    } while ((int)actor_index < 20);

    scene_bytes = g_battle_scene_context;
    scene_bytes->field_6080++;
}

/* === Resource loading === */

/*
 * Read resource id and return its unpacked buffer. Release the temporary input on either path.
 */
void *battle_load_resource_by_id(s32 id) {
    s32 size = resource_read_header_size(id);
    u8 *raw = resource_alloc_tree_scan(size);
    void *out;
    resource_dma_read(raw, id);
    /*
     * Bytes 2 through 4 identify the one request archive path. Otherwise size the output from
     * the input header and decode into a fresh allocation.
     */
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveInput arc = D_801D0640.input;
        ResourceArchiveRequest req = D_801D0640.request;
        arc.buffer = raw;
        arc.size = size;
        boot_resource_archive_load_many(&arc, &req, 1);
        out = req.buffer;
    } else {
        out = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(out, raw);
    }
    resource_free(raw);
    return out;
}

/*
 * Read id as a table of signed resource keys, select index[k] and release the index buffer.
 * Load and unpack the selected resource as above. The caller supplies a valid k.
 */
void *battle_load_indexed_resource(s32 id, s32 k) {
    s32 *index = resource_alloc_tree_scan(resource_read_header_size(id));
    s32 size;
    u8 *raw;
    void *out;
    raw = (u8 *)index;
    resource_dma_read(raw, id);
    {
        s32 e = index[k];
        resource_free(raw);
        size = resource_read_header_size(e);
        raw = resource_alloc_tree_scan(size);
        resource_dma_read(raw, e);
    }
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveInput arc = D_801D0640.input;
        ResourceArchiveRequest req = D_801D0640.request;
        arc.buffer = raw;
        arc.size = size;
        boot_resource_archive_load_many(&arc, &req, 1);
        out = req.buffer;
    } else {
        out = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(out, raw);
    }
    resource_free(raw);
    return out;
}

/* === Action eligibility and squad items === */

/*
 * Return 1 if either side has no occupied actor with (battle_flags & 0x1003) == 0. The test
 * excludes bits 0, 1 and 12 independently of HP, other status bits and actions remaining.
 */
s32 battle_roster_either_side_has_no_eligible_actors(void) {
    s32 enemy = 0;
    s32 player = 0;
    s32 actor_index;
    BattleRosterRecord *u;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        u = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_absent_or_has_flag_0(u)) {
            continue;
        }
        if (battle_actor_has_flag_12(u)) {
            continue;
        }
        if (battle_actor_has_flag_1(u)) {
            continue;
        }
        if (battle_actor_is_side_zero_inline(u)) {
            player++;
        } else {
            enemy++;
        }
    }
    return (player == 0) | (enemy == 0);
}

/*
 * Stop if either side lacks eligible actors or if all eligible actors have reached their
 * limits. With both sides present, a single unused action on either side returns zero.
 */
s32 battle_roster_should_stop_actions(void) {
    s32 actor_index;
    BattleRosterRecord *u;
    if (battle_roster_either_side_has_no_eligible_actors()) {
        return 1;
    }
    for (actor_index = 0; actor_index < 20; actor_index++) {
        u = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_absent_or_has_flag_0(u)) {
            continue;
        }
        if (battle_actor_has_flag_1(u)) {
            continue;
        }
        if (battle_actor_has_flag_12(u)) {
            continue;
        }
        /* Equality spends the last action. A count above the limit also fails this test. */
        if (u->actions_used < u->action_limit) {
            return 0;
        }
    }
    return 1;
}

/*
 * Return 1 on the first matching item ID in the side zero squad's ten slots, else zero. Zero is
 * compared like any other ID. The search neither consumes the item nor reads stock.
 */
s32 battle_side_zero_squad_has_item(s32 id) {
    SquadRecord *sq = &g_squad_records[g_battle_side0_source.squad_index];
    s32 i;
    /*
     * Callers assign the effects. Item 29 doubles the XP subtotal and base separately in
     * func_002190AC. The promotion path uses item 25 to flip the low gender bit when choosing
     * the replacement class.
     */
    for (i = 0; i < 10; i++) {
        if (sq->items[i] == id) {
            return 1;
        }
    }
    return 0;
}

/* === Status child selection === */

/*
 * Replace the two extra children with handle 5 effects. Copy the first primary's tint to each
 * and request consecutive selectors starting at kind. This requires child0.
 */
void func_0020FA04(void *unit, s32 kind) {
    SupplementActor *actor = unit;
    SupplementChild *child;

    /* Clear old handles first so both slots can be reused by the allocator. */
    if (actor->child_18) {
        actor->child_18->handle = 0;
    }
    if (actor->child_1C) {
        actor->child_1C->handle = 0;
    }
    /* Unit size 2 moves both requests to the set 12 selectors higher. */
    if ((u8)class_get_unit_size((u8)actor->primary_class_id, (u8)actor->secondary_class_id) == 2) {
        kind += 12;
    }

    child = func_0020F2A8(5, 0, 0, 0);
    child->field_14 = 0;
    child->field_34 = 0xFF;
    child->actor = actor;
    child->record.field_48 = 0;
    child->primary = child;
    child->record.field_00 = child->handle;
    child->tint = actor->child0->tint;
    actor->child_18 = child;
    func_001F0E64(&child->record, kind);

    child = func_0020F2A8(5, 0, 0, 0);
    child->field_14 = 0;
    child->field_34 = 0xFF;
    child->actor = actor;
    child->record.field_48 = 0;
    child->primary = child;
    child->record.field_00 = child->handle;
    child->tint = actor->child0->tint;
    actor->child_1C = child;
    func_001F0E64(&child->record, kind + 1);
}

/* Return the requested battle flag as a boolean, or zero for null. */
static __inline__ int roster_flag(BattleRosterRecord *actor, int bit)
{
    if (!actor) return 0;
    return (actor->battle_flags >> bit) & 1;
}

/*
 * Select the first active status in priority order 0x08, 0x04, 0x10. Their extra selector bases
 * are 9, 5 and 1. Request the corresponding pose on every existing primary. Null or no matching
 * flags leaves the children alone.
 */
void func_0020FC7C(BattleRosterRecord *actor)
{
    u32 child_pose_selector = 0;
    int action_code = 0;
    u32 child_index;
    if (roster_flag(actor, 3)) {
        action_code = 9;
        child_pose_selector = 0x20;
    } else if (!roster_flag(actor, 3) && roster_flag(actor, 2)) {
        action_code = 5;
        child_pose_selector = 0x22;
    } else if (!roster_flag(actor, 3) && !roster_flag(actor, 2) && roster_flag(actor, 4)) {
        action_code = 1;
        /* Selector zero still passes through the primary child's mode rules. */
        child_pose_selector = 0;
    }
    if (action_code) {
        func_0020FA04(actor, action_code);
        for (child_index = 0; child_index < 3; child_index++) {
            void *child = actor->primary_children[child_index];
            if (child) {
                func_001F0E64((struct Func001F0E64Record *)((unsigned char *)child + 0x44), child_pose_selector);
            }
        }
    }
}

/* === Formation angle constants === */

/* Define these after use so KMC loads the named constants directly. */
static const double D_801D05B0 = 0.208;
static const double D_801D05B8 = 0.375;
static const double D_801D05C0 = 0.375;
static const double D_801D05C8 = 0.625;
static const double D_801D05D0 = 0.625;
static const double D_801D05D8 = 0.791;
static const double SIDE1_REMAP_BANDS[6] = { 0.208, 0.375, 0.375, 0.625, 0.625, 0.791 };
static const double SIDE0_REMAP_BANDS[6] = { 0.208, 0.375, 0.375, 0.625, 0.625, 0.791 };
static const ResourceArchiveTemplate D_801D0640 = { { 0 } };
