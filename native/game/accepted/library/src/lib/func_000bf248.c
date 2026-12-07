#include "common/types.h"

typedef struct {
    u8 reserved_000[0x130];
    u16 flags;
    u8 reserved_132[0x18B - 0x132];
    u8 member;
    u8 reserved_18C[0x5E8 - 0x18C];
    u16 selected_class;
    u16 position;
    u8 reserved_5EC[0x1BFC - 0x5EC];
    u16 count;
    u8 reserved_1BFE[0x1C0E - 0x1BFE];
    u16 classes[0];
} PromotionMenu;

enum { PROMOTION_CLASSES_OFFSET = 0x1C0E };

extern u8 *D_80196AF8;
#define PROMOTION_MENU ((PromotionMenu *)D_80196AF8)
extern u16 D_801EF2CC[];
extern u8 D_80196A76[], D_801EF370[];
s32 func_000bedb8(s32 member, s32 class_id);

static inline u16 class_family(u8 selected)
{
    if (selected >= 0x51) return 0;
    return ((u8 *)D_801EF2CC)[selected * 2] & 15;
}

void func_000bf248(void)
{
    s32 count = 0;
    s32 index = 0;
    u8 selected = ((u8 *)&PROMOTION_MENU->selected_class)[1];
    s32 selected_family = class_family(selected);
    s32 family;
    u16 *cursor;
    u16 entry;

    family = (s16)selected_family;
    if (selected_family == 0) {
        PromotionMenu *menu = PROMOTION_MENU;
        u16 disabled = menu->selected_class | 0x80;
        s32 offset = count * 2;
        *(u16 *)((u32)menu + offset + PROMOTION_CLASSES_OFFSET) = disabled;
        count++;
    } else {
        cursor = &D_801EF2CC[index];
        while ((entry = *cursor++) != 0xFFFF) {
            if (((entry >> 8) & 15) == (u16)family ||
                /* The retail family-1 path tests class 0x2B twice. */
                ((u16)family == 1 && (((index == 0x26) | (index == 0x2B)) || index == 0x2B)) ||
                (((u16)family == 2) & (index == 0x26))) {
                if (D_80196A76[index / 8] & D_801EF370[index % 8]) {
                    PromotionMenu *menu = PROMOTION_MENU;
                    s32 choice = (u8)index;
                    *(u16 *)((u32)menu + (u32)(count << 1) + PROMOTION_CLASSES_OFFSET) = choice;
                    if (menu->selected_class == choice ||
                        (((u32)(family - 1) >= 2) & ((u16)family != 5)) ||
                        !(u8)func_000bedb8(PROMOTION_MENU->member, choice)) {
                        *(u16 *)((u32)D_80196AF8 + (u32)(count << 1) + PROMOTION_CLASSES_OFFSET) |= 0x80;
                    }
                    count++;
                }
            }
            index++;
        }
    }
    {
        PromotionMenu *menu = PROMOTION_MENU;
        s32 offset = count * 2;
        menu->count = count;
        *(u16 *)((u32)menu + offset + PROMOTION_CLASSES_OFFSET) = 0;
    }
}
