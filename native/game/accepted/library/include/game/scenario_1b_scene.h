#ifndef OB64_SCENARIO_1B_SCENE_H
#define OB64_SCENARIO_1B_SCENE_H
#include "game/scenario_1b_sprite.h"
#include "game/cutscene_panels.h"

typedef struct ParticleNode {
    u8 active, field01, field02;
    s8 duration;
    s32 count;
    u8 first[56], second[56];
    float x, y;
    struct ParticleNode *previous, *next;
} ParticleNode;
typedef struct {
    s32 list, slot, primary, mirror, x, y, timer;
    u8 active, pad[3];
} SpritePosition;
typedef struct {
    s32 list, slot, primary, mirror;
    float x, y;
    s32 timer;
    u8 active, pad[3];
    float vx, vy;
} MovingSlot;
#define ITEM_ID_MASTABAS_BARRIER 30

#define SCENARIO_END_TRANSFORM_PHASE_IDLE        0
#define SCENARIO_END_TRANSFORM_PHASE_SCAN        1
#define SCENARIO_END_TRANSFORM_PHASE_CROSSFADE   2
#define SCENARIO_END_TRANSFORM_PHASE_WAIT_INPUT  3
#define SCENARIO_END_TRANSFORM_PHASE_CLOSE_PANEL 4
#define SCENARIO_END_TRANSFORM_PHASE_COMMIT      5

extern ParticleNode *D_8021CB28;
extern SpritePosition D_8021CA10[];
extern MovingSlot D_8021CAB0[];
extern SprSet **D_8021CA08;

extern u8 g_scenario_end_active;
extern u8 g_scenario_end_transform_checked_count;
extern u8 g_scenario_end_transform_scan_index;
extern u8 g_scenario_end_transform_timer;
extern u8 g_scenario_end_transform_phase;
extern u8 g_scenario_end_transform_eligible_count;
extern u8 g_scenario_end_transform_portrait_alpha;
extern u8 g_scenario_end_transform_is_angel_knight;
extern u8 *g_scenario_end_class_flags;
extern unsigned long long g_scenario_end_mastaba_protected_mask[2];
extern Panel *g_scenario_end_transform_panel;

void scenario_end_spawn_particle_burst(void);
void scenario_end_spawn_incoming_soldier_sprite(void);
void scenario_end_update_sequence(void);
void scenario_end_draw_particle_bursts(void);
u8 scenario_end_interpolate_lighting(u8 red, u8 green, u8 blue, s32 distance, s32 range, u8 light_red, u8 light_green,
                 u8 light_blue, u8 intensity, u8 duration);
void scenario_end_draw_victory_banner(Panel *panel, s32 page);
void scenario_end_draw_rewards_panel(Panel *panel, s32 page);
s32 scenario_end_has_spare_angel_knight_equipment(void);
void scenario_end_draw_transformation_panel(Panel *panel, s32 page);
void scenario_end_update_fallen_transformations(void);
u8 scenario_end_prepare_fallen_transformations(void);
void scenario_end_revive_undead_units(void);
void scenario_end_draw_sprite_frame(SprSet **sets, s32 list, s32 slot, s32 primary, s32 mirrored, s32 origin_x,
                   s32 origin_y);
#endif
