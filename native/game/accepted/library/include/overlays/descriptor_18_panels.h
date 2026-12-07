#ifndef OB64_DESCRIPTOR_18_PANELS_H
#define OB64_DESCRIPTOR_18_PANELS_H

#include "game/panel_constructor.h"

typedef struct {
    Panel *panel;
    void *text;
    u8 flags, state;
    s16 x, y;
    u16 width, current_width, field12, target_width;
    s16 current_alpha, field18, target_alpha, field1C, field1E;
} ScriptPanel;

extern ScriptPanel D_8022A698[];
void func_001BA5E8(void);
void func_001BDF84(s16 left, s16 top, s16 right, s16 bottom);
void func_001BE168(Panel *panel, s32 index);
void func_001BF2E0(Panel *panel, s32 index);
void func_001C061C(Panel *panel, s32 index);
void func_001C15C4(Panel *panel, s32 index);
void func_001C27C0(Panel *panel, s32 index);
void func_001C1D00(Panel *panel, s32 index);
void func_001C2CA8(Panel *panel, s32 index);
void *func_001C216C(s32 index, void *text, s32 x, s32 y, u8 flags);
u8 *func_001C1158(s32 index, u8 *text, s32 flags, s16 left, s16 top, s16 right, s16 bottom,
                  s16 end_left, s16 end_top, s16 end_right, s16 end_bottom);

#endif
