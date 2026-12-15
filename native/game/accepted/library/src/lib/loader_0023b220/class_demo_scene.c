/*
 * Run the class demonstration selected by boot state 12.
 * Cycle through eleven class entries, coordinate the display and attack
 * tasks, and handle drawing, early exit and cleanup.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/battle_callbacks.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_scene.h"
#include "game/class_field_lookups.h"
#include "game/cold_boot_task.h"
#include "game/combat_draw_commands.h"
#include "game/combat_selector.h"
#include "game/scene_projection.h"
#include "game/sound_channel.h"
#include "game/sound_channel_table.h"

typedef struct {
    BattleRosterRecord *actors[3];
    Task23 *child;
    s16 first, index;
    u8 leadClass, otherClass;
    s16 phase, timer;
} Sequence;

typedef struct {
    u32 words[20];
} ChildPose;

typedef struct {
    u8 pad_00[0x18];
    void *field_18;
    u8 pad_1C[0x12];
    s16 field_2E, field_30, field_32, field_34;
    u8 pad_36[0xE];
    ChildPose pose;
    u8 pad_94[0x28];
    void *allocation;
} SequenceChild;

typedef struct {
    void *p0;
    void *p1;
    u8 (*mtx)[0x40];
    void *p3;
    u8 (*vtx)[0x10];
} FbSet241;

extern u8 D_801CEAAC;
extern u8 D_801CEAAD;
extern u8 D_801CEAAE;
extern int D_801CEDFC[6];
extern u8 D_801F0404[];
extern u8 D_801F0410[];
extern u8 D_801F041C[];
extern s32 D_801F0400;
extern SoundChannel g_bgm_sound_channel;
extern u8 D_80187C59[];
extern u16 D_800E8100;
extern u8 D_801CEAAB;
extern s32 D_801CEAB0;
extern f32 D_801CE8EC;
extern f32 D_801CE8F0;
extern f32 D_801CE8F4;

static f32 D_801F0540;
static f32 D_801F0544;
static f32 D_801F0548;

static const u32 D_801F051C;
static const double D_801F0520 __attribute__((aligned(4)));
static const double D_801F0528 __attribute__((aligned(4)));

extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern u8 (*D_801969B0)[0x40];
extern u8 (*D_80197178)[0x10];
extern const s16 D_801F0440[][4];

void *battle_roster_lookup_actor(u32 i);
void battle_actor_create_child_pair(u8 *, int, int, int, int);
int battle_actor_secondary_class_is_10_25_or_123(void *);
int battle_roster_find_actor_index(void *);
s32 func_002015C8(s32, s32, s32, s32);
s32 battle_formation_column_to_world_z(s32);
s32 battle_formation_row_to_world_x(s32);
int rand(void);
int battle_scene_run_secondary_child_callbacks(void *descriptor);
void func_0003fd74(SoundChannel *, int);
void battle_scene_append_primary_node(void *), func_001F0F90(void *), battle_scene_append_secondary_node(void *), battle_scene_remove_secondary_node(void *),
    battle_actor_advance_child_poses(void *);
void func_00204F24(void), func_00204F2C(void), func_00205220(void), func_00205228(void);
void func_00205760(int), func_002057A0(void), func_002057DC(void);
void battle_actor_prepare_class_poses(u8 *, int);
void func_0023D888(void), func_0023E674(void), func_0023EC00(void);
int func_0023E708(void), func_0023EC2C(void), func_0023ECC8(void);
void func_0023F20C(void), func_0023F760(void);
int func_0023F224(void);
void func_002401C8(u8), func_00240720(u8 *);
void func_00240EB0(void), func_00240FF0(void);
void *resource_free(void *);
s32 func_00240F50(void);
s32 func_00240F98(void);
void func_0023B4BC(void);
void func_0023FF6C(void);
void func_0023DC6C(void);
void func_0023F604(void);
void func_0025FCB4(void);
void battle_scene_sort_draw_queue(void);
void *resource_alloc(u32 bytes);
void battle_art_load_scene_tables(void);
void func_002410A0(void);
void func_0023B3E0(void);
void func_0025FBE0(void);
void battle_art_free_scene_tables(void);
void func_0025FC48(void);
void battle_scene_release_cached_resources(void);
void func_0023B498(void);
void func_0024128C(void);
void func_002071F4(void);
void battle_scene_tick_resource_caches(void);
void func_0023DAA4(void);
void func_001F8A54(void);
void func_001F3790(void);
void func_0023F778(void);
void func_00240EC8(void);

static void func_00241610(u8 alpha) {
    if (alpha == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, COMBAT_DRAW_FIELD(D_801CEAAC, 24, 8) |
                                 COMBAT_DRAW_FIELD(D_801CEAAD, 16, 8) |
                                 COMBAT_DRAW_FIELD(D_801CEAAE, 8, 8) | alpha);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(319 << 2, 12, 12) |
                                 COMBAT_DRAW_FIELD(239 << 2, 0, 12), 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static void func_0024179C(void) {
    s32 slot;
    u32 index;
    u8 *actor;
    for (slot = 0; slot < 3; slot++) {
        actor = battle_roster_lookup_actor(slot);
        if (actor == 0 || actor[0xA5] == 0) {
            continue;
        }
        battle_actor_advance_child_poses(actor);
        for (index = 0; index < 3; index++) {
            u8 *primary = ((u8 **)actor)[index];
            if (primary != 0) {
                u8 *secondary = ((u8 **)actor)[index + 3];
                if (secondary != 0) {
                    ((SequenceChild *)secondary)->pose = ((SequenceChild *)primary)->pose;
                }
            }
        }
        if ((*(s32 *)((u8 *)(actor) + (0xA0))) != 0 && --(*(s32 *)((u8 *)(actor) + (0xA0))) == 0) {
            for (index = 0; index < 3; index++) {
                u8 *primary = ((u8 **)actor)[index];
                if (primary != 0) {
                    ((SequenceChild *)primary)->field_32 = 0;
                    ((SequenceChild *)primary)->field_30 = 0;
                    ((SequenceChild *)primary)->field_2E = 0;
                }
            }
        }
    }
}

void func_002418A8(BattleRosterRecord *actor, u8 mode)
{
    s32 primary = actor->primary_class_id.word;
    s32 secondary = actor->secondary_class_id.word;
    u32 index;
    actor->element = rand() % 4 + 1;
    switch (battle_roster_find_actor_index(actor)) {
    case 0:
        actor->formation_row = 1;
        actor->formation_column = -1;
        actor->world_x = battle_formation_row_to_world_x(actor->formation_row);
        actor->world_z = battle_formation_column_to_world_z(actor->formation_column);
        actor->battle_flags |= 0x100;
        break;
    case 1:
        actor->formation_row = 3;
        actor->formation_column = 1;
        actor->world_x = -24;
        actor->world_z = 0;
        break;
    case 2:
        actor->formation_row = -2;
        actor->formation_column = 1;
        actor->world_x = -194;
        actor->world_z = 0;
        actor->battle_flags |= 0x100;
        if (mode) actor->battle_flags |= 0x400;
        break;
    }
    ((u8 *)actor)[0xAB] = ((u8 *)actor)[0xAC] = 0xFF;
    *(s32 *)actor->world_y_bytes = 0;
    actor->body_resource_key = func_002015C8(primary, secondary, battle_actor_is_side_one(actor), battle_actor_is_side_one(actor));
    if (!actor->equipment_slot_0) actor->equipment_slot_0 = class_get_default_equipment_slot_0(primary & 255, secondary & 255);
    if (!actor->equipment_slot_1) actor->equipment_slot_1 = class_get_default_equipment_slot_1(primary & 255, secondary & 255);
    if (!actor->equipment_slot_2) actor->equipment_slot_2 = class_get_default_equipment_slot_2(primary & 255, secondary & 255);
    if (!actor->equipment_slot_3) actor->equipment_slot_3 = class_get_default_equipment_slot_3(primary & 255, secondary & 255);
    if (actor->equipment_slot_0 == 0xF3) actor->equipment_slot_0 += actor->element;
    if (actor->equipment_slot_1 == 0xF3) actor->equipment_slot_1 += actor->element;
    if (actor->equipment_slot_2 == 0xF3) actor->equipment_slot_2 += actor->element;
    if (actor->equipment_slot_3 == 0xF3) actor->equipment_slot_3 += actor->element;
    if (battle_actor_secondary_class_is_one(actor)) {
        s32 (*off)[2];
        s32 pair;
        for (pair = 0, off = (s32 (*)[2])D_801CEDFC; pair < 3; pair++, off++)
            battle_actor_create_child_pair((u8 *)actor, pair, (*off)[0], 0, (*off)[1]);
    } else if (battle_actor_secondary_class_is_10_25_or_123(actor)) {
        s32 dx, dz;
        if (battle_actor_is_side_zero(actor)) { dx = -8; dz = 8; }
        else { dx = 8; dz = -8; }
        battle_actor_create_child_pair((u8 *)actor, 0, 0, 0, 0);
        battle_actor_create_child_pair((u8 *)actor, 1, dx, 0, dz);
        ((u8 *)actor->primary_children[1])[0x8C] = ((u8 *)actor->secondary_children[1])[0x8C] = 1;
    } else {
        battle_actor_create_child_pair((u8 *)actor, 0, 0, 0, 0);
    }
    for (index = 0; index < 3; index++) {
        u8 *child = actor->primary_children[index];
        if (child) {
            child[0x37] = 1;
            func_001F0E64((Func001F0E64Record *)((u8 *)actor->primary_children[index] + 0x44), 0);
        }
    }
}

static inline void set_classes(BattleRosterRecord *actor, int id)
{
    u8 secondary;
    actor->primary_class_id.word = id;
    secondary = D_80187C59[id * 0x48];
    if (secondary)
        actor->secondary_class_id.word = secondary;
    else
        actor->secondary_class_id.word = id;
}

static inline void prepare_actor(BattleRosterRecord *actor, int id, int mode)
{
    unsigned int i;
    set_classes(actor, id);
    func_002418A8(actor, mode);
    battle_actor_prepare_class_poses((u8 *)actor, actor->secondary_class_id.word);
    for (i = 0; i < 3; i++) {
        if (actor->primary_children[i]) {
            battle_scene_append_primary_node(actor->primary_children[i]);
            ((SequenceChild *)actor->primary_children[i])->field_34 = 0;
            battle_scene_append_secondary_node(actor->secondary_children[i]);
            ((SequenceChild *)actor->secondary_children[i])->field_34 = 0;
            ((SequenceChild *)actor->secondary_children[i])->pose =
                ((SequenceChild *)actor->primary_children[i])->pose;
        }
    }
    battle_actor_advance_child_poses(actor);
}

static inline void clear_actor(BattleRosterRecord *actor)
{
    unsigned int i;
    for (i = 0; i < 3; i++) {
        if (actor->primary_children[i]) {
            func_001F0F90(actor->primary_children[i]);
            battle_scene_remove_secondary_node(actor->secondary_children[i]);
            if (((SequenceChild *)actor->primary_children[i])->allocation) {
                resource_free(((SequenceChild *)actor->primary_children[i])->allocation);
                ((SequenceChild *)actor->primary_children[i])->allocation = 0;
            }
            ((SequenceChild *)actor->secondary_children[i])->field_18 = 0;
            ((SequenceChild *)actor->primary_children[i])->field_18 = 0;
            actor->secondary_children[i] = 0;
            actor->primary_children[i] = 0;
        }
    }
    bzero(actor, sizeof(*actor));
}

int func_00241BE8(int command, Task23 *task)
{
    Sequence *seq = (Sequence *)task->unk10;
    int mode;
    switch ((u16)command) {
    case 0x11:
        func_0023B5FC(task);
        func_001F0F90(&g_battle_scene_context->root_node);
        g_battle_scene_context->result_phase = 4;
        func_0003fd74(&g_bgm_sound_channel, 30);
        break;
    case 0x10:
        bzero(seq, 0x1C);
        seq->actors[0] = &g_battle_scene_context->roster[0];
        seq->actors[1] = &g_battle_scene_context->roster[1];
        seq->actors[2] = &g_battle_scene_context->roster[2];
        if (g_battle_scene_context->field_6073 == 3) {
            seq->first = 0;
            seq->index = 0;
        } else {
            seq->first = g_battle_scene_context->field_6073 * 11;
            seq->index = seq->first;
        }
        g_battle_scene_context->root_node.callback = battle_scene_run_secondary_child_callbacks;
        g_battle_scene_context->root_node.coord_x = -4560;
        g_battle_scene_context->root_node.coord_y = -4560;
        g_battle_scene_context->root_node.coord_z = -4560;
        battle_scene_append_primary_node(&g_battle_scene_context->root_node);
        task->state = 0x100;
        break;
    case 0x100: {
        int id;
        BattleRosterRecord *actor;
        mode = 1;
        if (g_battle_scene_context->field_6073 == 3) {
            seq->leadClass = D_801F0404[seq->index];
            seq->otherClass = D_801F0410[seq->index];
        } else {
            seq->leadClass = D_801F041C[seq->index];
            seq->otherClass = (seq->index == seq->first) ? 1 : D_801F041C[seq->index - 1];
        }
        if (seq->leadClass == 0x12 || seq->leadClass == 0x20 || seq->leadClass == 0x33)
            mode = 0;
        func_00205220();
        func_00204F24();
        func_002057A0();
        func_00205760(2);
        actor = seq->actors[0];
        id = seq->leadClass;
        set_classes(actor, id);
        func_002418A8(actor, 0);
        battle_actor_prepare_class_poses((u8 *)actor, id);
        func_00240720((u8 *)actor);
        prepare_actor(seq->actors[1], seq->leadClass, 0);
        prepare_actor(seq->actors[2], seq->otherClass, mode);
        func_0023D888();
        seq->child = func_0023D050((u8 *)seq->actors[1]);
        seq->phase = 0;
        seq->timer = 0;
        func_0023EC00();
        func_0023F638(seq->leadClass);
        func_0023FDCC((BootActor *)seq->actors[0]);
        func_002401C8(seq->leadClass);
        func_0023E674();
        task->state = 0x101;
        break;
    }
    case 0x101:
        if (func_0023E708())
            task->state = 0x102;
        break;
    case 0x102:
        if (seq->child->fn(0x12, seq->child)) {
            switch (++seq->phase) {
            case 1:
                task->state = 0x103;
                break;
            case 2:
                task->state = 0x105;
                break;
            case 3:
                task->state = 0x108;
                break;
            case 4:
                task->state = 0x120;
                break;
            }
        }
        break;
    case 0x103:
        func_00240EB0();
        func_0023F760();
        func_0023B66C(seq->child);
        task->state = 0x104;
        /* fall through */
    case 0x104:
        if (func_0023EC2C()) {
            D_801F0400 = 1;
            task->state = 0x102;
        }
        break;
    case 0x105:
        func_0023F20C();
        task->state = 0x106;
        break;
    case 0x106:
        if (func_0023F224() && seq->timer++ == 50)
            task->state = 0x107;
        break;
    case 0x107:
        func_0023B66C(seq->child);
        task->state = 0x102;
        break;
    case 0x108:
        func_0023B66C(seq->child);
        task->state = 0x109;
        /* fall through */
    case 0x109:
        if (func_0023ECC8()) {
            D_801F0400 = 0;
            task->state = 0x102;
        }
        break;
    case 0x120:
        task->hC = 10;
        task->nextState = 0x121;
        task->state = 0;
        break;
    case 0x121:
        func_00240FF0();
        task->state = 0x10A;
        break;
    case 0x10A:
        func_0023E674();
        task->state = 0x10B;
        break;
    case 0x10B:
        if (func_0023E708())
            task->state = 0x10C;
        break;
    case 0x10C:
        clear_actor(seq->actors[0]);
        clear_actor(seq->actors[1]);
        clear_actor(seq->actors[2]);
        func_00205228();
        func_00204F2C();
        func_002057DC();
        func_0023B66C(seq->child);
        if (++seq->index >= seq->first + 11) {
            task->hC = 20;
            task->nextState = 0x11;
            task->state = 0;
        } else {
            task->hC = 20;
            task->nextState = 0x100;
            task->state = 0;
        }
        break;
    }
    return 0;
}

