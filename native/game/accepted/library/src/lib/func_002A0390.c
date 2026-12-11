#include "game/loader_scene.h"
#include "game/cutscene_scene.h"

typedef float f32;
typedef struct Vec3f { f32 x, y, z; } Vec3f;
extern Vec3f D_80239240;
void func_002A0390(void);
typedef struct {
    u16 flags;
    u8 flags2;
    u8 flags3;
    u8 unk04[2];
    s16 x;
    s16 y;
    s16 x2;
    s16 y2;
    u16 unk0E;
    void *owner;
    u8 unk14[0x14];
    s16 unk28;
    s16 unk2A;
    u8 unk2C[0xC];
    void *slotsA[10];
    void *slotsB[10];
    u8 unk88;
    u8 unk89;
    u8 unk8A;
    u8 unk8B;
    u8 unk8C;
    u8 unk8D;
    u8 unk8E;
    u8 unk8F;
    u8 unk90[4];
    u8 unk94;
    u8 unk95;
    u8 unk96;
    u8 unk97;
    u8 unk98[0xA];
    s16 parent;
    u8 unkA4[4];
} Scene;
extern Scene g_state_slot_records[];
void func_002A0390(void) {
    s32 projected_x;
    Vec3f p;
    f32 out[2];
    s16 i;
    p = D_80239240;
    for (i = 0; i < 0x1C; i++) {
        s16 *o = (s16 *)(&g_cutscene_scene_manager->field_0168[28])[i];
        u32 y;
        if (o != ((void *)0) && (y = (u32)g_cutscene_scene_manager->actors[i]) != 0) {
            s16 n = o[0];
            if (!(g_state_slot_records[n].unk8A & 0x40) && (g_state_slot_records[n].flags & 0x8000)) {
                func_0029CD64(&p, out, (void *)(y + 0xA0));
                projected_x = out[0];
                if (out[1] < (s16)(o[2] * 14 + 0x31)) {
                    y = (s32)out[1] - 0x14;
                } else {
                    y = (s32)out[1] - 0x2D;
                }
                {
                    u8 xh = (u32)projected_x >> 8;
                    u8 yh = y >> 8;
                    g_state_slot_records[n].unk8C = xh;
                    g_state_slot_records[n].unk8D = projected_x;
                    g_state_slot_records[n].unk94 = yh;
                    g_state_slot_records[n].unk95 = y;
                }
            }
        }
    }
}
