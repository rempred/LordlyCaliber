#include "game/battle_clash.h"
#include "game/battle_scene.h"

typedef struct BattleObj {
    u8 unk00[0x18];
    s32 unk18;
    u8 unk1C[0x28];
    s32 unk44;
} BattleObj;
typedef BattleRosterRecord BattleUnit;
s32 D_801C8B68(BattleUnit *u);
s32 D_801C8AEC(void);
s32 D_801C8AFC(void);
s32 D_801C8C74(BattleUnit *u);
extern s8 D_801F69D0[11][2];
extern s8 D_801F69E8[11][2];
extern s8 D_801F6A00[];
s32 battle_compute_alignment_delta(BattleUnit *a, BattleUnit *b) {
    s32 da;
    s32 dl;
    u32 i;
    u32 j;
    s32 v;
    if ((a == ((void *)0)) | (b == ((void *)0))) {
        return 0;
    }
    if (D_801C8AEC() != 0 || D_801C8AFC() != 0 || (u32)(a->primary_class_id.word - 0x51) < 3 || D_801C8B68(a) != 0 ||
        D_801C8C74(a) != 0 || D_801C8C74(b) != 0) {
        return 0;
    }
    if (g_battle_side0_source.squad_index >= 30) {
        return 0;
    }
    da = a->alignment - b->alignment;
    for (i = 0; i < 11; i++) {
        if (da >= D_801F69D0[i][0]) {
            da = D_801F69D0[i][1];
            break;
        }
    }
    dl = a->level - b->level;
    for (j = 0; j < 11; j++) {
        if (dl <= D_801F69E8[j][0]) {
            dl = D_801F69E8[j][1];
            break;
        }
    }
    da += dl + D_801F6A00[(*(s32 *)((u8 *)(g_battle_scene_context) + (0x1C0)))];
    if (da > 5) {
        da = 5;
    }
    if (da < -5) {
        da = -5;
    }
    v = a->alignment + da;
    if (v < 0) {
        v = 0;
    }
    if (v > 100) {
        v = 100;
    }
    return v - a->alignment;
}
s32 D_801C8AEC(void);
s32 D_801C8AFC(void);
s32 D_801C8C74(BattleUnit *u);
