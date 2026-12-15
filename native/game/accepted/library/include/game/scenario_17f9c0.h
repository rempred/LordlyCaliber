#ifndef OB64_GAME_SCENARIO_17F9C0_H
#define OB64_GAME_SCENARIO_17F9C0_H

#include "game/stage_map_camera_pointer.h"
#include "common/types.h"
#include "game/cutscene_panels.h"

typedef struct {
    s32 data[0x16];
} Camera;

typedef struct {
    Camera *saved;
    s32 arg;
    s16 timer;
    s16 alpha;
    s16 *alphaPtr;
    s16 unk10;
    s32 unk14;
} Ovl17F9C0Ctx;

extern Ovl17F9C0Ctx *D_8021AF00;
extern u8 D_8021AF04;

void stage_map_create_clash_preview_panels(void);
void stage_map_draw_clash_leader_name(Panel *panel, s32 index);
void stage_map_load_clash_leader_portraits(void);
s32 func_00181454(float value);
s32 stage_map_step_clash_transition_alpha(void);
void stage_map_build_clash_fragment_matrix(float matrix[4][4], int index);
void stage_map_setup_clash_transition_camera(void);
void stage_map_draw_clash_fragments(void);

#endif
