#include "game/scenario_loader_1a4c10.h"
#include "game/dialog134.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
#include "game/boot_command_stream.h"

extern u8 D_8021965C, D_80219648, D_8021965D, D_80219668, D_80219610, D_80219670[5], D_80210219;
extern s32 D_8021964C, D_80219664, D_80219644, D_80219660, D_80219630, D_8021966C, D_801F3618, D_801F3658;
extern void *D_801ED5C0;
extern Panel *D_80219678[2], *D_8021967C;
void func_001A61FC(void);
void func_001A6270(void);
void func_001A7700(void);
void func_00052284(Panel *panel);
void func_0015DF10(u32 value);

void func_001A5BCC(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    if (!D_8021965C || !D_801ED5C0)
        return;
    switch (D_8021965C) {
    case 1:
        if (D_80219648 + 10 >= 256) {
            D_80219648 = 255;
            D_8021965C = 2;
        } else
            D_80219648 += 10;
        break;
    case 2:
        break;
    case 3:
        if (D_80219648 - 24 < 0) {
            D_80219648 = 0;
            D_8021965C = 0;
            D_8021966C = -100;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 4, -20, 2);
        } else
            D_80219648 -= 24;
        return;
    }
    D_8021964C = func_0012E968(g_map_unit_ptrs[D_801F3658]);
    if (D_80219664 == -1)
        D_80219644 = D_80219670[D_8021965D];
    func_001A61FC();
    if (D_80219664 != -1) {
        D_80219660 = D_80219670[D_8021965D];
        func_001A6270();
    } else if (D_80219630 != -1) {
        func_00052284(D_8021967C);
        D_80219630 = -1;
    }
    if (D_8021966C == 0)
        return;
    if (D_80219668) {
        if (func_00134830(D_80219610, 0, 0, 0, 1, 120) != 2) {
            D_80219668 = 0;
            D_8021966C = 0;
        }
    } else if (D_8021966C > 0) {
        if (D_8021965D == 0) {
            D_80219610 = 0x3F;
            D_80219668 = 1;
            func_0015DF10(9);
        } else if (D_80219664 == -1) {
            if (D_80219670[D_8021965D] == 0xFF) {
                D_8021966C = 0;
                func_0015DF10(9);
            } else if (D_8021965D >= 3) {
                if (D_80219670[D_8021965D - 2] != 0xFF) {
                    D_80219664 = D_8021965D;
                    D_8021966C = 0;
                    func_001A7700();
                    func_0015DF10(6);
                } else {
                    D_80219610 = 0x40;
                    D_80219668 = 1;
                    func_0015DF10(9);
                }
            } else {
                D_80219664 = D_8021965D;
                D_8021966C = 0;
                func_001A7700();
                func_0015DF10(6);
            }
        } else if (D_80219644 == D_80219670[D_8021965D]) {
            D_80219610 = 0x42;
            D_80219668 = 1;
            func_0015DF10(9);
        } else if (D_80219670[D_8021965D] != 0xFF) {
            if (D_80219644 != 0xFF) {
                func_001A612C();
                D_80219664 = -1;
                goto finish_swap;
            } else if (D_80219664 % 2 == D_8021965D % 2) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_8021965D < 3 && D_80219670[D_8021965D + 2] != 0xFF) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else {
                goto swap_slots;
            }
        } else {
            if (D_80219664 % 2 == D_8021965D % 2) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_8021965D >= 3 && D_80219670[D_8021965D - 2] == 0xFF) {
                D_80219610 = 0x40;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_80219664 < 3 && D_80219670[D_80219664 + 2] != 0xFF) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else {
            swap_slots:
                func_001A612C();
                D_80219664 = -1;
            finish_swap:
                func_0015DF10(0);
                D_8021966C = 0;
            }
        }
    } else {
        if (D_80219664 != -1) {
            D_8021965D = D_80219664;
            D_80219664 = -1;
            D_8021966C = 0;
        } else {
            if (D_80219678[0])
                func_00052284(D_80219678[0]);
            if (D_80219630 != -1)
                func_00052284(D_8021967C);
            D_80210219 = 0x11;
            D_8021966C = 0;
            D_801F3618 = -1;
            D_8021965C = 3;
            D_80219648 -= 24;
        }
        func_0015DF10(1);
    }
}
