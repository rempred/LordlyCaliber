#ifndef OB64_OVL16_LIST_H
#define OB64_OVL16_LIST_H

#include "game/ovl16_callbacks.h"
#include "game/task27_object.h"

#include "game/battle_roster_record.h"

typedef BattleRosterRecord Ovl16ListEntry;

typedef struct {
    Ovl16ListEntry **entries;
    s16 delay;
    s16 flags;
} Ovl16List;

typedef struct {
    u32 command;
    u32 argument;
} Ovl16Gfx;

extern Ovl16Gfx *gTitleCardDisplayListCursor;
extern Ovl16Gfx D_8022CAB8[];
extern s16 D_8022CB28;
extern s16 D_8022CB2A;
extern u8 D_8022CB2C;
extern s16 D_8022CB30[];
u8 class_get_unit_size(int primary_class_id, int secondary_class_id);
void func_0004ef34(void *text, s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);
const u8 *shop_recovery_get_display_name(s16 slot);
void shop_recovery_draw_icon_backdrop(s32 x, s32 y, s32 mode);
void shop_recovery_draw_status_strip(s32 x, s32 y, s16 icon);
void shop_recovery_draw_member_icon(Ovl16ListEntry *entry, s32 x, s32 y, s16 mark);
void shop_recovery_draw_number(s32 x, s32 y, s32 number, s32 digits);
void shop_recovery_load_indexed_texture(void *palette, void *image, u16 width, u16 height, u16 mode);
void shop_recovery_draw_icon_rect(s32 x, s32 y, s32 icon);

static inline void ovl16_emit(u32 command, u32 argument)
{
    Ovl16Gfx *entry = gTitleCardDisplayListCursor++;
    entry->command = command;
    entry->argument = argument;
}

#define OVL16_GFX(cmd, arg) { \
    Ovl16Gfx *packet = gTitleCardDisplayListCursor++; \
    packet->command = (cmd); \
    packet->argument = (arg); \
}

static inline s16 ovl16_entry_mark(Ovl16List *list, Ovl16ListEntry *entry)
{
    s16 mark = 0;
    if (entry == 0) {
        return 0;
    }
    if ((list->flags & 2) && (entry->battle_flags & 2)) {
        mark = 2;
    }
    if ((list->flags & 1) && entry->hp == 0) {
        mark = 1;
    }
    return mark;
}

static inline void ovl16_draw_cursor(s16 x, s16 y, s16 mode)
{
    if (D_8022CB30[D_8022CB2C] == 99) {
        D_8022CB2C = 0;
    }
    if (mode == D_8022CB28) {
        x = D_8022CB30[D_8022CB2C++] + x;
    } else {
        x += 3;
    }
    OVL16_GFX(0xDE000000, (u32)D_8022CAB8);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xE200001C, 0x504240);
    panel_draw_selection_cursor(x, y);
    OVL16_GFX(0xE7000000, 0);
}

#endif
