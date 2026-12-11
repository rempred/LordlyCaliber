#ifndef OB64_GAME_CUTSCENE_SCENE_H
#define OB64_GAME_CUTSCENE_SCENE_H

#include "common/types.h"

struct PanelSlot;

/* Shared cutscene and scene manager workspace at g_cutscene_scene_manager. */
typedef struct CutsceneSceneManager {
    u32 field_0000;                  /* +0x0000 */
    u32 field_0004;                  /* +0x0004 */
    u32 field_0008;                  /* +0x0008 */
    u32 field_000C;                  /* +0x000C */
    u32 field_0010;                  /* +0x0010 */
    u32 field_0014;                  /* +0x0014 */
    void *actors[56];                /* +0x0018..+0x00F7 */
    void *motions[28];               /* +0x00F8..+0x0167 */
    void *field_0168[56];            /* +0x0168..+0x0247 */
    void *field_0248[0x5BF];         /* +0x0248..+0x1943 */
    void *field_1944[28];            /* +0x1944..+0x19B3 */
    void *field_19B4;                /* +0x19B4 */
    struct PanelSlot *panel_slots[14]; /* +0x19B8..+0x19EF */
    void *transform;                 /* +0x19F0 */
    void *scores;                    /* +0x19F4 */
    u8 field_19F8[0x4C];             /* +0x19F8..+0x1A43 */
    void *field_1A44;                /* +0x1A44 */
    void *grid;                      /* +0x1A48 */
    void *field_1A4C;                /* +0x1A4C */
    void *drifts[28];                /* +0x1A50..+0x1ABF */
    void *edge_records[30];          /* +0x1AC0..+0x1B37 */
    void *field_1B38[31];            /* +0x1B38..+0x1BB3 */
    void *field_1BB4[20];            /* +0x1BB4..+0x1C03 */
    void *field_1C04[20];            /* +0x1C04..+0x1C53 */
    void *field_1C54;                /* +0x1C54 */
    void *field_1C58;                /* +0x1C58 */
    u8 field_1C5C[0x44];             /* +0x1C5C..+0x1C9F */
    void *field_1CA0;                /* +0x1CA0 */
    void *field_1CA4;                /* +0x1CA4 */
    u8 *states;                      /* +0x1CA8 */
    void *field_1CAC;                /* +0x1CAC */
    s8 layer_1CB0;                   /* +0x1CB0 */
    u8 field_1CB1;                   /* +0x1CB1 */
    u8 field_1CB2[2];                /* +0x1CB2..+0x1CB3 */
} CutsceneSceneManager;

extern CutsceneSceneManager *g_cutscene_scene_manager;

#endif
