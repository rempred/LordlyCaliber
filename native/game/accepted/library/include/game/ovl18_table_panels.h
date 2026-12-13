#ifndef OB64_GAME_OVL18_TABLE_PANELS_H
#define OB64_GAME_OVL18_TABLE_PANELS_H
#include "game/panel_constructor.h"

extern void func_001BA4B0(u16 bits);
extern void func_001BA4FC(u16 bits);
extern void func_001BA548(u16 bits);
extern void func_001BA594(u16 bits);
extern void panel_init_text_content(Panel *panel, u32 key);

static inline void mask_panel_inputs(u16 mask)
{
    func_001BA4B0(mask);
    func_001BA4FC(mask);
    func_001BA548(mask);
    func_001BA594(mask);
}

typedef struct {
    union {
        s32 mode;
        s8 id;
    } key;
    void *data;
    s16 x, y;
    u16 width, height;
} TablePanel;

extern u8 D_802305C4, D_802305C5;
extern s32 D_80196F58;
extern u16 D_800E8100;

typedef union {
    s8 index;
    s16 counter;
} TablePanelState;

extern TablePanelState D_802305C6;
extern TablePanel D_8022D0C0[];
void func_001C3EBC(u32 index);
void func_001C4298(void);

#endif
