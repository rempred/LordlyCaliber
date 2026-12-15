/*
 * Battle cutscene cast, movement and frame composition. g_battle_scene_context holds 20 roster
 * rows. The first 28 actor slots in g_cutscene_scene_manager hold scene bodies. A single row
 * can supply up to three bodies, each linked to a different primary child.
 *
 * Edit the 0x45 or 0xAB filters to choose the cast. Order slot swaps before motion because
 * positions in the states and motions arrays stay with the slot. Entry command 0x3F can add
 * missing bodies, while 0xA4 moves selected bodies already present.
 *
 * For battles that preserve player data, keep the snapshot layout in
 * cutscene_init_battle_context synchronized with the restore loop in battle_scene_teardown.
 * The HP and status tests that select the cast read the persistent tables directly.
 */

#include "common/bcopy.h"
#include "game/actor_queries.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_memory_copy.h"
#include "game/camera_f63_view.h"
#include "game/class_comparison.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

/* === Scene and roster views === */

typedef struct {
    u8 pad00[0x20];
    int fixed[3][16];
    u8 padE0[4];
    int slot;
    u8 padE8[0x1C];
    float scale[3], rotation[3], x, y, z, alternate_y, angle, height_scale;
    u8 pad134[0x11];
    u8 flags;
} ProjectedActor;

typedef float Matrix[4][4];

typedef struct {
    f32 fovy;
    f32 unk04[4];
    f32 eye[3];
    f32 at[3];
} BattleCam2A8;

typedef struct { int x, y, z, depth; short kind, index; } DrawEntry;

typedef struct DrawObject { void (*draw)(struct DrawObject *); } DrawObject;

/* Local partial views: offsets come from this owner's accesses, not a complete
 * description of the scene or deployed-unit records. */
typedef struct BodySource {
    u8 pad_00[0x28];
    s16 x, y, z;
} BodySource;

typedef struct BodyActor BodyActor;

typedef struct BodyUnit {
    BodySource *sources[3];
    u8 pad0C[0x3C];
    s32 sourceArt;
    s32 ownerContext;
    u8 pad50[0xA8];
} BodyUnit;

/* Bit-preserving compiler view, not a floating-point interpretation of a slot. */
typedef union SlotWord {
    s32 value;
    f32 floatView;
} SlotWord;

struct SceneActor;

typedef int (*DrawActor)(struct SceneActor *, u8, u8);

/* The body stores its roster index at 0x147 and its index into primary_children at 0x149. */
typedef struct SceneBody {
    u8 pad_000[0xE0];
    DrawActor descriptor;
    SlotWord slot;
    s32 source;
    s32 variant;
    s32 sequence;
    s32 sequenceTimer;
    s32 sequenceFlags;
    u8 pad_0FC[0x08];
    f32 scale[3];
    s32 rotate[3];
    f32 x, y, z;
    s32 field_128;
    s32 field_12C;
    f32 field_130;
    s16 state;
    u8 pad_136[0x02];
    s16 animation;
    s16 field_13A;
    u8 field_13C;
    u8 active;
    u8 pad_13E[0x03];
    u8 facing;
    u8 field_142[3];
    u8 field_145;
    u8 field_146;
    u8 field_147;
    u8 pad_148;
    u8 field_149;
    u8 pad_14A[0x06];
} SceneBody;

typedef struct { u8 *img; } ImgRef1F8;

typedef struct StoryOverride {
    u8 profile;
    u8 artKey;
} StoryOverride;

typedef BattleRosterRecord RosterRow;

typedef struct BodyFilterRow {
    u8 pad00[0xF6];
    u8 member_index;
} BodyFilterRow;

extern float D_801D0768;
extern float D_801D0814;
extern float D_801D0718;
extern float D_801D06F0;
extern float D_801D0764;
extern float D_801D0740;
static const double D_8023EC10;
static const double D_8023EC18;
static const double D_8023EC20;
static const double D_8023EC28;
extern float D_801CE8EC;
extern float D_801CE8F0;
extern float D_801CE8F4;
static const double D_8023EC30;
static const double D_8023EC38;
static const double D_8023EC40;
static const double D_8023EC48;
extern BattleCam2A8 D_8022A720;
extern f32 D_801D06FC;
extern DispatchMatrix *D_801969B0;
extern s32 D_8022AB18[][2];
extern s32 D_8022AA90[][2];
extern ImgRef1F8 D_801D0770;
extern s8 D_801CFC70;
extern s16 D_801D071C;
extern s16 D_801D0820;
extern s32 D_801CEAB0;
extern s8 D_8022AC80;
extern u8 D_8022A980;
static const double D_8023EC50;
extern s32 D_801CE8FC;
extern s16 D_8022A994;    /* current scenario id */
extern u8 D_8022A981;
extern u8 D_80196AED;
extern u16 D_80197B60;
extern u8 D_8022A7F0;
extern u16 D_80193BD8[];
extern u8 D_80193BF3[];
extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern CombatDrawVertex *D_80197178;
extern u8 D_800A81F0;
extern u8 D_8022A996;
extern u8 D_801CEAA8;
extern u8 D_801CEAA9;
extern u8 D_801CEAAA;
extern u8 D_801CEAAB;
extern u16 D_80220E70[15];
extern ImgRef1F8 D_801D07A0;
extern u8 D_80193BD4[];
extern u8 D_80195574[];
extern StoryOverride table_002868F0[];
extern u8 D_8022A921[][2];
extern u16 D_8019532C[];
extern u8 D_80195480[];
extern u8 D_801971F2[][25];
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern u16 D_80195578[];
extern u8 D_80195593[];

float func_0002d3b0(float);
float func_001FF7EC(s16, s16);
void guTranslateF(Matrix, float, float, float);
void func_00022e90(Matrix, float, float, float);
void guMtxCatF(Matrix, Matrix, Matrix), guMtxF2L(Matrix, void *);
float func_0002d3e0(float, float);
float __builtin_sqrtf(float);
int battle_actor_secondary_class_is_10_25_or_123(void *record);
void guScaleF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guScale(void *, float, float, float);
void cutscene_actor_emit_position_tint(u8 *actor);
void guTranslate(void *, float, float, float);
void func_00028740(void *, void *, void *);
void func_0000377C(void), func_0025FCB4(void), func_001FFE80(void);
short func_0029D634(void);
void func_0029B87C(u8 *);
void *resource_alloc(unsigned int size);
void *resource_free(void *pointer);
void *resource_load_decompressed(u32 key);
void *func_0002CD70(void *destination, s32 value, u32 count);
f32 battle_art_get_movement_speed_0(s32 classId, s32 variant);
void cutscene_start_actor_motion(s32 slot, f32 startX, f32 startY, f32 targetX,
                         f32 targetY, s32 duration, s32 scaledDuration);
s32 cutscene_actor_set_battle_pose(s32 slot, s32 classId, s32 variant, s32 animation,
                        s32 firstLeaderValue, s32 secondLeaderValue, u8 keep145, u8 keepUnit);
f32 battle_art_get_movement_speed_1(s32 sourceArt, s32 ownerContext);
void cutscene_disable_script_only_update(void);
int func_0029EAFC(struct SceneActor *, u8, u8);
s32 func_0029E70C(void *scene_body);
void battle_art_load_scene_tables(void);
void func_00205220(void);
void func_00204F24(void);
void func_002057A0(void);
void func_001FFA8C(void);
void func_001FFAD0(void);
void func_001FB32C(void);
void func_00209170(void);
void battle_scene_prepare_roster(int selector);
void func_0025FE4C(void);
int func_001F8DC4(void), func_001F8DD0(void);
void func_001FC3BC(u8 *), func_001FEA1C(ImgRef1F8 *), func_001FED0C(ImgRef1F8 *);
void func_001F8BDC(u8);
void func_0029A930(s16, u8), func_0029B660(void), func_002A2AD0(void);
u8 class_get_leadership(s32, s32);
void battle_scene_append_primary_node(void *record);
void battle_scene_append_secondary_node(void *record);
void *battle_roster_lookup_actor(unsigned int actor_index);
u16 battle_actor_find_weapon(void *);
s32 func_002015C8(s32, s32, s32, s32);
void func_00207658(s32 *, s32 *, s32 *, s32 *, s32 *, u32);
void battle_actor_advance_child_poses(void *);
void func_00207C08(s32 handle);
void func_001F0F90(void *primary_child);
void battle_scene_remove_secondary_node(void *primary_child);
s32 cutscene_actor_is_battle_pose_pending(s32 slot);
s32 cutscene_actor_get_motion_remaining(s32 slot);

static void func_002AB558(void);
u8 cutscene_is_roster_actor_excluded(void *actor);

/* === Actor transforms and draw passes === */

/* Measure the XZ angle to a reference point, avoiding a slope division when Z is equal. */
static inline float angle_to(ProjectedActor *actor, float x, float z, double degrees, double pi)
{
    float angle;
    if (actor->z < z) {
        angle = func_0002d3b0((actor->x - x) / (actor->z - z)) * degrees / pi;
    } else if (actor->z > z) {
        angle = func_0002d3b0((actor->x - x) / (actor->z - z)) * degrees / pi + degrees;
    } else {
        angle = actor->x < x ? 90.0f : -90.0f;
    }
    if (angle < 0.0f) angle += 360.0f;
    return angle;
}

/* Map a reference height to a scale, using fixed values outside the range 0 through 100. */
static inline float height_scale(float height)
{
    float result;
    if (height < 0.0f) result = 1.0f;
    else if (height > 100.0f) result = 0.5f;
    else result = (100.0f - height) * D_8023EC20 + D_8023EC28;
    return result;
}

/*
 * Build the two projected transforms and the actor transform from a shared rotation and scale.
 */
