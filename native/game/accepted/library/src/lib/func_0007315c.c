#include "game/cold_boot_071280.h"
#include "game/nu_cont_pak_file.h"
#include "game/panel_constructor.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB240;
extern u8 D_801A1DB8[], D_801A1DBC[];
extern void func_00019e10(void);
extern void func_0001aaa0(void);
extern void func_0001aac0(void);
extern void func_0001b070(NUContPakFile *);
extern void panel_destroy_all(void);
extern s16 func_00071d14(void);
extern void func_000740e4(u16);
extern void func_00074110(void);
extern void func_00074374(void);
extern s32 func_000745c0(s32, void *, void *);
extern s32 func_00074634(s32);
extern s32 func_00074664(s32);
extern void func_00074728(void *);
extern void func_00074738(void *);
extern s32 func_00074f90(void);
extern void *resource_free(void *);

typedef struct {
    u8 pad00[8];
    u16 marker;
    u8 pad0A[22];
} NoteRecord;
typedef struct {
    s16 phase;
    u8 timer;
    u8 flags;
    u8 pad4[24];
    u8 *resource;
    u8 pad20[4];
    s32 first_row;
    s32 alpha;
    s8 fade_step;
    u8 pad2D[3];
    s32 visible_rows;
    s32 row_count;
    s32 last_column;
    s32 mode;
    s32 column;
    s32 selected_note;
    s32 slot;
    s32 field4C;
    s32 selected_row;
    NoteRecord records[16];
    NUContPakFile file;
    u8 pad264[0x438 - 0x264];
    s32 status;
    u8 pad43C[13];
    u8 field449;
    u8 pad44A[6];
    s32 row_slots[4];
    Panel *panel460;
    Panel *panel464;
    Panel *panel468;
    Panel *panel46C;
    Panel *panel470;
} PakMenu;
extern u8 *D_8019780C;
#define MENU ((PakMenu *)D_8019780C)

