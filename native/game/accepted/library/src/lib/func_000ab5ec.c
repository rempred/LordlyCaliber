#include "game/army_org.h"
#include "game/army_org_draw_calls.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 x;
    s16 y;
    u16 flags;
} CursorEntry;

extern u8 data_000db980[];

void func_000ab5ec(void)
{
    u8 *workspace = g_army_org_workspace;
    CursorEntry *entries = *(CursorEntry **)(workspace + 0x610);
    CursorEntry *entry = &entries[*(s32 *)(workspace + 0x64C)];
    s32 x, y;
    u8 *texture;
    u16 frame;
    CombatDrawCommand *command;
    s32 base_x, base_y, offset_x, offset_y;

    base_x = *(s16 *)(workspace + 0x614);
    base_y = *(s16 *)(workspace + 0x616);
    offset_x = entry->x;
    offset_y = entry->y;
    x = base_x + offset_x;
    y = base_y + offset_y - 4;
    command = g_display_list_cursor;
    command->first = 0xDE000000;
    command->second = (u32)(data_000db980 + 0xC0);
    frame = *(u16 *)(workspace + 0x12C);
    texture = *(u8 **)(workspace + 0x5C);
    g_display_list_cursor = command + 1;
    func_00087b30(texture + ((frame << 3) & 0x20), texture + 0x40, 32, 16, 1);
    if (entry->flags & 0x8000) {
        x += 16;
        func_00087200(x, y, 0x3D);
    } else {
        func_00087200(x, y, 0x3E);
    }
}