void cutscene_actor_build_matrices(Matrix rotation, Matrix scale, u8 *record)
{
    ProjectedActor *actor = (ProjectedActor *)record;
    Matrix out, local, temp, base;
    /* Slots 28 through 55 hold optional depth adjustments for the first 28 slots. */
    short *offset = (short *)(&g_cutscene_scene_manager->actors[28])[actor->slot];
    short depth_offset = 0;
    float y, angle, height, unit_scale;
    short index;
    if (offset != 0) {
        depth_offset = *offset;
    }
    guScaleF(out, actor->scale[0], actor->scale[1], actor->scale[2]);
    /*
     * In the height byte at 0x145, terrain takes priority over additive Y, then absolute
     * alternate Y. Transform 2 always uses the body's own Y.
     */
    if (actor->flags & 1) {
        y = func_001FF7EC((short)(int)actor->x, (short)(int)actor->z);
    } else if (actor->flags & 4) {
        y = actor->alternate_y + actor->y;
    } else if (actor->flags & 2) {
        y = actor->alternate_y;
    } else {
        y = actor->y;
    }
    guTranslateF(local, actor->x, y, actor->z + depth_offset);
    guMtxCatF(out, local, base);
    guTranslateF(local, actor->x, actor->y, actor->z + depth_offset);
    guMtxCatF(out, local, out);
    func_00022e90(local, actor->rotation[0], actor->rotation[1], actor->rotation[2]);
    guMtxCatF(base, local, base);
    guMtxCatF(out, local, out);
    guMtxCatF(base, scale, base);
    guMtxCatF(out, scale, temp);
    guMtxCatF(rotation, temp, out);
    guMtxF2L(out, actor->fixed[2]);
    /* With no override, derive a separate angle and height for each reference point. */
    if (*(float *)&g_cutscene_scene_manager->field_0008 == 0.0f && actor->angle == 0.0f && actor->height_scale == 1.0f) {
        double degrees = D_8023EC10;
        double pi = D_8023EC18;
        for (index = 0; index < 2; index++) {
            if (index == 0) {
                angle = angle_to(actor, D_801D0768, D_801D0814, degrees, pi);
                height = height_scale(D_801D0718);
            } else {
                angle = angle_to(actor, D_801D06F0, D_801D0764, degrees, pi);
                height = height_scale(D_801D0740);
            }
            /* Mirror X from 150 degrees inclusive to 330 exclusive. */
            if ((150.0f <= angle) & (angle < 330.0f)) {
                guScaleF(out, -1.0f, height, 1.0f);
            } else {
                unit_scale = 1.0f;
                guScaleF(out, unit_scale, height, unit_scale);
            }
            func_00022e90(local, -90.0f, angle, 0.0f);
            guMtxCatF(out, local, out);
            guMtxCatF(out, base, out);
            guMtxF2L(out, actor->fixed[index]);
        }
    } else {
        /* An actor override or a shared scene point gives both projections the same matrix. */
        if (actor->angle != 0.0f || actor->height_scale != 1.0f) {
            angle = actor->angle;
            height = actor->height_scale;
        } else {
            angle = func_0029D158((u8 *)actor, (float *)&g_cutscene_scene_manager->field_0004);
            height = func_0029D1B8((u8 *)actor, (float *)&g_cutscene_scene_manager->field_0004);
        }
        if ((150.0f <= angle) & (angle < 330.0f)) {
            guScaleF(out, -1.0f, height, 1.0f);
        } else {
            unit_scale = 1.0f;
            guScaleF(out, unit_scale, height, unit_scale);
        }
        func_00022e90(local, -90.0f, angle, 0.0f);
        guMtxCatF(out, local, out);
        guMtxCatF(out, base, out);
        guMtxF2L(out, actor->fixed[0]);
        guMtxF2L(out, actor->fixed[1]);
    }
}

/*
 * Set the three shared rotation angles from the camera eye and target, leaving the third zero.
 */
void cutscene_camera_compute_actor_rotation(void *record)
{
    CamF63 *camera = record;
    float eye_minus_at_y, dx, dz;
    float at_minus_eye_y;
    float eye_z = camera->eye[2];

    D_801CE8F4 = 0.0f;
    /* Negative eye Z reverses the differences and subtracts 180 from the second angle. */
    if (eye_z < 0.0f) {
        at_minus_eye_y = camera->at[1] - camera->eye[1];
        dx = camera->at[0] - camera->eye[0];
        dz = camera->at[2] - eye_z;
        D_801CE8EC = func_0002d3e0(
            __builtin_sqrtf(at_minus_eye_y * at_minus_eye_y + dx * dx), dz) * 180.0f / D_8023EC30 + D_8023EC38;
        D_801CE8F0 = (float)(func_0002d3e0(dx, dz) * 180.0f / D_8023EC30) - 180.0f;
    } else {
        D_801CE8F4 = 0.0f;
        eye_minus_at_y = camera->eye[1] - camera->at[1];
        dx = camera->eye[0] - camera->at[0];
        dz = eye_z - camera->at[2];
        D_801CE8EC = func_0002d3e0(
            __builtin_sqrtf(eye_minus_at_y * eye_minus_at_y + dx * dx), dz) * 180.0f / D_8023EC40 + D_8023EC48;
        D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_8023EC40;
    }
}

/* Return 2 for source 1 and 1 for another source on the same qualifying row as b, else 0. */
static inline s32 cutscene_actor_classify_same_unit_body(u8 *o, u8 *b)
{
  BattleRosterRecord *u;
  s32 r;
  if (o == ((void *) 0))
  {
    return 0;
  }
  if (o[0x147] == 0xFF)
  {
    return 0;
  }
  if (o[0x147] != b[0x147])
  {
    return 0;
  }
  u = &g_battle_scene_context->roster[o[0x147]];
  if (u->primary_class_id.word == 0)
  {
    return 0;
  }
  r = battle_actor_secondary_class_is_10_25_or_123((u8 *)u);
  if (r == 1)
  {
    if (o[0x149] != r)
    {
      return 1;
    }
    return r = 2;
  }
  return 0;
}

/* Classify a body without the row comparison, using 0 for an absent or unpaired body. */
static inline u8 MountState2A8(u8 *o) {
    BattleRosterRecord *u;
    if (o == 0 || o[0x147] == 0xFF) {
        return 0;
    }
    u = &g_battle_scene_context->roster[o[0x147]];
    if (u->primary_class_id.word == 0) {
        return 0;
    }
    if (battle_actor_secondary_class_is_10_25_or_123((u8 *)u) == 1) {
        if (o[0x149] == 1) {
            return 2;
        }
        return 1;
    }
    return 0;
}

/* Reposition paired source 1 from the first matching primary body before building matrices. */
static void func_002AA3B0(void) {
    f32 rotation[4][4];
    f32 scale[4][4];
    s16 slot;
    s16 otherSlot;
    u8 *actor;
    u8 *other;
    cutscene_camera_compute_actor_rotation((u8 *)&D_8022A720);
    func_00022e90(rotation, D_801CE8EC, D_801CE8F0, D_801CE8F4);
    guScaleF(scale, D_801D06FC, D_801D06FC, D_801D06FC);
    for (slot = 0; slot < 28; slot++) {
        actor = (u8 *)g_cutscene_scene_manager->actors[slot];
        if (actor == 0) {
            continue;
        }
        if (MountState2A8(actor) == 2) {
            for (otherSlot = 0; otherSlot < 28; otherSlot++) {
                other = (u8 *)g_cutscene_scene_manager->actors[otherSlot];
                if (cutscene_actor_classify_same_unit_body(other, actor) == 1) {
                    break;
                }
            }
            if (otherSlot < 28) {
                /*
                 * Selector 1 adds 8 to X and subtracts 8 from Z. Other values reverse both
                 * offsets.
                 */
                if (((SceneBody *)actor)->field_13A == 1) {
                    ((SceneBody *)actor)->x = ((SceneBody *)other)->x + 8.0f;
                    ((SceneBody *)actor)->z = ((SceneBody *)other)->z - 8.0f;
                } else {
                    ((SceneBody *)actor)->x = ((SceneBody *)other)->x - 8.0f;
                    ((SceneBody *)actor)->z = ((SceneBody *)other)->z + 8.0f;
                }
                ((SceneBody *)actor)->y = ((SceneBody *)other)->y;
            }
        }
        cutscene_actor_build_matrices(rotation, scale, actor);
    }
}

/* Return 1 for sources 0x51 through 0x53 or 0xA3. The fade draws only the first match. */
s32 cutscene_actor_uses_fade_redraw(u8 *record) {
    s32 source = ((SceneBody *)record)->source;
    s32 matches;
    if ((u32)(source - 0x51) < 3) {
        matches = 1;
    } else {
        matches = source == 0xA3;
    }
    return matches;
}

#define ACTOR(index) ((DispatchActor *)g_cutscene_scene_manager->actors[index])