static s32 func_002424A4(void)
{
    u8 step = g_battle_scene_context->result_phase;
    if (((step != 0) & (step < 4)) && D_800E8100) {
        func_0003fd74(&g_bgm_sound_channel, 30);
        g_battle_scene_context->result_phase = 5;
    }
    switch (g_battle_scene_context->result_phase) {
    case 0:
        func_0003FC40(&g_bgm_sound_channel, 2, 10);
        g_battle_scene_context->result_phase = 1;
        D_801CEAAB = 0xFF;
        break;
    case 1:
        if (func_00240F50()) g_battle_scene_context->result_phase = 2;
        break;
    case 2:
        func_0023B588(func_00241BE8);
        g_battle_scene_context->result_phase = 3;
        break;
    case 4:
    case 5:
        if (func_00240F98()) g_battle_scene_context->result_phase = 6;
        break;
    case 6:
        return 1;
    }

    func_0023B4BC();
    func_0023FF6C();
    func_0024179C();
    func_0023DC6C();
    func_0023F604();
    if (!(g_battle_scene_context->result_code & 1)) {
        func_0025FCB4();
        g_battle_scene_context->field_6080++;
    }
    battle_scene_sort_draw_queue();
    return 0;
}

void func_00242638(s32 k) {
    battle_art_load_scene_tables();
    g_battle_scene_context = resource_alloc(0x6094);
    bzero(g_battle_scene_context, 0x6094);
    g_battle_scene_context->field_6073 = k;
    func_002410A0();
    func_0023B3E0();
    func_001F1F20();
    func_0025FBE0();
    D_801CEAB0 = 0x3F;
    D_801F0400 = 0;
    D_801F0540 = D_801CE8EC;
    D_801F0544 = D_801CE8F0;
    D_801F0548 = D_801CE8F4;
    g_battle_scene_context->result_phase = 0;
}

