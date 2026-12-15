/*
 * Copy actor HP to player or scenario records and soldier HP tables. Expire
 * three timed panels and step the scene progress counter via func_0021AE6C.
 */
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/cutscene_panels.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"

typedef float f32;

s32 func_0020BFE4(void);
void *battle_roster_lookup_actor(unsigned int index);

extern s32 D_801CE8C4;
extern u16 g_player_soldier_hp_table[];
extern u16 D_8019532C[];

void func_0021B0A0(void)
{
    f32 camera_step;
    Panel *panel_b;
    Panel *panel_c;
    Panel *panel_a;
    s32 squad_source_index;
    s32 actor_index;
    s32 uses_army_roster;
    u8 army_member_index;
    u8 scenario_member_index;
    u8 timer_b;
    u8 timer_c;
    u8 timer_a;
    BattleSceneContext *scene_ctx_b;
    BattleSceneContext *scene_ctx_c;
    BattleSceneContext *scene_ctx_a;
    BattleRosterRecord *actor;
    u16 *army_special_member_hp;
    u16 *scenario_special_member_hp;

    actor_index = 0;
    army_special_member_hp = g_player_soldier_hp_table;
    scenario_special_member_hp = D_8019532C;
    do {
        actor = battle_roster_lookup_actor(actor_index);
        if ((actor != 0) && (battle_actor_has_flag_12(actor) == 0) &&
            (actor->member_index != 0)) {
            if (battle_actor_is_side_zero(actor) != 0) {
                squad_source_index = g_battle_side0_source.squad_index;
                uses_army_roster = squad_source_index < 0x1E;
            } else {
                squad_source_index = g_battle_side1_source.squad_index;
                uses_army_roster = squad_source_index < 0x1E;
            }
            if (uses_army_roster != 0) {
                army_member_index = actor->member_index;
                if (army_member_index < 0x64U) {
                    g_player_character_records[army_member_index].record.hp = actor->hp;
                } else {
                    army_special_member_hp[army_member_index] =
                        actor->hp;
                }
            } else {
                scenario_member_index = actor->member_index;
                if (scenario_member_index < 0x64U) {
                    g_scenario_character_records[scenario_member_index].hp = actor->hp;
                } else {
                    scenario_special_member_hp[scenario_member_index] =
                        actor->hp;
                }
            }
        }
        actor_index += 1;
    } while (actor_index < 0x14);

    scene_ctx_a = g_battle_scene_context;
    timer_a = scene_ctx_a->field_56C4[0x80];
    if (timer_a != 0) {
        scene_ctx_a->field_56C4[0x80] = timer_a - 1;
    } else {
        panel_a = *(Panel **)&scene_ctx_a->field_56C4[0x84];
        if (panel_a != 0) {
            panel_destroy(panel_a);
            *(s32 *)&g_battle_scene_context->field_56C4[0x84] = 0;
        }
    }

    scene_ctx_b = g_battle_scene_context;
    timer_b = scene_ctx_b->field_56C4[0x81];
    if (timer_b != 0) {
        scene_ctx_b->field_56C4[0x81] = timer_b - 1;
    } else {
        panel_b = *(Panel **)&scene_ctx_b->field_56C4[0x88];
        if (panel_b != 0) {
            panel_destroy(panel_b);
            *(s32 *)&g_battle_scene_context->field_56C4[0x88] = 0;
        }
    }

    scene_ctx_c = g_battle_scene_context;
    timer_c = scene_ctx_c->field_56C4[0x10C];
    if (timer_c != 0) {
        scene_ctx_c->field_56C4[0x10C] = timer_c - 1;
    } else {
        panel_c = (Panel *)scene_ctx_c->message_panel;
        if (panel_c != 0) {
            panel_destroy(panel_c);
            g_battle_scene_context->message_panel = 0;
        }
    }

    if (D_801CE8C4 != 0) {
        if (func_0020BFE4() != 0) {
            camera_step = 1.0f;
        } else {
            camera_step = 1.6f;
        }
    } else {
        camera_step = 0.0f;
    }
    func_0021AE6C(camera_step, 0);
}