/* Apply the image scale and unmodified XY offsets at Z = -100. */
static inline void emit_transform(void)
{
    DispatchMatrix scale, translation;
    DispatchTransform *transform = (DispatchTransform *)g_cutscene_scene_manager->transform;
    guScale(&scale, transform->scale_x, transform->scale_y, 1.0f);
    guTranslate(&translation, transform->offset_x, transform->offset_y, -100.0f);
    func_00028740(&scale, &translation, &scale);
    memcpy_aligned(D_801969B0, &scale, sizeof(scale));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/* Submit a uniform scale using the shared battle scale factor. */
static inline void emit_scale(void)
{
    guScale(D_801969B0, D_801D06FC, D_801D06FC, D_801D06FC);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}

/* Draw the two projections first, then walk the same queue for objects and actor bodies. */
void cutscene_draw_battle_actors_and_objects(void)
{
    int index;
    int count;
    DrawEntry *entry;
    DispatchActor *actor;
    DrawObject *object;

    if (!g_cutscene_scene_manager->field_1CB1) {
        if (D_801CFC70 >= 0) {
            func_0000377C();
            func_0025FCB4();
        }
        func_001FFE80();
    }
    cutscene_camera_emit_view();
    func_002AA3B0();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AA90);
    count = func_0029D634();
    /* Kind 1 indexes the scene slots. Each projected draw has its own enable value. */
    for (index = 0; index < count; index++) {
        entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[index];
        if (entry->kind == 1) {
            actor = ACTOR(entry->index);
            /* These are draw flags at 0x141, separate from the height flags at 0x145. */
            if (actor != 0 && actor->flags < 2) {
                memcpy_aligned(D_801969B0, &actor->transforms[0], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                if (D_801D071C != 0) actor->draw(actor, (u8)D_801D071C, 1);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
                memcpy_aligned(D_801969B0, &actor->transforms[1], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                if (D_801D0820 != 0) actor->draw(actor, (u8)D_801D0820, 1);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
            }
        }
    }
    emit_scale();
    /* Kinds 0, 2 and 3 index the battle object table. Kinds 2 and 3 restore the view. */
    for (index = 0; index < count; index++) {
        entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[index];
        if (entry->kind == 0) {
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
        } else if (entry->kind == 2) {
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
            cutscene_camera_emit_view();
            emit_scale();
        } else if (entry->kind == 3) {
            func_001FC3BC((u8 *)&D_801D0770);
            emit_transform();
            object = ((DrawObject **)g_battle_scene_context->field_52C0)[entry->index];
            object->draw(object);
            cutscene_camera_emit_view();
            emit_scale();
        } else if (entry->kind == 1) {
            actor = ACTOR(entry->index);
            /* Bit 0 suppresses the body pass even if both projected draws were enabled. */
            if (!(actor->flags & 1)) {
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AB18);
                memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                func_0029BBD8((u8 *)actor);
                func_0029B87C((u8 *)actor);
                cutscene_actor_emit_position_tint((u8 *)actor);
                actor->draw(actor, 255, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
            }
        }
    }
}

/* === Slot lookup and entry motion === */

/*
 * Mode 1 finds the first body for roster index id. Other modes return the last empty slot only
 * if id is absent. A failed search returns -1.
 */
s16 cutscene_find_existing_or_free_actor_slot(s32 id, s32 mode) {
    s32 r = -1;
    s32 i;
    u8 *o;
    for (i = 0; i < 28; i++) {
        o = (u8 *)g_cutscene_scene_manager->actors[i];
        if (o == 0) {
            if (mode != 1) {
                r = i;
            }
        } else if (o[0x147] == id) {
            if (mode == 1) {
                return i;
            }
            return -1;
        }
    }
    return r;
}

/*
 * Reuse the state array or initialize 28 idle slots to 4. The caller sets the shared byte at
 * index 28 that controls the final pose.
 */
u8 *cutscene_get_or_create_roster_motion_states(void) {
    u8 *p = g_cutscene_scene_manager->states;
    u8 i;
    if (p == 0) {
        p = resource_alloc(0x1D);
        g_cutscene_scene_manager->states = p;
        for (i = 0; i < 28; i++) {
            p[i] = 4;
        }
    }
    return p;
}

/* A unit already represented in the scene is rejected; otherwise retain the
 * last free slot. The signed-short result preserves the retail narrowing. */
static __inline__ s16 find_free_slot(s32 unitIndex)
{
    s16 lastFree = -1;
    s32 k;
    BodyActor *scan;
    for (k = 0; k < 28; k++) {
        scan = (BodyActor *)g_cutscene_scene_manager->actors[k];
        if (scan == 0) {
            lastFree = k;
        } else if (scan->unitIndex == unitIndex) {
            return -1;
        }
    }
    return lastFree;
}

/*
 * Command 0x3F prepares existing bodies to return to their child coordinates and brings
 * missing rows in from their side's entry point. D_801CEAB0 selects the coordinates. The
 * script operand commandWord is unused.
 */
void cutscene_start_roster_entry_motion(s32 commandWord)
{
    u8 *initialStates;
    BodyActor *actor;
    BattleRosterRecord *unit;
    BodySource *sub;
    void *block;
    s16 *entry;
    /* Coordinates occupy the first four words; the returned slot list uses
     * the last four. Keep one array and the declaration/lifetime order for KMC. */
    s32 work[8];
    s32 i, u;
    s32 state, isLeader, seenLeader;
    u8 *states;
    s32 startX, startY, row;
    s32 x0, y0, x1, y1;

    /* KMC hoists this load ahead of the prologue, including the original
     * AAC60/AAC64 preamble in this complete owner. */
    initialStates = g_cutscene_scene_manager->states;
    seenLeader = 0;
    if (initialStates == 0) {
        u8 n;
        initialStates = resource_alloc(0x1D);
        g_cutscene_scene_manager->states = initialStates;
        for (n = 0; n < 0x1C; n++) {
            initialStates[n] = 4;
        }
    }
    states = initialStates;
    /*
     * A value of 1 suppresses the animation offset of 8 on arrival for every slot in state 2.
     */
    states[0x1C] = 1;
    row = D_801CEAB0;
    block = resource_load_decompressed(0x01A9045A);
    /*
     * Each eight byte row holds signed X and Z for side one followed by X and Z for side zero.
     */
    entry = (s16 *)((u8 *)block + row * 8);
    /* Loading all four scalars before the stores retains retail scheduling. */
    x0 = entry[0];
    y0 = entry[1];
    x1 = entry[2];
    y1 = entry[3];
    work[0] = x0;
    work[1] = y0;
    work[2] = x1;
    work[3] = y1;
    resource_free(block);
    D_8022A980 = 0x80;

    for (i = 0; i < 0x1C; i++) {
        actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
        if (actor == 0) continue;
        if (actor->unitIndex == 0xFF) continue;
        state = 9;
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        /* Despite its name, isLeader supplies the side bit to both pose selectors. */
        isLeader = battle_actor_is_side_one(unit) != 0;
        /* The paired source test takes precedence over the three classes left idle below. */
        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1 && actor->sourceIndex == 1) {
            state = 0x3B;
        } else if (unit->primary_class_id.word == 0x87) {
            states[i] = 4;
            continue;
        } else if (unit->primary_class_id.word == 0xA1) {
            states[i] = 4;
            continue;
        } else if (unit->primary_class_id.word == 0x88) {
            states[i] = 4;
            continue;
        }
        cutscene_actor_set_battle_pose(i, unit->primary_class_id.word, unit->secondary_class_id.word, state,
                      isLeader, isLeader, 0, 1);
        sub = unit->primary_children[actor->sourceIndex];
        /*
         * The helper snaps each axis within tolerance. Result 3 means both axes matched, so
         * only the pose needs to finish.
         */
        if ((s16)func_002A0A68(actor, actor->x, actor->z, sub->x, sub->z) == 3) {
            states[i] = 5;
        } else {
            states[i] = 1;
        }
    }
    /*
     * Apply the scene exclusion to additions only. Existing bodies already took the first
     * pass.
     */
    for (u = 0; u < 20; u++) {
        func_0002CD70(&work[4], 0xFF, 0x10);
        unit = &g_battle_scene_context->roster[u];
        if (unit->primary_class_id.word == 0) continue;
        if ((D_8022AC80 == -3 || D_8022AC80 == -10) &&
            cutscene_is_roster_actor_excluded(unit) == 1) continue;
        /*
         * This search gates creation. The allocator itself chooses the first free slot per
         * child.
         */
        i = find_free_slot(u);
        if (i == -1) continue;
        if (battle_actor_is_side_one(unit)) {
            startX = work[0];
            startY = work[1];
            /* Keep this after both loads: moving it earlier swaps KMC's
             * saved-register roles in the naturally indexed inner loop. */
            isLeader = 1;
        } else {
            startX = work[2];
            startY = work[3];
            isLeader = 0;
        }
        cutscene_create_roster_actor_bodies(&work[4], unit, u, isLeader,
                      unit->primary_class_id.word, unit->secondary_class_id.word, seenLeader);
        /* Only a prior 0x87 added during this loop changes the next 0x87 body kind. */
        if (unit->primary_class_id.word == 0x87) seenLeader = 1;
        for (isLeader = 0; work[isLeader + 4] != -1; isLeader++) {
            i = work[isLeader + 4];
            actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
            /*
             * New bodies start directly in transit. startY supplies Z and the initial child
             * position becomes the destination.
             */
            states[i] = 2;
            cutscene_start_actor_motion(i, startX, startY, actor->x, actor->z, 0,
                          (s32)(555.0f * battle_art_get_movement_speed_0(unit->primary_class_id.word, unit->secondary_class_id.word)));
            /*
             * Request 5 for the ordinary starting pose, or 0x37 for the other starting pose.
             */
            if (actor->animation == 10) {
                cutscene_actor_set_battle_pose(i, -1, -1, 5, -1, -1, 0, 1);
            } else {
                cutscene_actor_set_battle_pose(i, -1, -1, 0x37, -1, -1, 0, 1);
            }
        }
    }
}

/*
 * Start a return to the indexed child's X and Z, request the corresponding motion pose and
 * return 1. The sign of the X difference selects one of two class speeds.
 */
static s32 func_002AB0F8(BodyActor *actor, BodyUnit *unit)
{
    BodySource *source;
    s32 x, z;
    s16 animation;
    u8 isLeader;
    f32 scale, work;
    s32 scaledDuration;
    s32 paired;

    isLeader = battle_actor_is_side_one(unit) != 0;
    source = unit->sources[actor->sourceIndex];
    x = source->x;
    z = source->z;
    /* Side one uses 5 when moving toward larger X, side zero toward smaller X. Ties use 11. */
    if (isLeader == 1) {
        animation = actor->x < (f32)x ? 5 : 11;
    } else {
        animation = (f32)x < actor->x ? 5 : 11;
    }

    /*
     * Pose 5 uses speed index 0 and pose 11 uses index 1. Both lookups divide the selected
     * class byte by 16.
     */
    if (animation == 5) {
        scale = battle_art_get_movement_speed_0(unit->sourceArt, unit->ownerContext);
    } else {
        scale = battle_art_get_movement_speed_1(unit->sourceArt, unit->ownerContext);
    }
    /* Reuse the floating temporary for the multiplier and the Z argument.
     * KMC then keeps the product in the floating return register. */
    /*
     * Both motion paths truncate speed times 555. For a nonzero scaled speed and distance,
     * cutscene_start_actor_motion divides D_80239328 by that speed and multiplies by the
     * distance. Keep the resulting step count positive and within s16 range.
     */
    work = 555.0f;
    scaledDuration = (s32)(scale * work);
    work = z;
    /* Two -1 start coordinates preserve the body's current position. */
    cutscene_start_actor_motion(actor->slot, -1.0f, -1.0f, x, work, 0, scaledDuration);
    /* Source 1 requests a pose 50 higher. The setter can skip an already offset request. */
    paired = battle_actor_secondary_class_is_10_25_or_123(unit);
    if (paired == 1 && actor->sourceIndex == paired) {
        animation += 0x32;
    }
    cutscene_actor_set_battle_pose(actor->slot, unit->sourceArt, unit->ownerContext, animation,
                  isLeader, isLeader, 0, 1);
    return 1;
}

/* === Camera reset and battle handoff === */

#define TRANSFORM ((DispatchTransform *)g_cutscene_scene_manager->transform)

/*
 * Divide each remaining offset and scale change into equal increments over duration updates.
 */
static inline void set_transform_steps(float x, float y, float sx, float sy, int duration)
{
    DispatchTransform *transform = TRANSFORM;
    transform->duration = duration;
    transform->offset_step_x = (x - transform->offset_x) / duration;
    transform->offset_step_y = (y - transform->offset_y) / duration;
    transform->scale_step_x = (sx - transform->scale_x) / duration;
    transform->scale_step_y = (sy - transform->scale_y) / duration;
}

/*
 * Command 0x3D resets offsets to zero and scales to one. A zero input requests an automatic
 * duration. Only that path returns the computed count. Explicit or skipped resets return zero.
 */
short cutscene_camera_start_transform_reset(short duration)
{
    short frames = 0;
    short scale_frames, offset_frames;
    float scale, scale_x, scale_y;
    DispatchTransform *transform = TRANSFORM;
    D_8022A980 = 0x80;
    /* The early exit compares both scales with D_8023EC50 and leaves the transform alone. */
    if ((double)transform->offset_x == 0.0 && (double)transform->offset_y == 0.0 &&
        (double)transform->scale_x == D_8023EC50 && (double)transform->scale_y == D_8023EC50) {
        D_8022A980 = 0x81;
    }
    /* Status 0x80 schedules a reset. Setting its low bit to give 0x81 skips scheduling. */
    if ((D_8022A980 | 1) != D_8022A980) {
        if (duration == 0) {
            /* KMC reuses this float for the squared offset and the larger scale. */
            scale = transform->offset_x * transform->offset_x + transform->offset_y * transform->offset_y;
            /*
             * Compare squared XY distance divided by 80 with 100 times the larger scale's
             * excess over one. Both counts narrow to signed halfwords.
             */
            offset_frames = (int)(scale / 80.0f);
            frames = offset_frames;
            scale_x = transform->scale_x;
            scale_y = transform->scale_y;
            scale = scale_x > scale_y ? scale_x : scale_y;
            scale -= 1.0f;
            scale_frames = (int)(scale * 100.0f);
            if (frames < scale_frames) {
                frames = scale_frames;
            }
            /*
             * Small changes can produce zero steps. Use an explicit positive duration in that
             * case.
             */
            set_transform_steps(0.0f, 0.0f, 1.0f, 1.0f, frames);
        } else {
            set_transform_steps(0.0f, 0.0f, 1.0f, 1.0f, duration);
        }
    }
    return frames;
}

/* Query 0x3E reads the same signed duration at 0x48 as an ordinary camera move. */
s32 cutscene_camera_get_reset_remaining(void) {
    s16 v = (*(s16 *)((u8 *)(g_cutscene_scene_manager->transform) + (0x48)));
    s32 r = 0;
    if (v != 0) {
        r = v;
    }
    return r;
}

/* Write the dispatch byte directly, replacing any pending status. */
void cutscene_set_dispatch_state_byte(signed char value)
{
    D_8022A980 = value;
}

/*
 * Command 0x39 with f zero requests battle resumption through status 0xD7. A nonzero f clears
 * that status and invokes cutscene_disable_script_only_update.
 */
void cutscene_set_battle_handoff_state(s32 f) {
    if (f == 0) {
        D_8022A980 = 0xD7;
    } else {
        D_8022A980 = 0;
        cutscene_disable_script_only_update();
    }
}

/* Run the local counting loop without reading the actor slots. */
void func_002AB53C(void) {
    func_002AB558();
}

/* Count to 28 with no writes to scene state. */
static void func_002AB558(void) {
    int count = 0;

repeat:
    count++;
    if (count < 0x1C) {
        goto repeat;
    }
}

/* === Cast selection and body creation === */

/*
 * Move flag 9 leaders into slot 1 for side one and slot 0 for side zero. Repair the slot
 * stored by each displaced body as well.
 */
static void func_002AB574(void)
{
    s32 i;
    BodyActor *actor;
    BattleRosterRecord *unit;

    for (i = 0; i < 0x1C; i++) {
        actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
        if (actor == 0) {
            continue;
        }
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        /*
         * Skip the upper animation range on paired rows to avoid swapping in the second pose.
         */
        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1 && actor->animation >= 0x32) {
            continue;
        }
        if (battle_actor_has_flag_9(unit) == 0) {
            continue;
        }

        /* Keep temporaries local to each swap for KMC register allocation. */
        if (battle_actor_is_side_one(unit) != 0) {
            CutsceneSceneManager *scene;
            s32 slot;
            BodyActor *moving;
            BodyActor *displaced;

            if (i == 1) {
                continue;
            }
            scene = g_cutscene_scene_manager;
            slot = (u8)i;
            moving = (BodyActor *)scene->actors[slot];
            displaced = (BodyActor *)scene->actors[1];
            scene->actors[1] = moving;
            scene->actors[slot] = displaced;
            if (displaced != 0) {
                displaced->slot = slot;
            }
            if (moving != 0) {
                moving->slot = 1;
            }
        } else {
            CutsceneSceneManager *scene;
            s32 slot;
            BodyActor *moving;
            BodyActor *displaced;

            if (i == 0) {
                continue;
            }
            scene = g_cutscene_scene_manager;
            slot = (u8)i;
            moving = (BodyActor *)scene->actors[slot];
            displaced = (BodyActor *)scene->actors[0];
            scene->actors[0] = moving;
            scene->actors[slot] = displaced;
            if (displaced != 0) {
                displaced->slot = slot;
            }
            if (moving != 0) {
                moving->slot = 0;
            }
        }
    }
}