void func_002426F0(void) {
    s32 i;
    if (g_battle_scene_context == 0) {
        return;
    }
    D_801CE8EC = D_801F0540;
    D_801CE8F0 = D_801F0544;
    D_801CE8F4 = D_801F0548;
    battle_art_free_scene_tables();
    for (i = 0; i < 3; i++) {
        BattleRosterRecord *entry = (BattleRosterRecord *)battle_roster_lookup_actor(i);
        u32 j;
        if (entry == 0) {
            continue;
        }
        for (j = 0; j < 3; j++) {
            if (entry->primary_children[j] == 0) {
                continue;
            }
            func_001F0F90(entry->primary_children[j]);
            battle_scene_remove_secondary_node(entry->secondary_children[j]);
            if (((SequenceChild *)entry->primary_children[j])->allocation != 0) {
                resource_free(((SequenceChild *)entry->primary_children[j])->allocation);
                ((SequenceChild *)entry->primary_children[j])->allocation = 0;
            }
            ((SequenceChild *)entry->secondary_children[j])->field_18 = 0;
            ((SequenceChild *)entry->primary_children[j])->field_18 = 0;
            entry->secondary_children[j] = 0;
            entry->primary_children[j] = 0;
        }
        bzero(entry, sizeof(*entry));
    }
    func_0025FC48();
    battle_scene_release_cached_resources();
    func_00205228();
    func_00204F2C();
    func_002057DC();
    func_0023B498();
    func_0024128C();
    resource_free(g_battle_scene_context);
    g_battle_scene_context = 0;
}

