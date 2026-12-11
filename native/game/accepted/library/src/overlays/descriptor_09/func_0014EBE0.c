#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"

/* Closing a panel reloads its slot between rectangle writes. */
typedef union {
    Panel *panel;
    volatile Panel *volatile closing;
} PanelReference;

extern PanelReference D_80214EB0, D_80214EB4;
extern s32 D_801F0DE0, D_80214E90;
extern u8 D_80210218, D_80210219, D_80214E50, D_80214E51, D_80214E52;
extern s16 D_80214EA0, D_80214F60;
extern const double D_80214C90, D_80214C98, D_80214CA0;
extern const double D_80214CA8, D_80214CB0, D_80214CB8;

void func_00052284(Panel *panel);
Panel *func_0005219c(Panel *panel, s16 left, s16 top, s16 right, s16 bottom);

#define SET_LOW_FLAGS()  (D_80214E51 = (D_80214E51 & 0xF0) | (D_80210219 & 0x0F))
#define SET_HIGH_FLAGS() (D_80214E51 = (D_80214E51 & 0x0F) | (D_80210219 & 0xF0))

static inline void mark_panel(volatile Panel *panel)
{
    u32 flags = panel->flags;
    flags |= 8;
    panel->flags = flags;
}

static inline void close_panels(void)
{
    volatile Panel *panel;

    panel = D_80214EB0.panel;
    panel->field4C = 24;
    D_80214EB0.closing->field50 = D_80214EA0;
    D_80214EB0.closing->field54 = 32;
    D_80214EB0.closing->field58 = D_80214EA0 + 8;
    func_00052284(D_80214EB0.panel);

    panel = D_80214EB4.panel;
    if (panel) {
        panel->field4C = 288;
        D_80214EB4.closing->field50 = D_80214F60;
        D_80214EB4.closing->field54 = 296;
        D_80214EB4.closing->field58 = D_80214F60 + 8;
        func_00052284(D_80214EB4.panel);
    }
}

static inline void move_secondary_panel(Panel *volatile *slot)
{
    if (*slot) {
        func_0005219c(*slot, 146, D_80214F60, 296, D_80214F60 + 48);
    }
}

u8 func_0014EBE0(s32 show, s32 unit)
{
    MapUnit *map_unit;

    if (show && !D_80210218) {
        if (D_801F0DE0 != 12) {
            D_80214E90 = unit;
        }
        map_unit = g_map_unit_ptrs[D_80214E90];
        D_80214E51 = D_80214E52 = D_80210219;

        if (D_80214E90 < 30) {
            if (D_80210219 & 1) {
                D_80214EA0 = 188;
            } else {
                D_80214EA0 = 285;
            }
            D_80214EB0.panel = func_00051eb0(0x4000, 0, func_0014F3FC,
                24, D_80214EA0, 32, D_80214EA0 + 8,
                24, D_80214EA0, 296, D_80214EA0 + 36);
        } else {
            if (D_80210219 & 1) {
                D_80214EA0 = 194;
            } else {
                D_80214EA0 = 285;
            }
            D_80214EB0.panel = func_00051eb0(0x4000, 0, func_00150550,
                24, D_80214EA0, 32, D_80214EA0 + 8,
                24, D_80214EA0, 296, D_80214EA0 + 24);
        }
        mark_panel(D_80214EB0.panel);

        if ((map_unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && D_801F0DE0 != 12) {
            if (D_80210219 & 0x10) {
                D_80214F60 = 20;
            } else {
                D_80214F60 = -63;
            }
            D_80214EB4.panel = func_00051eb0(0x4000, 0, func_0015105C,
                288, D_80214F60, 296, D_80214F60 + 8,
                146, D_80214F60, 296, D_80214F60 + 48);
        } else {
            D_80214EB4.panel = 0;
        }
        D_80210218 = 1;
    }

    if (!show && D_80210218) {
        close_panels();
        D_80210218 = 0;
        D_80214E51 = D_80214E52 = D_80210219;
    }
    if (D_80210219 != D_80214E52) {
        D_80214E51 = D_80214E52;
        D_80214E52 = D_80210219;
    }
    if (D_80210219 != D_80214E51 && D_80210218) {
        if (D_80210219 & 1) {
            if (D_80214E90 < 30) {
                D_80214EA0 -= D_80214C90;
                if (D_80214EA0 < 188) {
                    D_80214EA0 = 188;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 36);
            } else {
                D_80214EA0 -= D_80214C98;
                if (D_80214EA0 < 194) {
                    D_80214EA0 = 194;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 24);
            }
        } else if (D_80210219 & 2) {
            if (D_80214E90 < 30) {
                D_80214EA0 += D_80214CA0;
                if (D_80214EA0 > 285) {
                    D_80214EA0 = 285;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 36);
            } else {
                D_80214EA0 += D_80214CA8;
                if (D_80214EA0 > 285) {
                    D_80214EA0 = 285;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 24);
            }
        }

        if (D_80210219 & 0x10) {
            D_80214F60 += D_80214CB0;
            if (D_80214F60 > 20) {
                D_80214F60 = 20;
                SET_HIGH_FLAGS();
            }
            move_secondary_panel(&D_80214EB4.panel);
        } else if (D_80210219 & 0x20) {
            D_80214F60 -= D_80214CB8;
            if (D_80214F60 < -63) {
                D_80214F60 = -63;
                SET_HIGH_FLAGS();
            }
            move_secondary_panel(&D_80214EB4.panel);
        }
        if (D_80214E50) {
            func_0005a0f4();
        }
        if (D_80210219 & 0x33) {
            D_80214E50 = 1;
        } else {
            D_80214E50 = 0;
        }
    }
    return D_80210218;
}