/*
 * battle_actor_is_side_one selects pa when true and pb otherwise. Accept -1 immediately and -2 when
 * battle_actor_has_flag_9 succeeds. Reject 0. Otherwise consume the first class match. Return 0 on
 * acceptance or 1 on rejection.
 */
s32 cutscene_test_roster_filters_and_consume_match(s32 id, s32 *pa, s32 *pb, u8 *u) {
    s32 a = *pa;
    s32 b = *pb;
    if (a == -1 && battle_actor_is_side_one(u)) {
        return 0;
    }
    if (b == -1 && !battle_actor_is_side_one(u)) {
        return 0;
    }
    if (a == -2 && battle_actor_is_side_one(u) && battle_actor_has_flag_9(u)) {
        return 0;
    }
    if (b == -2 && !battle_actor_is_side_one(u) && battle_actor_has_flag_9(u)) {
        return 0;
    }
    if (a == 0 && battle_actor_is_side_one(u)) {
        return 1;
    }
    if (b == 0 && !battle_actor_is_side_one(u)) {
        return 1;
    }
    /* The fallback checks both class bytes in order and consumes the first matching filter. */
    if (class_ids_are_equivalent(a, id)) {
        *pa = 0;
        return 0;
    }
    if (class_ids_are_equivalent(b, id)) {
        *pb = 0;
        return 0;
    }
    return 1;
}

/* Set the draw callback, pose counters, first selector, height mask and initial opacity. */
static __inline__ void initialize_fields(SceneBody *record, s32 state,
                                        s32 flip, DrawActor descriptor,
                                        s32 fill_size, s32 *scene_word)
{
    s32 sceneValue;

    record->active = 1;
    sceneValue = *scene_word;
    record->state = state;
    record->sequence = -1;
    record->sequenceTimer = 0;
    record->sequenceFlags = 0;
    record->field_12C = 0;
    record->descriptor = descriptor;
    record->field_13A = flip;
    record->field_12C = 0;
    record->field_130 = 1.0f;
    record->field_128 = 0;
    record->field_145 = 1;
    record->field_13C = sceneValue;
    func_0002CD70(record, 0xFF, fill_size);
}

/*
 * Copy supplied class IDs unless they are -1, then initialize the pose and both 16 byte
 * ranges.
 */
