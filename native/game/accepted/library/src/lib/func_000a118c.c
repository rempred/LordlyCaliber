#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad0[4];
    u8 *img;
    u8 *pal;
} Res87;

void D_80179034(void *, int, int);
extern u8 D_060047A0[];
typedef struct {
    u8 pad0[0xC];
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    u8 pad1C[0xE0 - 0x1C];
    s16 alpha[1];
} WinG87;
typedef struct {
    u8 pad0[0x18E];
    u16 row18E;
    u8 pad190[0x198 - 0x190];
    u16 col198;
} Main87;
extern u8 D_80193BC0_copy[];

u16 func_000bd0d8(u16 m);

void func_0008d66c(u8 k, s32 x, s32 y);
void func_0008d8ec(s32 x, s32 y, u16 k, s32 sel);

void func_000a118c(s32 unused, s32 window_address, u8 k)
{

    s16 alpha = ((WinG87 *)window_address)->alpha[k];
    s32 x;
    s32 y;
    s32 sq;
    if (alpha == 0) {
        return;
    }
    x = ((WinG87 *)window_address)->x;
    y = ((WinG87 *)window_address)->y;
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (alpha | 0xFFFFFF00); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3000C00); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001201); _g->second = (0); };
    if (alpha == 0xFF) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0xF0A7008); };
    } else {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0x504240); };
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFC119623); _g->second = (0xFF2FFFFF); };
    {
        ArmyOrgWorkspace *r = (ArmyOrgWorkspace *)(g_army_org_workspace + ((Main87 *)g_army_org_workspace)->row18E * (s32)sizeof(ArmyOrgLegion));
        sq = r->legions[0].squads[((Main87 *)g_army_org_workspace)->col198];
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = ((u32)D_060047A0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFD500000); _g->second = ((u32)(((Res87 *)g_army_org_workspace)->img + 0x948)); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5500000); _g->second = (0x7000000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE6000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF3000000); _g->second = (0x73FF200); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5400800); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF2000000); _g->second = (0xFC0FC); };
    if (sq == 0xFF) {
        func_0008acf0(x, y + 4, ((WinG87 *)window_address)->alpha[k], 0);
        func_0008d8ec(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[((Main87 *)g_army_org_workspace)->row18E].field_07, ((Main87 *)g_army_org_workspace)->col198);
        return;
    }
    func_00087200((x + 4), y + 4, 4);
    func_00087200((x + 0x17), y + 4, 0);
    func_000885a8(x + 0x2C, y + 4, ARMY_ORG_WORKSPACE->squads[sq].number, 2);
    func_0008d66c(ARMY_ORG_WORKSPACE->legions[((Main87 *)g_army_org_workspace)->row18E].field_0A, x + 0x5C, y + 0x20);
    if (ARMY_ORG_WORKSPACE->squads[sq].legion != 0xFF) {
        u16 r = func_000bd0d8(sq);
        func_0008d8ec(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[ARMY_ORG_WORKSPACE->squads[sq].legion].field_07, r);
    }
    D_80179034((signed char *)&D_80193BC0_copy[ARMY_ORG_WORKSPACE->squads[sq].members[ARMY_ORG_WORKSPACE->squads[sq].leader] * 56], x + 4, y + 0xC);
}