s32 func_0007315c(void)
{
    s32 completed = 0;
    s32 old_note, old_column, old_row, old_slot;
    u8 timer;
    Panel *panel;
    s32 active_panels;

    if (D_8019780C == 0) {
        return 0;
    }
    switch (MENU->phase) {
    case 0x0:
        panel_create(0x400U, 0U, func_00076cdc, 0x1E, 0x22, 0x122, 0x94);
        panel_create(3U, 0U, func_00076c2c, 0x5C, 0xE, 0xE4, 0x1C);
        MENU->panel460 = panel_create(0x401U, 0U, func_00077770, 0x60, 0x98, 0xE0, 0xDE);
        MENU->panel464 = panel_create(0x402U, 0U, func_00077974, 0x28, 0x98, 0x96, 0xDE);
        MENU->panel468 = panel_create(0x403U, 0U, func_00077b70, 0xAA, 0x98, 0x118, 0xDE);
        MENU->panel46C = panel_create(3U, 0U, func_00077d78, 0x1E, 0xA0, 0x122, 0xC0);
        MENU->panel470 = panel_create(3U, 0U, func_00077ef0, 0x1E, 0x88, 0x122, 0xC8);
        func_00074738(MENU->panel464);
        func_00074738(MENU->panel468);
        func_00074728(MENU->panel460);
        func_00074738(MENU->panel46C);
        func_00074738(MENU->panel470);
        panel_create(5U, 3U, func_000775b8, 0, 0, 0x13F, 0xEF);
        MENU->flags = 1;
        MENU->phase = 1;
        break;
    case 0x1:
        if (MENU->fade_step == 0) {
            MENU->phase = 2;
        }
        break;
    case 0x2:
        switch (MENU->mode) {
        case 0xB:
            func_00074728(MENU->panel46C);
        case 0x2:
        case 0x9:
        case 0xA:
        case 0xC:
            func_00074728(MENU->panel464);
            func_00074728(MENU->panel468);
            func_00074738(MENU->panel460);
            break;
        case 0x64:
        case 0x74:
            func_00074728(MENU->panel470);
            break;
        case 0x65:
        case 0x66:
        case 0x67:
        case 0x68:
        case 0x69:
        case 0x6A:
        case 0x6B:
        case 0x6C:
        case 0x73:
        case 0x75:
        case 0x76:
            func_00074728(MENU->panel46C);
            break;
        case 0x5:
        case 0xE:
            func_00074728(MENU->panel46C);
        default:
            func_00074738(MENU->panel464);
            func_00074738(MENU->panel468);
            func_00074728(MENU->panel460);
            break;
        }
        old_column = MENU->column;
        old_note = MENU->selected_note;
        old_row = MENU->selected_row;
        old_slot = MENU->slot;
        switch (MENU->mode) {
        case 0:
            func_00074374();
            if (func_00074974() != 0) {
                MENU->mode = 100;
                MENU->field4C = 0;
            } else {
                if (MENU->status == 0) {
                    MENU->mode = 1;
                } else
                    switch ((u32)MENU->status) {
                    case 1:
                        MENU->mode = 115;
                        break;
                    case 2:
                        MENU->mode = 107;
                        break;
                    case 7:
                        MENU->mode = 108;
                        break;
                    }
            }
            break;
        case 1:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                switch (MENU->column) {
                case 0:
                    MENU->mode = 2;
                    break;
                case 1:
                    MENU->mode = 8;
                    break;
                case 2:
                    MENU->mode = 13;
                    break;
                case 3:
                    func_000740e4(90);
                    break;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 5:
                if (MENU->column != 0) {
                    MENU->column--;
                } else {
                    MENU->column = MENU->last_column;
                }
                break;
            case 6:
                if (MENU->column < MENU->last_column) {
                    MENU->column++;
                } else {
                    MENU->column = 0;
                }
                break;
            case 0:
            case 2:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 2:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                if (func_00074634(MENU->slot)) {
                    MENU->mode = 3;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 5:
            case 6:
                if (MENU->slot != 0) {
                    MENU->slot = 0;
                } else {
                    MENU->slot = 1;
                }
                break;
            case 0:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 3:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                if (MENU->row_slots[MENU->selected_row] == -1) {
                    MENU->mode = 7;
                } else {
                    MENU->mode = 5;
                }
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                MENU->mode = 2;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (MENU->selected_row > 0) {
                    MENU->selected_row--;
                }
                break;
            case 4:
                if (MENU->selected_row < MENU->visible_rows - 1) {
                    MENU->selected_row++;
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 5:
            switch (func_00071d14()) {
            case 0:
                MENU->field449 = MENU->selected_row + 17;
                MENU->mode = 6;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                MENU->mode = 3;
                func_00074738(MENU->panel46C);
                func_0003fb94(&D_800EB240, 2);
                break;
            }
            break;
        case 6:
            switch (func_00074f90()) {
            case 1:
                MENU->mode = 100;
                MENU->field4C = 0;
                break;
            case 2:
                break;
            default:
                MENU->mode = 102;
                switch ((u32)MENU->status) {
                case 0:
                    MENU->mode = 101;
                    break;
                case 7:
                    MENU->mode = 108;
                    break;
                case 2:
                    MENU->mode = 107;
                    break;
                }
            }
            break;
        case 7:
            MENU->field449 = MENU->selected_row + 17;
            MENU->mode = 6;
            break;
        case 8:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                if (MENU->records[MENU->selected_note].marker != 0 &&
                    func_000745c0(MENU->selected_note, D_801A1DB8, D_801A1DBC)) {
                    MENU->mode = 9;
                    func_0003fb94(&D_800EB240, 6);
                }
                break;
            case 2:
                MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (MENU->selected_note > 0) {
                    if (--MENU->selected_note < MENU->first_row) {
                        MENU->first_row = MENU->selected_note;
                    }
                }
                break;
            case 4:
                if (MENU->selected_note < MENU->row_count - 1) {
                    if (++MENU->selected_note == MENU->first_row + MENU->visible_rows) {
                        MENU->first_row++;
                    }
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 9:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                MENU->mode = 10;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                MENU->mode = 8;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 5:
            case 6:
                if (MENU->slot != 0) {
                    MENU->slot = 0;
                } else {
                    MENU->slot = 1;
                }
                break;
            case 0:
            case 3:
            case 4:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 10:
            if (func_00074634(MENU->slot)) {
                MENU->mode = 11;
            } else {
                MENU->mode = 12;
            }
            break;
        case 11:
            switch (func_00071d14()) {
            case 0:
                MENU->mode = 12;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                MENU->mode = 9;
                func_00074738(MENU->panel46C);
                func_0003fb94(&D_800EB240, 6);
                break;
            }
            break;
        case 12:
            if (func_00074a9c(MENU->selected_note)) {
                MENU->mode = 100;
                MENU->field4C = 0;
            } else {
                MENU->mode = 104;
                switch ((u32)MENU->status) {
                case 0:
                    MENU->mode = 103;
                    break;
                case 2:
                    MENU->mode = 107;
                    break;
                }
            }
            break;
        case 13:
            switch ((s16)(func_00071d14() + 1)) {
            case 1:
                if (MENU->records[MENU->selected_note].marker != 0) {
                    MENU->mode = 14;
                    func_0003fb94(&D_800EB240, 6);
                }
                break;
            case 2:
                MENU->mode = 1;
                func_0003fb94(&D_800EB240, 2);
                break;
            case 3:
                if (MENU->selected_note > 0) {
                    if (--MENU->selected_note < MENU->first_row) {
                        MENU->first_row = MENU->selected_note;
                    }
                }
                break;
            case 4:
                if (MENU->selected_note < MENU->row_count - 1) {
                    if (++MENU->selected_note == MENU->first_row + MENU->visible_rows) {
                        MENU->first_row++;
                    }
                }
                break;
            case 0:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
                break;
            }
            break;
        case 14:
            switch (func_00071d14()) {
            case 0:
                MENU->mode = 15;
                func_0003fb94(&D_800EB240, 6);
                break;
            case 1:
                MENU->mode = 13;
                func_00074738(MENU->panel46C);
                func_0003fb94(&D_800EB240, 2);
                break;
            }
            break;
        case 15:
            if (func_00074664(MENU->selected_note)) {
                MENU->mode = 100;
                MENU->field4C = 0;
            } else {
                MENU->mode = 106;
                switch ((u32)MENU->status) {
                case 0:
                    MENU->mode = 105;
                    break;
                case 2:
                    MENU->mode = 107;
                    break;
                }
            }
            break;
        case 100:
            switch (func_00071d14()) {
            case 0:
                if (MENU->field4C == 2) {
                    func_000740e4(90);
                    func_0003fb94(&D_800EB240, 6);
                    break;
                }
                if (MENU->field4C == 1) {
                    MENU->mode = 116;
                    MENU->field4C = 0;
                    func_0003fb94(&D_800EB240, 6);
                    break;
                }
            case 1:
                MENU->mode = 0;
                func_00074738(MENU->panel470);
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                if (MENU->field4C != 0) {
                    MENU->field4C--;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            case 3:
                if (MENU->field4C < 2) {
                    MENU->field4C++;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            }
            break;
        case 116:
            switch (func_00071d14()) {
            case 0:
                if (MENU->field4C == 0) {
                    func_0001aaa0();
                    func_0001b070(&MENU->file);
                    func_0001aac0();
                }
            case 1:
                MENU->mode = 0;
                func_00074738(MENU->panel470);
                func_0003fb94(&D_800EB240, 6);
                break;
            case 2:
                if (MENU->field4C != 0) {
                    MENU->field4C = 0;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            case 3:
                if (MENU->field4C == 0) {
                    MENU->field4C = 1;
                    func_0003fb94(&D_800EB240, 2);
                }
                break;
            }
            break;
        case 101:
        case 102:
        case 103:
        case 104:
        case 105:
        case 106:
        case 107:
        case 108:
        case 115:
        case 117:
        case 118:
            switch (func_00071d14()) {
            case 0:
            case 1:
                MENU->mode = 0;
                func_00074738(MENU->panel46C);
                func_0003fb94(&D_800EB240, 6);
                break;
            }
            break;
        }
        if (completed == 0 && (old_column != MENU->column || old_note != MENU->selected_note ||
                               old_row != MENU->selected_row || old_slot != MENU->slot)) {
            func_0003fb94(&D_800EB240, 2);
        }
        break;
    case 0x5A:
        MENU->timer = 0x1E;
        MENU->phase = 0x62;
        break;
    case 0x62:
        timer = MENU->timer;
        if (timer != 0) {
            MENU->timer = timer - 1;
        } else {
            MENU->phase++;
        }
        break;
    case 0x63:
        MENU->fade_step = 8;
        MENU->alpha = (s32)MENU->fade_step;
        MENU->phase++;
        break;
    case 0x64:
        if (MENU->alpha >= 0xFF) {
            completed = 1;
            panel_destroy_all();
            MENU->phase = -1;
            func_00019e10();
            resource_free(MENU->resource);
            resource_free(D_8019780C);
            D_8019780C = 0;
            break;
        }
        break;
    case 0x50:
        MENU->phase++;
        func_000740e4(0x58U);
        break;
    case 0x51:
        if (panel_find_by_id(0x101U) == 0) {
            func_00074110();
        }
        break;
    case 0x57:
        active_panels = 0;
        panel = panel_find_by_id(0x106U);
        if (panel != 0) {
            active_panels = (u16)panel->field28 != 0;
        }
        if (active_panels == 0) {
            func_00074110();
        }
        break;
    case 0x58:
        active_panels = 0;
        panel = panel_find_by_id(0x101U);
        if (panel != 0) {
            active_panels = (u16)panel->field28 != 0;
        }
        panel = panel_find_by_id(0x2000U);
        if (panel != 0) {
            active_panels += (u16)panel->field28 != 0;
        }
        panel = panel_find_by_id(0x2001U);
        if (panel != 0) {
            active_panels += (u16)panel->field28 != 0;
        }
        if (active_panels == 0) {
            func_00074110();
        }
        break;
    }
    return completed;
}