static __inline__ void initialize_body(SceneBody *record, s32 state,
                                      s32 primary_class_id, s32 secondary_class_id, s32 flip,
                                      DrawActor descriptor, s32 fill_size, s32 *scene_word,
                                      s32 kind)
{
    /* KMC barrier: 4-deep loop weight preserves constant and cursor register allocation. */
    do { do { do {
        do {
            if (primary_class_id != -1) record->source = primary_class_id;
        } while (0);
    } while (0); } while (0); } while (0);
    record->animation = state;
    /* KMC barrier: 2-deep loop weight preserves body initialization register allocation. */
    do {
        do {
            if (secondary_class_id != -1) record->variant = secondary_class_id;
        } while (0);
        /* Keep both inline expansions for pre-reload argument scheduling.
         * KMC's late jump pass merges their identical emitted bodies. */
        if (kind) {
            initialize_fields(record, state, flip, descriptor, fill_size, scene_word);
        } else {
            initialize_fields(record, state, flip, descriptor, fill_size, scene_word);
        }
        bzero((u8 *)record + 0x10, 0x10);
    } while (0);
}

/*
 * Create one body per nonnull primary child. Write each scene slot at that child's index in
 * slots. Return the slot for child zero, or zero if that child is absent. The callers prefill
 * four words with -1 and stop at the first gap.
 */
s32 cutscene_create_roster_actor_bodies(s32 *slots, BattleRosterRecord *actor, s32 actor_index, s32 flip,
                  s32 primary_class_id, s32 secondary_class_id, u8 seen_leader)
{
    SceneBody *record;
    s32 first_body_slot;
    s32 kind;
    s32 i;
    s32 slot;
    s32 state;
    DrawActor descriptor = func_0029EAFC;
    u8 stored_actor_index;
    s32 special_body_kind;
    s32 fill_size;
    SlotWord slotBits;
    s32 *scene_word;

    first_body_slot = 0;
    kind = 0;
    /* Secondary class tests take priority. Only a later primary 0x87 can reach kind 4. */
    if (battle_actor_secondary_class_is_one(actor) == 1) {
        kind = 1;
    } else if (battle_actor_secondary_class_is_10_25_or_123(actor) == 1) {
        kind = 2;
    } else if (primary_class_id == 0x87) {
        if (seen_leader == 1) kind = 4;
    } else if (primary_class_id == 0xA1) {
        kind = 2;
    } else if (primary_class_id == 0x88) {
        kind = 2;
    }

    scene_word = &D_801CE8FC;
    fill_size = 0x10;
    i = 0;
    do {
        if (actor->primary_children[i] != 0) {
            /*
             * Reserve space for every child. A full scan leaves slot at 28 with no failure
             * branch.
             */
            for (slot = 0; slot < 0x1C; slot++) {
                if (g_cutscene_scene_manager->actors[slot] == 0) {
                    break;
                }
            }
            slots[i] = slot;
            if (i == 0) {
                first_body_slot = slot;
            }
            record = g_cutscene_scene_manager->actors[slot] = resource_alloc(0x150);
            bzero(record, 0x150);
            /*
             * Kind 2 gives only child 1 pose 60. Kind 4 gives it to every child. Others start
             * at 10.
             */
            if (i == 1 && kind == 2) {
                record->slot.value = slot & 0xFF;
                state = 0x3C;
            } else {
                special_body_kind = 4;
                if (kind == special_body_kind) {
                    /* Preserve the word bits through the alternate union view.
                     * KMC otherwise merges this arm with the earlier state-60 arm.
                     * This is a compiler-shape workaround, not a floating slot. */
                    slotBits.value = slot & 0xFF;
                    record->slot.floatView = slotBits.floatView;
                    state = 0x3C;
                } else {
                    record->slot.value = slot & 0xFF;
                    state = 0xA;
                }
            }
            initialize_body(record, state, primary_class_id, secondary_class_id, flip, descriptor,
                            fill_size, scene_word, kind);
            /* Both selectors start with flip. The separate draw flag byte starts clear. */
            record->field_146 = flip;
            record->facing = 0;
            record->x = ((BodySource *)actor->primary_children[i])->x;
            record->z = ((BodySource *)actor->primary_children[i])->z;
            /* KMC barrier: preserves constant reload ahead of kind comparison. */
            do { special_body_kind = 4; } while (0);
            /*
             * Kind 4 alone keeps the child's original Y instead of sampling height at X and Z.
             */
            if (kind != special_body_kind) {
                record->y = (s16)func_001FF7EC(record->x, record->z);
            } else {
                record->y = ((BodySource *)actor->primary_children[i])->y;
            }
            for (slot = 0; slot < 3; slot++) {
                record->scale[slot] = 1.0f;
                record->rotate[slot] = 0;
                record->field_142[slot] = 0xFF;
            }
            /*
             * Retain both indices so motion can find this child's coordinates after a slot
             * swap.
             */
            stored_actor_index = actor_index;
            record->field_147 = stored_actor_index;
            record->field_149 = i;
        }
    } while (++i < 3);
    return first_body_slot;
}

/* === Scripted roster placement === */

/*
 * Commands 0x45 and 0xAB take the side one filter first and the side zero filter second.
 * Use -1 for every populated row on that side, -2 to admit leaders immediately or 0 to
 * skip that side. Other tests can consume a class match from either filter.
 * This function returns zero for both commands. Only 0x45 passes flagC zero for the
 * extra pose selection in scenes -9 and -6.
 */
s32 cutscene_place_filtered_battle_roster(s32 bit8_class_filter, s32 other_class_filter, s32 flagC)
{
    /* Keep retail reloads of slots written by cutscene_create_roster_actor_bodies. */
    union {
        s32 write[4];
        volatile s32 read[4];
    } slots;
    s32 want[2];
    BattleRosterRecord *actor;
    u8 *scene_body;
    s32 actor_index;
    s32 j;
    s32 primary_class_id;
    s32 skip;
    s32 flip;
    s32 bit8_filter;
    s32 other_filter;
    u8 classByte;
    s32 mode;
    s32 isNine;
    s32 seen_leader;
    s32 isSix;
    s32 child_index;

    /*
     * For example, filters -1 and 0 admit populated side one rows to the scene checks and
     * reject side zero. Bit 8 selects the side and bit 9 marks the leader.
     */
    want[1] = other_class_filter;
    want[0] = bit8_class_filter;
    mode = D_8022AC80;
    isNine = mode == -9;
    seen_leader = 0;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = &g_battle_scene_context->roster[actor_index];
        if (actor->primary_class_id.word == 0) {
            continue;
        }
        bit8_filter = want[0];
        other_filter = want[1];
        primary_class_id = actor->primary_class_id.word;
        if (bit8_filter == -1 && battle_actor_is_side_one(actor)) {
            skip = 0;
        } else if (other_filter == -1 && !battle_actor_is_side_one(actor)) {
            skip = 0;
        } else if (bit8_filter == -2 && battle_actor_is_side_one(actor) && battle_actor_has_flag_9(actor)) {
            skip = 0;
        } else if (other_filter == -2 && !battle_actor_is_side_one(actor) && battle_actor_has_flag_9(actor)) {
            skip = 0;
        } else if (bit8_filter == 0 && battle_actor_is_side_one(actor)) {
            skip = 1;
        } else if (other_filter == 0 && !battle_actor_is_side_one(actor)) {
            skip = 1;
        } else {
            /*
             * A failed leader test also reaches this fallback. Compare the low primary byte
             * against both filters in order, even the one for the opposite side.
             */
            classByte = primary_class_id;
            if (class_ids_are_equivalent(bit8_filter, classByte)) {
                want[0] = 0;
                skip = 0;
            } else if (class_ids_are_equivalent(other_filter, classByte)) {
                want[1] = 0;
                skip = 0;
            } else {
                skip = 1;
            }
        }
        if (skip == 1) {
            continue;
        }
        /* Exclusion happens after consumption. A rejected row can use up the class match. */
        if ((D_8022AC80 == -3 || D_8022AC80 == -10) && cutscene_is_roster_actor_excluded(actor) == 1) {
            continue;
        }
        /* Retail retains this 28-step loop. The dead assignment prevents KMC
         * from reversing it to a count-down; its original purpose is unknown. */
        for (j = 0; j < 28; j++) {
            flip = j;
        }
        /* Rows below 4 set both body selectors to 1 at creation. */
        flip = actor->formation_row < 4;
        func_0002CD70(slots.write, 0xFF, 0x10);
        cutscene_create_roster_actor_bodies(slots.write, actor, actor_index, flip, actor->primary_class_id.word, actor->secondary_class_id.word, seen_leader);
        if (actor->primary_class_id.word == 0x87) {
            seen_leader = 1;
        }
        /*
         * These six IDs invert the local flip for pose selection after the body has stored its
         * selectors.
         */
        /* Separate arms preserve the constant's KMC allocation priority.
         * Combining all six cases into one test swaps saved registers. */
        if (D_8022A994 == 0x3D9 || D_8022A994 == 0x21F || D_8022A994 == 0xC6 || D_8022A994 == 0xF5) {
            flip = 1 - flip;
        } else if (D_8022A994 == 0x1E4 || D_8022A994 == 0x1E5) {
            flip = 1 - flip;
        }
        if (slots.read[0] == -1) continue;
        /* Compute this in the outer body so KMC keeps the saved mode live. */
        isSix = mode == -6;
        child_index = 0;
        do {
            /* A separate initial value keeps KMC from hoisting the flag
             * comparison. Assigning in the condition retains the direct
             * failure edge to default placement. */
            s32 allow = 0;
            /*
             * Bit 1 requests the 0x1C offset except for a side one leader. Otherwise scenes -9
             * and -6 can use 0x1A when flip is 1 and flagC is zero. Both paths call
             * func_0029E70C to find opcode 4 and back up two records, even if the pose setter
             * skipped the request.
             */
            if (battle_actor_has_flag_1(actor) && (!battle_actor_is_side_one(actor) || !battle_actor_has_flag_9(actor))) {
                scene_body = (u8 *)g_cutscene_scene_manager->actors[slots.read[child_index]];
                cutscene_actor_set_battle_pose(slots.read[child_index], -1, -1, ((SceneBody *)scene_body)->animation + 0x1C, -1, -1, 0, 1);
                func_0029E70C(scene_body);
            } else if ((isNine || isSix) && (allow = ((flip == 1) & (flagC == 0))) != 0) {
                scene_body = (u8 *)g_cutscene_scene_manager->actors[slots.read[child_index]];
                cutscene_actor_set_battle_pose(slots.read[child_index], -1, -1, ((SceneBody *)scene_body)->animation + 0x1A, -1, -1, 0, 1);
                func_0029E70C(scene_body);
            } else {
                cutscene_actor_set_battle_pose(slots.read[child_index], -1, -1, -1, -1, -1, 0, 1);
            }
            child_index++;
        } while (slots.read[child_index] != -1);
    }
    /* Put eligible leaders in the first two slots after all bodies have been placed. */
    func_002AB574();
    return 0;
}