s32 func_00242850(void)
{
    s32 result;
    s16 reached;

    func_002071F4();
    battle_scene_tick_resource_caches();
    result = func_002424A4();
    if (D_801F0400) {
        reached = 0;
        if (D_801CE8EC != D_801F0540) {
            D_801CE8EC += (D_801F0540 + D_801F0520) / D_801F0528;
            if (D_801F0540 <= D_801CE8EC) {
                D_801CE8EC = D_801F0540;
                reached++;
            }
        }
        if (D_801CE8F0 != D_801F0544) {
            D_801CE8F0 += D_801F0544 / 10.0f;
            if (D_801F0544 <= D_801CE8F0) {
                D_801CE8F0 = D_801F0544;
                reached++;
            }
        }
        if (reached)
            D_801F0400 = 2;
    } else {
        D_801CE8F0 = 0.0f;
        D_801CE8EC = -90.0f;
    }
    return result;
}

void func_00242988(FbSet241 *fb) {
    D_801969B0 = &fb->mtx[gCardMatrixCount];
    D_80197178 = &fb->vtx[D_800E79E0];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801F0440);
    func_0023DAA4();
    func_001F8A54();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F3790();
    func_0023F778();
    func_00240EC8();
    func_00241610(D_801CEAAB);
    gCardMatrixCount += D_801969B0 - &fb->mtx[gCardMatrixCount];
    D_800E79E0 += D_80197178 - &fb->vtx[D_800E79E0];
}

/* This row starts four bytes before an eight-byte boundary. The linked
 * doubles are eight-byte aligned. Late initializers keep KMC using named loads. */
static const u32 D_801F051C = 0;
static const double D_801F0520 __attribute__((aligned(4))) = 90.0;
static const double D_801F0528 __attribute__((aligned(4))) = 10.0;
