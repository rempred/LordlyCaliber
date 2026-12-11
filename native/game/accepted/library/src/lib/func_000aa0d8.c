#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u32 w0;
    u32 w1;
} Gfx;
typedef struct {
    u8 pad0[4];
    u8 *img;
    u8 *pal;
} Res87;
typedef struct {
    u8 pad0[0x10A4];
    struct Mk87 {
        u8 pad0[4];
        u8 shown;
        u8 kind;
        u8 pad6[2];
        s32 x;
        s32 y;
    } mk[3];
} Main87;
extern Gfx D_06005950[];
extern u16 D_801EE378[];

void func_00087b30(void *pal, void *img, u16 w, u16 h, u16 mode);
void func_00088024(u8 k);

void func_000aa0d8(s32 i) {
    struct Mk87 *e = &((Main87 *)g_army_org_workspace)->mk[i];
    s32 x;
    s32 y;
    func_00088024(3);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = ((u32)D_06005950); };
    if (e->kind == 9) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (0xFFFFFFA6); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0x504240); };
    }
    x = e->x;
    y = e->y;
    func_00087200(x, y, 0x45);
    if (e->kind == 9) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (0xFFFFFFFF); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0xF0A7008); };
    }
    if (e->kind != 0) {
        s32 k = e->kind - 1;
        func_00087b30(((Res87 *)g_army_org_workspace)->pal + D_801EE378[k],
                                 ((Res87 *)g_army_org_workspace)->img + (k * 0x58 + 0x630), 0x10, 0x10, 2);
        func_00087200((x + 8), y - 8, 0x3F);
    }
    if (e->shown) {
        func_00087b30(((Res87 *)g_army_org_workspace)->pal + D_801EE378[3],
                                 ((Res87 *)g_army_org_workspace)->img + 0x738, 0x10, 0x10, 2);
        func_00087200(x, y, 0x3F);
    }
}