/* Query 0xA1 returns 0 for a missing or unassigned body, 1 for side zero or 2 for side one. */
s32 cutscene_actor_get_battle_side_code(s32 body_slot)
{
    QueryActor *scene_body = (QueryActor *)g_cutscene_scene_manager->actors[body_slot];
    u8 battle_roster_index;

    if (scene_body == 0 || (battle_roster_index = scene_body->battle_roster_index) == 0xFF) {
        return 0;
    }

    if (battle_actor_is_side_one(&g_battle_scene_context->roster[battle_roster_index]) == 0) {
        return 1;
    }
    return 2;
}

/* === Battle context and player snapshot === */

/*
 * In mode 2, command 0x80000006 creates a cleared BattleSceneContext unless D_8022A981 is
 * nonzero. This function ignores commandWord and places the command stream at context offset
 * 0x57E0.
 */
void cutscene_init_battle_context(s32 commandWord)
{
    u8 *snapshot;
    s32 character_byte_offset;
    s32 index;
    u16 *halfword_cursor;

    if (D_8022A981 != 0) {
        return;
    }

    D_801CEAB0 = D_80196AED;
    battle_art_load_scene_tables();
    g_battle_scene_context = resource_alloc(sizeof(*g_battle_scene_context));
    bzero(g_battle_scene_context, sizeof(*g_battle_scene_context));
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;

    /*
     * Clash flag 0x08 or a nonzero session value enables this temporary copy. Teardown tests
     * the live flags again before restoration.
     */
    if ((g_battle_clash_descriptor.flags & 8) || (D_80197B60 != 0)) {
        snapshot = resource_alloc(0x298);
        /* The first 0x16C bytes contain the player soldier pool. */
        memcpy_aligned(snapshot, &g_player_soldier_pool, 0x16C);
        index = 0;
        character_byte_offset = 0;
        /* Store character HP and status separately after the special-pool snapshot. */
        halfword_cursor = (u16 *)snapshot;
        do {
            u8 *row = snapshot + index;
            index++;
            /*
             * For character i, the HP destination is 0xB6 halfwords beyond the moving cursor,
             * or byte offset 0x16C + 2 * i. The status destination is byte offset 0x234 + i.
             */
            halfword_cursor[0xB6] =
                *(u16 *)((u8 *)D_80193BD8 + character_byte_offset);
            row[0x234] =
                D_80193BF3[character_byte_offset];
            /*
             * Advance one player character row. The snapshot packs its 100 HP values together,
             * followed by all 100 status bytes.
             */
            character_byte_offset += 0x38;
            halfword_cursor++;
        } while (index < 100);
        /* The context stores the pointer at 0x607C. The snapshot ends at byte 0x297. */
        g_battle_scene_context->field_607C = (s32)snapshot;
    }

    func_00205220();
    func_00204F24();
    func_002057A0();
    func_001FFA8C();
    func_001FFAD0();
    func_001FB32C();
    func_00209170();
    battle_scene_prepare_roster(D_8022A7F0);
    func_0025FE4C();
}

/* Release the camera transform and clear its pointer in the scene manager. */
void cutscene_camera_free_transform(void) {
    resource_free(g_cutscene_scene_manager->transform);
    g_cutscene_scene_manager->transform = 0;
}

/* === Frame composition === */

/* Resume writing matrices and vertices after the entries already used this frame. */
static inline void begin_buffers(void)
{
    D_801969B0 = (DispatchMatrix *)g_active_frame_buffers->matrix_slots + gCardMatrixCount;
    D_80197178 = (CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0;
}

/* Convert both advanced buffer pointers back to frame counts. */
static inline void finish_buffers(void)
{
    gCardMatrixCount += D_801969B0 - ((DispatchMatrix *)g_active_frame_buffers->matrix_slots + gCardMatrixCount);
    D_800E79E0 += D_80197178 - ((CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0);
}

/*
 * Draw optional images around the actor queue, then panels, the battle fade and the final
 * pass.
 */
void cutscene_draw_battle_scene(void)
{
    D_8022A996 = D_800A81F0;
    begin_buffers();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (func_001F8DC4()) {
        func_001FC3BC((u8 *)&D_801D0770);
        emit_transform();
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)(u8)D_80220E70[0] << 24) | ((u8)D_80220E70[1] << 16) |
                                     ((u8)D_80220E70[2] << 8) | 255);
        func_001FEA1C(&D_801D0770);
        emit_transform();
        func_0029A930(0, 0);
    }
    func_001F8BDC(D_801CEAA8);
    cutscene_draw_battle_actors_and_objects();
    func_001F8BDC(D_801CEAA9);
    if (func_001F8DD0()) {
        func_001FC3BC((u8 *)&D_801D07A0);
        emit_transform();
        COMBAT_DRAW_PAIR(0xFA000000, ((u32)(u8)D_80220E70[0] << 24) | ((u8)D_80220E70[1] << 16) |
                                     ((u8)D_80220E70[2] << 8) | 255);
        func_001FED0C(&D_801D07A0);
        emit_transform();
        func_0029A930(1, 0);
        guTranslate(D_801969B0, 0.0f, 0.0f, -100.0f);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        func_0029B660();
    }
    func_001F8BDC(D_801CEAAA);
    /* Save buffer counts before the panel draw and pick up its updated counts afterward. */
    g_panel_list->fieldD2 = 0;
    finish_buffers();
    panel_list_draw();
    begin_buffers();
    g_panel_list->fieldD2 = 1;
    func_001F8BDC(D_801CEAAB);
    cutscene_draw_battle_fade();
    func_002a4044();
    /* Only a live context receives the per draw increment at 0x6080. */
    if (g_battle_scene_context != 0) ++g_battle_scene_context->field_6080;
    func_002A2AD0();
    finish_buffers();
}

/* === Profile query and scene slot swaps === */

/* Query 0x90 returns a profile for the slot, or -1 for a missing body or empty row. */
s32 cutscene_actor_get_alignment_profile(s32 slot)
{
    QueryActor *scene_body = (QueryActor *)g_cutscene_scene_manager->actors[slot];
    BattleRosterRecord *actor_record;
    s32 profile;
    s32 gender;
    s32 override_index;
    s32 primary_class_id;

    if (scene_body == 0) {
        return -1;
    }

    /*
     * Supply a body linked to a character. There is no guard here for index 0xFF or for
     * soldier members.
     */
    actor_record = &g_battle_scene_context->roster[scene_body->battle_roster_index];
    if (actor_record->primary_class_id.word == 0) {
        return -1;
    }

    profile = actor_record->alignment;
    /* Side selects the gender table directly. The two row strides are 0x38 and 0x34 bytes. */
    if (battle_actor_is_side_one(actor_record) == 0) {
        gender = D_80193BD4[actor_record->member_index * 56];
    } else {
        gender = D_80195574[actor_record->member_index * 52];
    }

    /* Capping at 98 gives three bands per gender, with boundaries at 33 and 66. */
    if (profile > 98) {
        profile = 98;
    }
    profile = gender * 3 + profile / 33;
    /* Keep the first key test separate so KMC reloads the loop base. */
    if (D_8022A921[0][0] != 0xFF) {
        primary_class_id = actor_record->primary_class_id.word;
        override_index = 0;
        /*
         * Each exact primary word match replaces the result. The last match before key 0xFF
         * wins.
         */
        do {
            if (table_002868F0[override_index].artKey == primary_class_id) {
                profile = table_002868F0[override_index].profile;
            }
            override_index++;
        } while (table_002868F0[override_index].artKey != 0xFF);
    }

    return profile;
}

/*
 * Command 0x92 swaps the requested slot with the first body of the first equivalent class. If
 * that row has no body, later rows are never considered.
 */
void cutscene_swap_actor_by_class(s32 requested_body_slot, s32 class_word) {
    u8 slot = requested_body_slot;
    u8 class_byte = class_word;
    s32 actor_index;
    s32 body_slot;
    s32 primary_class_id;
    s32 roster_offset;
    CutsceneSceneManager *scene;
    u8 *requested_body;
    u8 *matching_body;
    actor_index = 0;
    /* The 20 roster records start at context offset 0x1C4 with stride 0xF8. */
    roster_offset = 0x1C4;
    do {
        primary_class_id = ((BattleRosterRecord *)((u8 *)g_battle_scene_context + roster_offset))->primary_class_id.word;
        if (primary_class_id != 0 && class_ids_are_equivalent(primary_class_id, class_byte)) {
            break;
        }
        actor_index++;
        roster_offset += 0xF8;
    } while (actor_index < 20);
    if (actor_index < 20) {
        scene = g_cutscene_scene_manager;
        for (body_slot = 0; body_slot < 28; body_slot++) {
            /*
             * Body byte 0x147 identifies the row. Swapping leaves formation and motion data in
             * place.
             */
            if (scene->actors[body_slot] != 0 && ((u8 *)scene->actors[body_slot])[0x147] == actor_index) {
                matching_body = (u8 *)scene->actors[(u8)body_slot];
                requested_body = (u8 *)scene->actors[slot];
                scene->actors[(u8)body_slot] = requested_body;
                scene->actors[slot] = matching_body;
                if (matching_body != 0) {
                    ((SceneBody *)matching_body)->slot.value = slot;
                }
                if (requested_body != 0) {
                    ((SceneBody *)requested_body)->slot.value = (u8)body_slot;
                }
                return;
            }
        }
    }
}

