#include "common/bcopy.h"
#include "game/battle_scene.h"
#include "game/panel_constructor.h"

void *func_00001330(unsigned int);
void func_001F2E48(signed char *s, s32 side);
void D_8017C2FC(Panel *);
signed char *func_0002C950(signed char *dst, signed char *src);
s32 strlen(const s8 *s);
void D_8017C2FC(Panel *);
signed char *func_0002C950(signed char *dst, signed char *src);
s32 strlen(const s8 *s);
void func_001F3714(Panel *panel, s32 index);
void func_001F2E48(signed char *s, s32 side) {
    s32 y = 20;
    signed char *buf;
    u8 *w;
    BattleSceneContext *c;
    if (side != 0) {
        y = 200;
    }
    if (g_battle_scene_context->message_panel != ((void *)0)) {
        D_8017C2FC(g_battle_scene_context->message_panel);
    }
    func_0002C950((signed char *)g_battle_scene_context + 0x5750, s);
    buf = (signed char *)g_battle_scene_context + 0x5750;
    w = (u8 *)D_8017C074(0x100, 8, func_001F3714, 25, y, 295, y + 18);
    (*(u8 * *)((u8 *)(w) + (0xD0))) = func_00001330(0x604);
    bcopy(buf, (*(u8 * *)((u8 *)(w) + (0xD0))), strlen(buf) + 1);
    (*(u8 * *)((u8 *)((*(u8 * *)((u8 *)(w) + (0xD0)))) + (0x530))) = (*(u8 * *)((u8 *)(w) + (0xD0)));
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F0] = 4;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F5] = 1;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F1] = 0;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5FC] = 0;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5FD] = 0;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F2] = 0;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F3] = 8;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F4] = 1;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F6] = 15;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5FE] = 2;
    (*(u8 * *)((u8 *)(w) + (0xD0)))[0x5F7] = 0;
    c = g_battle_scene_context;
    (*(s16 *)((u8 *)(w) + (0x18))) = 0xFF;
    c->message_panel = w;
    (*(u8 *)((u8 *)(c) + (0x57D0))) = 30;
}
void D_8017C2FC(Panel *);
