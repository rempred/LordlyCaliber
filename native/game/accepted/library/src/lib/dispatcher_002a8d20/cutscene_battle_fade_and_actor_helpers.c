/*
 * Battle cutscene fades, actor tint, context release and army equipment import. The scene
 * manager holds two clocks. field_1CAC darkens the frame and field_1CA4 can fade the actor
 * drawn over it.
 *
 * Adjust the 60 update duration for the black layer. To change who remains visible, check
 * cutscene_actor_uses_fade_redraw and slot order. Equipment edits for an imported army member
 * belong in cutscene_init_battle_actor_from_army_class.
 */

#include "game/battle_roster_record.h"
#include "game/battle_scene.h"
#include "game/boot_memory_copy.h"
#include "game/class_comparison.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_view.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

typedef float f32;

extern float D_801D06FC;
extern s32 D_8022AB18[][2];
extern s32 D_801CEAB0;
extern u8 *D_801D06F4;
extern u8 D_80193BD1[][0x38];
extern u8 D_80193BD2[][0x38];

void *resource_alloc(unsigned int);
void guScale(void *, float, float, float);
int cutscene_actor_uses_fade_redraw(u8 *);

void func_00205760(int);
void func_00205778(int);
void *resource_free(void *);
void battle_art_free_scene_tables(void);
void func_001FF108(void);
void func_002091F4(void);
void battle_scene_release_cached_resources(void);
void func_00205228(void);
void func_00204F2C(void);
void func_002057DC(void);

void cutscene_actor_emit_position_tint(u8 *obj);

/* === Black layer and actor redraw === */

/*
 * Command 0xA9 installs a fresh DispatchCounter at zero. Repeating this call replaces the
 * pointer without freeing the previous counter here.
 */
void cutscene_start_battle_fade(void)
{
    DispatchCounter *counter = resource_alloc(sizeof(*counter));

    g_cutscene_scene_manager->field_1CAC = counter;
    counter->duration = 60;
    counter->elapsed = 0;
}

/* Advance once per call up to duration. The completed counter remains installed. */
void cutscene_update_battle_fade(void)
{
    DispatchCounter *counter;
    if (g_cutscene_scene_manager != 0) {
        counter = (DispatchCounter *)g_cutscene_scene_manager->field_1CAC;
        if (counter != 0 && counter->elapsed < counter->duration) {
            ++counter->elapsed;
        }
    }
}

#define ACTOR(index) ((DispatchActor *)g_cutscene_scene_manager->actors[index])
#define ACTOR_FADE ((struct SceneTransition *)g_cutscene_scene_manager->field_1CA4)

/*
 * Draw the black rectangle when a counter exists, then redraw only the first eligible body.
 * Mode 4 adds a separate pass and uses the scene transition to reduce actor opacity.
 */
void cutscene_draw_battle_fade(void)
{
    DispatchCounter *counter = (DispatchCounter *)g_cutscene_scene_manager->field_1CAC;
    DispatchActor *actor;
    struct SceneTransition *fade;
    int index, alpha;
    u8 saved_alpha;

    if (counter == 0) return;
    /* Integer division gives alpha 127 at update 30 of 60, then 255 at completion. */
    alpha = counter->elapsed < counter->duration ? counter->elapsed * 255 / counter->duration : 255;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD9C0F9FA, 0);
    COMBAT_DRAW_PAIR(0xFA000000, alpha & 255);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    cutscene_camera_emit_view();
    /* Slot order breaks ties among sources 0x51 through 0x53 and 0xA3. */
    for (index = 0; index < 28; index++) {
        actor = ACTOR(index);
        if (actor == 0 || (u8)cutscene_actor_uses_fade_redraw((u8 *)actor) != 1) continue;
        guScale(D_801969B0, D_801D06FC, D_801D06FC, D_801D06FC);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022AB18);
        /* Use the third actor matrix and recalculate the position tint for this pass. */
        memcpy_aligned(D_801969B0, &actor->transforms[2], sizeof(DispatchMatrix));
        COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
        cutscene_actor_emit_position_tint((u8 *)actor);
        if (ACTOR_FADE && ACTOR_FADE->mode == 4) {
            func_00205760(1);
            actor->draw(actor, 255, 0);
            func_00205778(1);
        }
        /* The temporary override applies to the draw with final argument 1 only. */
        saved_alpha = actor->alpha;
        fade = ACTOR_FADE;
        actor->alpha = 255;
        if (fade && fade->mode == 4) {
            /* This divisor comes from the mode 4 transition and must be nonzero. */
            actor->alpha = 255 - (u8)(fade->elapsed * 255 / fade->duration);
        }
        actor->draw(actor, 255, 1);
        actor->alpha = saved_alpha;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        break;
    }
}