/*
 * Command 0x95 subtracts one from the script cell before this call. Swap the first body on the
 * matching row with slot_word, leaving its formation coordinates intact.
 */
void cutscene_swap_actor_by_formation_cell(s32 slot_word, s32 cell) {
    u8 slot = slot_word;
    s32 i;
    s32 k;
    CutsceneSceneManager *d;
    u8 *a;
    u8 *b;
    BattleRosterRecord *u;
    s32 row;
    /* Three columns per row put script cell 5 at row 1, column 1. */
    row = cell / 3;
    for (i = 0; i < 20; i++) {
        u = &g_battle_scene_context->roster[i];
        if (u->primary_class_id.word != 0 && u->formation_row == row && u->formation_column == cell - u->formation_row * 3) {
            break;
        }
    }
    if (i < 20) {
        d = g_cutscene_scene_manager;
        for (k = 0; k < 28; k++) {
            if (d->actors[k] != 0 && ((u8 *)d->actors[k])[0x147] == i) {
                b = (u8 *)d->actors[(u8)k];
                a = (u8 *)d->actors[slot];
                d->actors[(u8)k] = a;
                d->actors[slot] = b;
                if (b != 0) {
                    ((SceneBody *)b)->slot.value = slot;
                }
                if (a != 0) {
                    ((SceneBody *)a)->slot.value = (u8)k;
                }
                return;
            }
        }
    }
}

/* === Scenario squad replacement === */

/*
 * Import the nonempty member positions of squad_source_index into free rows, link their
 * children and group the side one resources before advancing poses.
 */
/* The retail frame holds six parallel arrays of 18 words. They collect
 * distinct row descriptors, sort by the returned key, and submit equal-key
 * runs. Names retain offsets where the field meaning is not established. */
static void func_002ACA3C(s32 squad_source_index)
{
    s32 classes[18];
    u32 keys[18];
    s32 tags[18];
    s32 flagsA[18];
    s32 flagsB[18];
    s32 variants[18];
    s32 member_slot;
    s32 free_actor_index;
    s32 final_actor_index;
    s32 child_index;
    s32 special = 0;
    SquadRecord *squad_source = &g_squad_records[squad_source_index];
    /* Separate pointers keep the three phases' register lifetimes distinct. */
    RosterRow *actor;
    RosterRow *candidate;
    RosterRow *current;
    u32 count;
    u32 actor_or_resource_index;
    u32 index;
    u32 shift;
    u32 key;
    s32 tag;
    s32 resource_flag_a;
    s32 resource_flag_b;
    u32 run;

    for (member_slot = 0; member_slot < 5; member_slot++) {
        if (squad_source->members[member_slot] == 0) continue;
        /* Each populated member needs a free row. A failed search would leave index 20. */
        for (free_actor_index = 0; free_actor_index < 20; free_actor_index++) {
            if (g_battle_scene_context->roster[free_actor_index].primary_class_id.word == 0) break;
        }
        actor = &g_battle_scene_context->roster[free_actor_index];
        /*
         * Test the destination before import. Once set, special remains set for later
         * soldiers.
         */
        if (battle_actor_has_flag_9(actor) &&
            class_get_leadership(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low) == 2) {
            special = 1;
        }
        if (squad_source->members[member_slot] < 100U) {
            battle_roster_init_actor_from_scenario_member(actor, squad_source->members[member_slot]);
            /* A position encodes row times three plus column. */
            actor->formation_column = (u8)(squad_source->positions[member_slot] % 3U);
            actor->formation_row = (u8)(squad_source->positions[member_slot] / 3U);
            battle_roster_setup_actor_at_formation_position(actor, 0);
        } else {
            /*
             * Soldiers start from scenario row zero, then take their own member index and HP.
             * Persistent status 0x04 sets battle flag 0x02.
             */
            battle_roster_init_actor_from_scenario_member(actor, 0);
            actor->formation_column = (u8)(squad_source->positions[member_slot] % 3U);
            actor->formation_row = (u8)(squad_source->positions[member_slot] / 3U);
            actor->member_index = squad_source->members[member_slot];
            actor->hp = D_8019532C[actor->member_index];
            if (D_80195480[actor->member_index] & 4) actor->battle_flags |= 2;
            battle_roster_setup_actor_at_formation_position(actor, special);
        }
        for (child_index = 0; child_index < 3; child_index++) {
            if (actor->primary_children[child_index]) battle_scene_append_primary_node(actor->primary_children[child_index]);
            if (actor->secondary_children[child_index]) battle_scene_append_secondary_node(actor->secondary_children[child_index]);
        }
    }

    count = 0;
    for (actor_or_resource_index = 0; actor_or_resource_index < 20; actor_or_resource_index++) {
        candidate = battle_roster_lookup_actor(actor_or_resource_index);
        if (!candidate || battle_actor_is_side_zero(candidate)) continue;
        tag = battle_actor_find_weapon(candidate);
        resource_flag_b = battle_actor_is_side_one(candidate);
        resource_flag_a = resource_flag_b;
        /*
         * Deduplicate on primary class, weapon and both copies of the side value. The
         * secondary class is carried along but does not participate in this comparison.
         */
        for (index = 0; index < count; index++) {
            if (candidate->primary_class_id.word == classes[index] && tag == tags[index] &&
                resource_flag_a == flagsA[index] && resource_flag_b == flagsB[index]) break;
        }
        if (index < count) continue;
        index = 0;
        key = func_002015C8(candidate->primary_class_id.word, candidate->secondary_class_id.word, resource_flag_a, resource_flag_b);
        /*
         * Insert by the low 12 bits returned by func_002015C8, keeping equal keys together.
         * All six arrays have room for 18 entries.
         */
        for (; index < count; index++) {
            if (key < keys[index]) break;
        }
        for (shift = count; shift > index; shift--) {
            classes[shift] = classes[shift - 1];
            variants[shift] = variants[shift - 1];
            keys[shift] = keys[shift - 1];
            tags[shift] = tags[shift - 1];
            flagsA[shift] = flagsA[shift - 1];
            flagsB[shift] = flagsB[shift - 1];
        }
        classes[shift] = candidate->primary_class_id.word;
        variants[shift] = candidate->secondary_class_id.word;
        keys[shift] = key;
        tags[shift] = tag;
        flagsA[shift] = resource_flag_a;
        flagsB[shift] = resource_flag_b;
        count++;
    }

    if (count) {
        for (actor_or_resource_index = 0; actor_or_resource_index < count; actor_or_resource_index += run) {
            /* The loop compares run alone with count, even when the base index is nonzero. */
            for (run = 1; run < count; run++) {
                if (keys[actor_or_resource_index + run] != keys[actor_or_resource_index]) break;
            }
            func_00207658(&classes[actor_or_resource_index], &variants[actor_or_resource_index],
                &flagsB[actor_or_resource_index], &flagsA[actor_or_resource_index], &tags[actor_or_resource_index], run);
        }
        for (final_actor_index = 0; final_actor_index < 20; final_actor_index++) {
            current = battle_roster_lookup_actor(final_actor_index);
            if (current && !battle_actor_is_side_zero(current)) battle_actor_advance_child_poses(current);
        }
    }
}

#define WORD(p, o) (*(s32 *)((u8 *)(p) + (o)))

/*
 * Command 0x96 replaces side one with scenario squad 30. The interpreter supplies a
 * commandWord, but this routine uses a literal for both the import and the squad index.
 * Change both sites together when selecting another squad.
 *
 * For each side one row, release its body key, remove the linked child pairs and clear
 * the entire BattleRosterRecord. The primary child gates both removals. Every occupied
 * primary slot must have a secondary partner because both words at offset 0x18 are
 * cleared before either removal.
 */
void cutscene_replace_side_one_with_squad_30(s32 commandWord)
{
    s32 actor_index;
    u32 child_index;
    BattleRosterRecord *actor;
    void *primary_child;

    actor_index = 0;
    do {
        actor = battle_roster_lookup_actor(actor_index);
        if (battle_actor_is_side_one(actor) != 0) {
            func_00207C08(actor->body_resource_key);
            /* Indexing from one base keeps the partner access as an offset of
             * the same strength-reduced pointer; a second cursor would need
             * another callee-saved register. */
            child_index = 0;
            do {
                primary_child = actor->primary_children[child_index];
                if (primary_child != 0) {
                    WORD(primary_child, 0x18) = 0;
                    WORD(actor->secondary_children[child_index], 0x18) = 0;
                    func_001F0F90(actor->primary_children[child_index]);
                    battle_scene_remove_secondary_node(actor->secondary_children[child_index]);
                    actor->primary_children[child_index] = 0;
                    actor->secondary_children[child_index] = 0;
                }
                child_index += 1;
            } while (child_index < 3);
            bzero(actor, 0xF8);
        }
        actor_index += 1;
    } while (actor_index < 20);
    /* The imported squad and the side descriptor must refer to the same index. */
    func_002ACA3C(30);
    g_battle_side1_source.squad_index = 30;
}

/* === Filtered motion and completion === */

