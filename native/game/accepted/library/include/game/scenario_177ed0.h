#ifndef OB64_SCENARIO_177ED0_H
#define OB64_SCENARIO_177ED0_H
#include "game/cutscene_panels.h"

typedef struct ScenarioSlot177 {
    u8 flags;
    u8 pad01[3];
    float x, y, depth, scale, angle, step;
    u8 intensity;
    u8 pad1D[3];
    s32 frame;
    u8 unit;
    u8 pad25[3];
} ScenarioSlot177;

extern ScenarioSlot177 D_8021CA88[];
extern u8 *D_80219EE4, *D_8021CADC[], *D_8021CAE4;
extern u32 *D_8021E334;
extern u16 D_801F1060[], D_8021CAF0[][48 * 32];
extern u8 D_8021CAD8;
s32 func_0017A488(u8 ordinal);
u8 func_0017A428(void);
void func_0017A660(Panel *panel, s32 page);
void func_001782C0(void);
void func_00178450(void);
void func_00178A44(void);
void func_0017A170(u8 slot, u8 initial);
void func_0017A504(ScenarioSlot177 *slot, float *angle, float *radius);
void func_0017B984(void);
/* Existing callers use these entry-address aliases. */
void func_80215370(void);
void D_80215AF4(void);

#endif