/* === Battle resources and tint === */

/*
 * Release scene tables, caches and the context if present. The player HP and status restore
 * loop lives in battle_scene_teardown and is absent from this path.
 */
void cutscene_release_battle_context(void)
{
    if (g_battle_scene_context != 0) {
        battle_art_free_scene_tables();
        func_001FF108();
        func_002091F4();
        battle_scene_release_cached_resources();
        func_00205228();
        func_00204F2C();
        func_002057DC();
        resource_free(g_battle_scene_context);
        g_battle_scene_context = 0;
    }
}

/* Emit the environment color interpolated between two RGB triples for this actor. */
void cutscene_actor_emit_position_tint(u8 *obj) {
    const struct BodyActor *actor = (const struct BodyActor *)obj;
    /* Despite its name, y measures the shifted sum of X and Z. */
    f32 y = actor->x + 152.0f + actor->z + 38.0f;
    u8 *colors = &D_801D06F4[D_801CEAB0 * 6];
    f32 distance;
    f32 red;
    f32 green;
    f32 blue;
    CombatDrawCommand *gfx;
    if (y < 0.0f) {
        y = 0.0f;
    } else if (380.0f < y) {
        y = 380.0f;
    }
    /* At the low end use bytes 3 to 5 of the six byte row. At 380 use bytes 0 to 2. */
    distance = 380.0f - y;
    red = distance * (colors[3] - (f32)colors[0]) / 380.0f + colors[0];
    green = distance * (colors[4] - (f32)colors[1]) / 380.0f + colors[1];
    blue = distance * (colors[5] - (f32)colors[2]) / 380.0f + colors[2];
    gfx = g_display_list_cursor++;
    gfx->first = 0xFB000000;
    gfx->second = ((u32)red << 24) | (((u32)green & 0xFF) << 16) | (((u32)blue & 0xFF) << 8) | 1;
}

/* === Army equipment import === */

/*
 * Import the first army member whose primary class is equivalent to class_id. Return 1 without
 * writing actor if no row matches, or 0 after filling and adjusting equipment.
 */
int cutscene_init_battle_actor_from_army_class(u8 class_id, BattleRosterRecord *actor)
{
    u8 member, primary_class, alternate_class;

    for (member = 0; member < 100; member++) {
        if (class_ids_are_equivalent(D_80193BD1[member][0], class_id) == 1) {
            break;
        }
    }
    if (member >= 100) {
        return 1;
    }
    /* Use the matched member's class pair for defaults, even if the requested ID differs. */
    primary_class = D_80193BD1[member][0];
    alternate_class = D_80193BD2[member][0];
    battle_roster_init_actor_from_army_member(actor, member);
    /* Keep every nonzero imported slot during the default pass. */
    if (actor->equipment_slot_0 == 0) {
        actor->equipment_slot_0 = class_get_default_equipment_slot_0(primary_class, alternate_class);
    }
    if (actor->equipment_slot_1 == 0) {
        actor->equipment_slot_1 = class_get_default_equipment_slot_1(primary_class, alternate_class);
    }
    if (actor->equipment_slot_2 == 0) {
        actor->equipment_slot_2 = class_get_default_equipment_slot_2(primary_class, alternate_class);
    }
    if (actor->equipment_slot_3 == 0) {
        actor->equipment_slot_3 = class_get_default_equipment_slot_3(primary_class, alternate_class);
    }
    /* Apply the element offset to every 0xE9, including items already equipped on import. */
    if (actor->equipment_slot_0 == 0xE9) {
        actor->equipment_slot_0 += actor->element;
    }
    if (actor->equipment_slot_1 == 0xE9) {
        actor->equipment_slot_1 += actor->element;
    }
    if (actor->equipment_slot_2 == 0xE9) {
        actor->equipment_slot_2 += actor->element;
    }
    if (actor->equipment_slot_3 == 0xE9) {
        actor->equipment_slot_3 += actor->element;
    }
    return 0;
}