/*
 * Command 0xA4 selects side one for modes below 3 and side zero otherwise. Modes 0 and 3
 * include all assigned bodies on that side, 1 and 4 require leaders, and 2 and 5 exclude
 * leaders.
 */
void cutscene_start_filtered_roster_motion(s32 mode)
{
    u8 *states;
    s32 i;
    s32 filter;
    BodyActor *actor;
    BattleRosterRecord *unit;
    BodySource *source;
    s32 isLeader;
    s32 animation;

    /* KMC schedules this global load into the two-word entry preamble. */
    states = g_cutscene_scene_manager->states;
    if (states == 0) {
        u8 n;

        states = resource_alloc(0x1D);
        g_cutscene_scene_manager->states = states;
        for (n = 0; n < 0x1C; n++) {
            states[n] = 4;
        }
    }
    /*
     * Clearing this shared byte changes the final pose of every state 2 slot, including any
     * still moving from an earlier command.
     */
    states[0x1C] = 0;
    filter = mode % 3;

    for (i = 0; i < 0x1C; i++) {
        actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
        if (actor == 0) {
            continue;
        }
        if (actor->unitIndex == 0xFF) {
            continue;
        }
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        /* isLeader holds the side test. The separate bit 9 test below decides leadership. */
        isLeader = battle_actor_is_side_one(unit) != 0;
        if (mode < 3) {
            if (isLeader == 0) {
                continue;
            }
        } else if (isLeader == 1) {
            continue;
        }
        if (filter == 1) {
            if (battle_actor_has_flag_9(unit) == 0) {
                continue;
            }
        } else if (filter == 2 && battle_actor_has_flag_9(unit) != 0) {
            continue;
        }
        source = unit->primary_children[actor->sourceIndex];
        /*
         * Bodies already within both tolerances skip the starting pose and keep their state.
         */
        if ((s16)func_002A0A68(actor, actor->x, actor->z, source->x, source->z) == 3) {
            continue;
        }

        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1) {
            /* OR with 9 leaves 0x3B unchanged for source 1. Other sources request pose 9. */
            animation = (actor->sourceIndex == 1 ? 0x3B : 0) | 9;
        } else {
            animation = 9;
        }
        cutscene_actor_set_battle_pose(i, unit->primary_class_id.word, unit->secondary_class_id.word, animation, isLeader, isLeader, 0, 1);
        states[i] = 1;
    }
}

/*
 * Advance all 28 slot states. State 4 is idle. A scan that visits any other state retains the
 * array, so the script sees completion one scan after the last slot becomes idle.
 */
void cutscene_update_roster_motion(void)
{
    u8 *initialStates;
    u8 *states;
    u8 anyActive;
    s16 i;
    s32 slot;
    u8 *state;
    BodyActor *actor;
    BattleRosterRecord *unit;
    s16 animation;

    /* Keep the initial null check separate from the loop's state pointer. */
    initialStates = g_cutscene_scene_manager->states;
    anyActive = 0;
    if (initialStates == 0) {
        return;
    }

    states = initialStates;
    for (i = 0; i < 0x1C; i++) {
        slot = i;
        state = &states[slot];
        if (*state == 4) {
            continue;
        }
        /* Every active slot needs a body with a valid roster index until it returns to 4. */
        actor = (BodyActor *)g_cutscene_scene_manager->actors[slot];
        anyActive = 1;
        animation = 0;
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1) {
            /*
             * The paired base is 50. The pose setter can reject a direct request in this
             * range.
             */
            animation = actor->sourceIndex == 1 ? 0x32 : 0;
        }
        /* Keep both refresh paths explicit for KMC's common-tail merge.
         * The extra animation offset belongs only to state 2. */
        switch (*state) {
            /* Already at the target. Wait only for the pose and request the base animation. */
            case 5:
                if (cutscene_actor_is_battle_pose_pending(slot) != 0) {
                    continue;
                }
                cutscene_actor_set_battle_pose(slot, -1, -1, animation, -1, -1, 0, 1);
                *state = 4;
                break;
            /* Wait for the starting pose, then begin the move to the child coordinates. */
            case 1:
                if (cutscene_actor_is_battle_pose_pending(slot) == 0) {
                    *state = 2;
                    func_002AB0F8(actor, (struct BodyUnit *)unit);
                }
                break;
            /*
             * Once motion finishes, the shared byte chooses between the base and base plus 8.
             */
            case 2:
                if (cutscene_actor_get_motion_remaining(slot) != 0) {
                    continue;
                }
                if (states[0x1C] == 0) {
                    animation += 8;
                }
                cutscene_actor_set_battle_pose(slot, -1, -1, animation, -1, -1, 0, 1);
                *state = 4;
                break;
        }
    }
    if (!anyActive) {
        resource_free(states);
        g_cutscene_scene_manager->states = 0;
    }
}

/* Commands 0x40 and 0xA5 test whether the states pointer at manager offset 0x1CA8 exists. */
int cutscene_has_roster_motion_states(void) {
    return g_cutscene_scene_manager->states != 0;
}

/* === Member selection and persistent status === */

/*
 * Command 0xA6 swaps the first body of the matching side one member into destination.
 * memberPosition indexes the squad's five member bytes directly, starting at zero.
 */
void cutscene_swap_actor_by_side_one_member(s32 destination, s32 memberPosition)
{
    u8 roster;
    u8 i;
    s32 destinationSlot;
    s32 rosterOffset;
    u8 *members;
    s32 wantedMember;
    BattleRosterRecord *unit;
    u8 j;
    CutsceneSceneManager *scene;
    BodyActor *moving;
    BodyActor *displaced;

    /* KMC schedules this byte load into the two-word entry preamble. */
    roster = g_battle_side1_source.squad_index;
    i = 0;
    destinationSlot = (u8)destination;
    /* Squad entries are 25 bytes apart. Use the member ID stored at the requested position. */
    rosterOffset = roster * 25;
    /* Address arithmetic preserves KMC's separate table-base addition. */
    members = (u8 *)(rosterOffset + (u32)D_801971F2);
    wantedMember = members[memberPosition];

    for (; i < 20; i++) {
        unit = &g_battle_scene_context->roster[i];
        if (battle_actor_is_side_one(unit) == 0) {
            continue;
        }
        if (unit->member_index != wantedMember) {
            continue;
        }
        if (unit->primary_class_id.word == 0) {
            continue;
        }

        scene = g_cutscene_scene_manager;
        for (j = 0; j < 0x1C; j++) {
            moving = (BodyActor *)scene->actors[j];
            if (moving == 0) {
                continue;
            }
            if (moving->unitIndex != i) {
                continue;
            }
            displaced = (BodyActor *)scene->actors[destinationSlot];
            scene->actors[j] = displaced;
            scene->actors[destinationSlot] = moving;
            moving->slot = destinationSlot;
            if (displaced != 0) {
                displaced->slot = j;
            }
            return;
        }
        /* Stop after the first matching roster row even if it had no body. */
        return;
    }
}

/* Return 1 for zero persistent HP or status mask 0x04. Context 1 bypasses both tests. */
u8 cutscene_is_roster_actor_excluded(void *actor)
{
    BodyFilterRow *actor_view = actor;
    u8 context;
    u8 excluded;
    s32 uses_army_roster;
    u8 member_index;
    s32 member_byte_offset;
    s32 blocked;

    /* Keep this byte load in the folded entry. */
    context = D_8022A7F0;
    excluded = 0;
    if (context == 1) {
        return 0;
    }
    /*
     * The actor's side selects the squad. Indices below 30 use player records, all others use
     * scenario records.
     */
    if (battle_actor_is_side_zero(actor) != 0) {
        uses_army_roster = g_battle_side0_source.squad_index < 30;
    } else {
        uses_army_roster = g_battle_side1_source.squad_index < 30;
    }
    if (uses_army_roster) {
        member_index = actor_view->member_index;
        /*
         * Character rows use byte strides. Soldier tables take the full member index from 100
         * up.
         */
        if (member_index < 100) {
            member_byte_offset = member_index * 0x38;
            if (*(u16 *)((u8 *)D_80193BD8 + member_byte_offset) == 0) {
                excluded = 1;
            }
            blocked = D_80193BF3[member_byte_offset] & 4;
        } else {
            if (g_player_soldier_hp_table[member_index] == 0) {
                excluded = 1;
            }
            blocked = D_80191010[member_index] & 4;
        }
    } else {
        member_index = actor_view->member_index;
        if (member_index < 100) {
            /* Scenario characters occupy 0x34 bytes each, four fewer than the player rows. */
            member_byte_offset = member_index * 0x34;
            if (*(u16 *)((u8 *)D_80195578 + member_byte_offset) == 0) {
                excluded = 1;
            }
            blocked = D_80195593[member_byte_offset] & 4;
        } else {
            if (D_8019532C[member_index] == 0) {
                excluded = 1;
            }
            blocked = D_80195480[member_index] & 4;
        }
    }
    if (blocked != 0) {
        excluded = 1;
    }
    return excluded;
}

/* Keep the repeated angle constants separate so each camera path loads its own pair. */
static const double s_camera_padding = 0.0;
const double D_8023EBE0 = 160.0;
const double D_8023EBE8 = 120.0;
const double D_8023EBF0 = 180.0;
const double D_8023EBF8 = 3.141592653589793;
const double D_8023EC00 = 180.0;
const double D_8023EC08 = 3.141592653589793;
static const double D_8023EC10 = 180.0;
static const double D_8023EC18 = 3.141592653589793;
static const double D_8023EC20 = 0.005;
static const double D_8023EC28 = 0.5;
static const double D_8023EC30 = 3.141592653589793;
static const double D_8023EC38 = -90.0;
static const double D_8023EC40 = 3.141592653589793;
static const double D_8023EC48 = -90.0;
static const double D_8023EC50 = 1.0;
static const double s_pose_padding = 0.0;
