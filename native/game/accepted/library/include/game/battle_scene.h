#ifndef OB64_GAME_BATTLE_SCENE_H
#define OB64_GAME_BATTLE_SCENE_H

#include "common/types.h"
#include "game/battle_roster_record.h"

typedef struct BattleSceneNode {
    int (*callback)(void *); /* +0x00 */
    int coord_x;             /* +0x04 */
    int coord_y;             /* +0x08 */
    int coord_z;             /* +0x0C */
} BattleSceneNode;

/* Shared battle scene context allocated at g_battle_scene_context. */
typedef struct BattleSceneContext {
    u8 field_0000[0xC0];            /* +0x0000..+0x00BF */
    u8 *field_00C0;                 /* +0x00C0 */
    u32 field_00C4;                 /* +0x00C4 */
    u32 field_00C8;                 /* +0x00C8 */
    u8 field_00CC[0xE0];            /* +0x00CC..+0x01AB */
    float field_01AC;               /* +0x01AC */
    s32 field_01B0;                 /* +0x01B0 */
    u8 field_01B4[0x10];            /* +0x01B4..+0x01C3 */
    BattleRosterRecord roster[20];  /* +0x01C4..+0x1523 (20 * 0xF8 = 0x1360) */
    u8 field_1524[0x3C00];          /* +0x1524..+0x5123 */
    BattleSceneNode root_node;      /* +0x5124..+0x5133 */
    u8 field_5134[0x18C];           /* +0x5134..+0x52BF */
    u8 field_52C0[0x400];           /* +0x52C0..+0x56BF */
    s32 field_56C0;                 /* +0x56C0 */
    u8 field_56C4[0x110];           /* +0x56C4..+0x57D3 */
    void *message_panel;            /* +0x57D4 (Panel *) */
    u8 field_57D8[4];               /* +0x57D8..+0x57DB */
    s8 field_57DC;                  /* +0x57DC */
    u8 field_57DD[3];               /* +0x57DD..+0x57DF */
    u8 field_57E0[0x864];           /* +0x57E0..+0x6043 */
    u8 result_phase;                /* +0x6044 */
    u8 field_6045[3];               /* +0x6045..+0x6047 */
    s32 phase_timer;                /* +0x6048 (also persuasion_state / reward_step) */
    u32 flags_604C;                 /* +0x604C */
    union {
        s32 phase_ticks;            /* +0x6050 (also wait_timer) */
        BattleRosterRecord *promoted_soldier;
    } slot_6050;
    BattleRosterRecord *promoted_replacement; /* +0x6054 */
    u8 field_6058[8];               /* +0x6058..+0x605F */
    s32 side0_score;                /* +0x6060 */
    s32 side1_score;                /* +0x6064 */
    u16 result_code;                /* +0x6068 */
    u16 result_flags;               /* +0x606A */
    u8 field_606C[2];               /* +0x606C..+0x606D */
    u8 field_606E[4];               /* +0x606E..+0x6071 */
    u8 field_6072;                  /* +0x6072 */
    u8 field_6073;                  /* +0x6073 */
    u8 field_6074;                  /* +0x6074 */
    u8 field_6075;                  /* +0x6075 */
    u8 field_6076[6];               /* +0x6076..+0x607B */
    s32 field_607C;                 /* +0x607C */
    s32 field_6080;                 /* +0x6080 */
    u8 field_6084;                  /* +0x6084 */
    u8 field_6085;                  /* +0x6085 */
    u8 field_6086;                  /* +0x6086 */
    u8 forced_result_mode;          /* +0x6087 */
    u8 field_6088;                  /* +0x6088 */
    u8 field_6089;                  /* +0x6089 */
    u8 field_608A;                  /* +0x608A */
    u8 field_608B;                  /* +0x608B */
    u8 field_608C;                  /* +0x608C */
    u8 field_608D;                  /* +0x608D */
    u8 field_608E[6];               /* +0x608E..+0x6093 */
} BattleSceneContext;

/* Shared battle command stream buffer at g_battle_command_stream. */
typedef struct BattleCommandStream {
    u32 word_00;            /* +0x000 */
    u32 elapsed;            /* +0x004 */
    u32 time;               /* +0x008 */
    u32 word_0C;            /* +0x00C */
    u8 commands[0x800];     /* +0x010..+0x80F */
    u32 cursor;             /* +0x810 */
    s32 length;             /* +0x814 */
    u8 wait;                /* +0x818 */
    u8 wait_limit;          /* +0x819 */
    u8 field_81A[6];        /* +0x81A..+0x81F */
    u8 mode;                /* +0x820 */
    u8 field_821;           /* +0x821 */
    u8 field_822;           /* +0x822 */
    u8 group;               /* +0x823 */
    u8 remaining;           /* +0x824 */
    u8 field_825[7];        /* +0x825..+0x82B */
    u8 field_82C;           /* +0x82C */
    u8 field_82D;           /* +0x82D */
    u8 resolution_byte;     /* +0x82E */
    u8 field_82F;           /* +0x82F */
    u8 field_830[0x18];     /* +0x830..+0x847 */
    u8 field_848[5];        /* +0x848..+0x84C */
    u8 field_84D;           /* +0x84D */
    u8 field_84E[2];        /* +0x84E..+0x84F */
} BattleCommandStream;

extern BattleSceneContext *g_battle_scene_context;
extern BattleCommandStream *g_battle_command_stream;

#endif
