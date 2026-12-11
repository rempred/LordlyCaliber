#include "game/cutscene_panels.h"
#include "game/army_org_list_cursor.h"

extern u8 *D_800C47F0[];
extern s32 func_0028FCE8(s32 test_only);
extern void func_0028FFB8(void);

#define STATE g_cutscene_panel_position_state
#define BYTE_AT(off) (((u8 *)STATE)[off])
#define WORD_AT(off) (*(s32 *)((u8 *)STATE + (off)))

void func_00290410(void) {
    s8 *stick = (s8 *)D_800C47F0[0];
    float x = 0.0f, y = 0.0f;
    s32 digital_move = 0;
    u8 sample_index;
    u16 *buttons;
    PanelPositionState *history;

    if (!STATE) {
        return;
    }
    BYTE_AT(0x239)++;
    if ((BYTE_AT(0x239) >> 2) >= 4) {
        BYTE_AT(0x239) = 0;
    }
    if (BYTE_AT(0x23B) == 1) {
        return;
    }

    buttons = &D_800E79B0;
    if (*buttons & 0x800) {
        WORD_AT(0x234) -= 15;
        digital_move = 1;
    }
    if (*buttons & 0x400) {
        WORD_AT(0x234) += 15;
        digital_move = 1;
    }
    if (*buttons & 0x100) {
        WORD_AT(0x230) += 15;
        digital_move = 1;
    }
    if (*buttons & 0x200) {
        WORD_AT(0x230) -= 15;
        digital_move = 1;
    }
    if ((stick != 0) & (digital_move != 1)) {
        if ((u8)(stick[2] + 4) >= 9) {
            x = stick[2] / 3.0f;
        }
        if ((u8)(stick[3] + 4) >= 9) {
            y = stick[3] / 3.0f;
        }
        if (x > 0) {
            WORD_AT(0x230) += (s16)x;
        }
        if (x < 0) {
            WORD_AT(0x230) += (s16)x;
        }
        if (y < 0) {
            WORD_AT(0x234) -= (s16)y;
        }
        if (y > 0) {
            WORD_AT(0x234) -= (s16)y;
        }
    }
    if (WORD_AT(0x230) <= BYTE_AT(0x240) * 60 + 52) {
        WORD_AT(0x230) = BYTE_AT(0x240) * 60 + 52;
    } else if (WORD_AT(0x230) > (BYTE_AT(0x242) + 1) * 60 + 52) {
        WORD_AT(0x230) = (BYTE_AT(0x242) + 1) * 60 + 52;
    }
    if (WORD_AT(0x234) <= BYTE_AT(0x241) * 72 + 54) {
        WORD_AT(0x234) = BYTE_AT(0x241) * 72 + 54;
    } else if (WORD_AT(0x234) > (BYTE_AT(0x243) + 1) * 72 + 54) {
        WORD_AT(0x234) = (BYTE_AT(0x243) + 1) * 72 + 54;
    }

    sample_index = 7;
    history = STATE;
    do {
        u8 *sample = (u8 *)history + sample_index * 4;
        *(s32 *)(sample + 0x1B4) = *(s32 *)(sample + 0x1B0);
        *(s32 *)(sample + 0x1DC) = *(s32 *)(sample + 0x1D8);
        sample_index--;
    } while (sample_index != 0);

    WORD_AT(0x1B8) = WORD_AT(0x230);
    WORD_AT(0x1E0) = WORD_AT(0x234);
    if (((digital_move != 1) & (x == 0.0f)) && y == 0.0f) {
        if ((u8)func_0028FCE8(0) && STATE->field23C != 2) {
            STATE->field23C = 1;
        }
    } else {
        STATE->field23C = 0;
    }
    func_0028FFB8();
}
