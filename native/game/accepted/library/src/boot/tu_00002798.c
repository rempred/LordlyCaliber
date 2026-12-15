#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/cutscene_panels.h"
#include "game/clock420.h"
#include "game/combat_draw_commands.h"
#include "game/dispatch_view.h"
#include "game/rdp_setup_displaylist.h"

/* The bitstream header declares its own unsigned byte type. */
#define u8 BitstreamByte
#include "../src/boot/bitstream.h"
#undef u8

u8 *g_bits_buffer;
int g_bits_pos;
int g_bits_read_left;
int g_bits_write_left;
unsigned int g_bits_current;

typedef struct {
    void (*enter)(void);
    void (*update)(void);
    void (*draw)(BootFrameBuffers *);
    void (*leave)(void);
    s32 mask;
} BootScene;

typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;
} OSContPad;

typedef struct {
    u8 unk00[0xC];
    void *fb;
} FrameMsg;

typedef struct BootSlotCounters {
    u8 pad_00[0x2C];
    int field_2C;
    int field_30;
    int field_34;
    int field_38;
    int field_3C;
    int field_40;
    u8 pad_44[8];
    int field_4C;
} BootSlotCounters;

extern BootScene *D_800E8294;
extern u8 D_800C4800;
u8 D_800AEF98;
extern volatile u16 g_state_slot_status;
extern u8 D_800E810C;
extern u8 D_800E7A0C;
extern u8 D_800C4CE4;
extern u8 D_800A81FE;
extern u8 D_800A81FF;
extern u8 D_800A8200;
extern u8 D_800A8214;
extern u8 D_800A81FC;
u8 D_800AEFA0;
u32 D_800AEFA4;
extern Clock420 D_80196A28;
extern Gfx *gTitleCardDisplayListCursor;
extern const CombatDrawCommand D_801869C8[];
u8 D_800AEF99;
extern u32 D_800C4BCC;
extern s32 osTvType;
extern u8 osViModeNtscLan1[];
extern u8 osViModeMpalLan1[];
extern u8 D_800AB9B0[];
extern u8 D_800ABA50[];
u16 D_800AEF10[4][16];
u16 D_800AEE90[4][16];
extern OSContPad D_800C4BF0[4];
u8 D_800AEF9A;
OSContPad D_800AEE78[4];
extern OSContPad *D_800C47F0[4];
u8 D_800AEF90[4];
u8 D_800AEF94[4];
extern s32 D_800C6D60;
extern struct {
    u16 initial;
    u16 period;
    u8 unknown_04[14];
} D_800E9C08;
extern u16 D_800E79B0[4];
extern u16 D_800E79BC[4];
extern u16 D_800E8100[4];
extern u16 D_800C4BD0[4];
extern u16 D_800C49D2[4];
extern u16 D_800C480A[4];
extern u16 D_800E7A24[4];
extern u16 D_800E797C[4];
extern u16 D_800E9BE4[4];
extern u16 D_800C4B28[4];
extern u16 D_800C4BB0[4];
extern u16 D_800E8700[4];
extern void *D_800C4BB8;
u16 D_800C4C08;
u16 D_800E7D68;
u16 D_800C4A18;
u16 D_800E7A1C;
extern u16 D_800C4BCA;
extern u16 D_800C4AD8;
u8 D_800AEE72;
extern u8 D_800A81F0;
extern u8 g_resource_state_byte_3;
void *g_resource_state_pointer;
extern BootFrameBuffers D_800A81C0[];
extern u8 D_800A8215;
extern u32 D_800A9E80;
extern u32 D_800C4BC4;
static u8 D_800AEDF0[64];
static u8 D_800AEE30[64];
extern const CombatDrawCommand D_80186E70[];
u16 D_800AEE70;
s16 D_800C4BC8;
extern u16 D_800C4C48;
extern s16 D_800E79E0;
s16 D_800E9BC4;
extern u16 gCardMatrixCount;
extern u8 g_resource_state_byte_0[];
extern u8 g_resource_state_byte_1;
extern u8 g_resource_state_byte_2;
extern u32 g_resource_state_word;
extern void *D_800E8210;
extern u8 D_800C4808;
extern const CombatDrawCommand D_80186358[];
extern const CombatDrawCommand D_80186610[];
extern s32 D_800A81F4;
extern u32 D_800A81F8;
extern s32 D_800EB0DC;
extern s32 D_800EB12C;
extern s32 D_800EB17C;
extern s32 D_800EB1CC;
extern s32 D_800EB21C;
extern s32 D_800EB26C;
extern s32 D_800EB2BC;
extern BootSlotCounters *g_boot_slot_counters[7]; /* 0x800A8218 */

void func_00019fc0(void);
void func_000401b4(void);
void func_0003f3c4(void);
void func_000404AC(void);
void boot_state_slot_render_callback_walk(void);
float rand_float_unit(void);
void func_000071C8(void);
void boot_state_slot_callback_dispatch(void);
int panel_list_update_input(void);
void func_000259c0(void *m);
void bzero(void *p, s32 n);
unsigned int cpu_set_int_mask(unsigned int mask);
void func_0001aa00(OSContPad *contdata);
u8 func_00042c3c(void);
void func_00025bd0(void *fb);
void func_00025a10(u32 f);
void *resource_free(void *p);
extern void func_00019e10(void);
void *resource_alloc_mode1_wrapper(u32 size);
u32 os_virtual_to_physical(void *p);
u8 func_00042c30(void);
void func_00019c04(void *start, u32 size, u32 ucode, u32 flag);
void func_00011d08(unsigned int flags, int speed);

u8 boot_status_flag_test(void);
void boot_table_mask_reconcile(void);
static void boot_resource_display_list_update(void);
static void func_00003BA0(void);
void boot_display_list_state_emit(void);
static void boot_display_list_finalize_flip(void);
static void boot_display_list_sync_modes(void);
static void boot_display_list_counter_step(void);
static void boot_display_list_counter_packet_emit(u8 alpha);
static void boot_resource_window_cache_update(void);

void boot_state_service_loop(s32 retrace) {
    if (D_800C4800 == 1) {
        D_800AEF98 = 1;
    } else if (D_800AEF98 == 0) {
        if (boot_status_flag_test()) {
            D_800AEF98 = 2;
        } else if (D_800AEF98 == 0 && g_state_slot_status == 0xFFFD) {
            D_800AEF98 = 3;
        }
    }
    if (D_800AEF99 != 0) {
        if (++D_800AEF99 > 12) {
            D_800AEF99 = 12;
            func_00019fc0();
            if (D_800AEF98 == 2 || D_800AEF98 == 3 || D_800AEF98 == 4) {
                if (retrace == 0) {
                    g_state_slot_status = 0xFFFC;
                }
            }
            return;
        }
    } else if (D_800AEF98 != 0) {
        D_800AEF99 = 1;
        boot_resource_window_cache_update();
    }
    if (g_state_slot_status == 0xFFFF || g_state_slot_status == 0xFFFD) {
        func_000401b4();
        func_0003f3c4();
        func_000404AC();
        if (D_800E810C && retrace < (D_800E7A0C & 1) + 1) {
            Gfx *command;
            boot_resource_display_list_update();
            boot_display_list_sync_modes();
            gTitleCardDisplayListCursor->w0 = 0xDE000000;
            gTitleCardDisplayListCursor->w1 = (u32)D_801869C8;
            gTitleCardDisplayListCursor++;
            if (D_800E8294->draw != 0) {
                D_800E8294->draw(g_active_frame_buffers);
            }
            boot_state_slot_render_callback_walk();
            command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = command + 1;
            command->w0 = 0xDE000000;
            command->w1 = (u32)D_801869C8;
            panel_list_draw();
            boot_display_list_finalize_flip();
            D_800C4CE4 = 1;
            D_800E810C = 0;
            D_800A81FF++;
        }
        if ((s32)(D_800C4BCC - D_800AEFA4) >= 2 || D_800A8214) {
            if (!D_800A81FC || D_800C4CE4) {
                boot_table_mask_reconcile();
                if (D_800AEFA0 == 0 || D_800AEFA0 == 0x83) {
                    calendar_read_play_time(&D_80196A28);
                    rand_float_unit();
                    if (D_800E8294->update != 0) {
                        D_800E8294->update();
                    }
                    func_000071C8();
                    boot_state_slot_callback_dispatch();
                    panel_list_update_input();
                    func_0005a0f4();
                    D_800C4CE4 = 0;
                    D_800E810C = 1;
                    D_800A81FE += D_800C4BCC - D_800AEFA4;
                    D_800AEFA4 = D_800C4BCC;
                }
                if (D_800A81FE >= 60) {
                    D_800A8200 = D_800A81FF;
                    D_800A81FE = 0;
                    D_800A81FF = 0;
                }
            }
        }
    }
}

void func_00002B10(void) {
    if (osTvType != 1 && osTvType != 2) {
        for (;;) {
        }
    }
}

void boot_mode_message_select(s32 mode) {
    switch (osTvType) {
        case 1:
            switch (mode) {
                case 2:
                    func_000259c0(&osViModeNtscLan1);
                    break;
                case 9:
                    func_000259c0(D_800AB9B0);
                    break;
            }
            break;
        case 2:
            switch (mode) {
                case 2:
                    func_000259c0(&osViModeMpalLan1);
                    break;
                case 9:
                    func_000259c0(D_800ABA50);
                    break;
            }
            break;
    }
}

void boot_flag_table_reset(void) {
    s32 i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 16; j++) {
            D_800AEE90[i][j] = D_800AEF10[i][j] = 0;
        }
    }
    bzero(D_800AEE78, sizeof(D_800AEE78));
}

void func_00002C4C(unsigned int message) {
    u8 flags = D_800AEF9A;
    if ((flags & 1) && !(flags & 4)) {
        if (flags & 2) {
            if (D_800C4BF0[0].button == 0) {
                D_800AEF9A = flags & ~2;
            }
        } else if (D_800C4BF0[0].button == 0xD020 || D_800C4BF0[0].button == 0xF000) {
            D_800AEF9A = flags | 6;
        }
    }
}

u8 boot_status_flag_set(void) {
    u32 previous_mask = cpu_set_int_mask(1);
    u8 flags = D_800AEF9A | 1;
    D_800AEF9A = flags;
    cpu_set_int_mask(previous_mask);
    return flags;
}

u8 boot_status_flag_clear(void) {
    u32 previous_mask = cpu_set_int_mask(1);
    u8 flags = D_800AEF9A & ~5;
    D_800AEF9A = flags;
    cpu_set_int_mask(previous_mask);
    return flags;
}

u8 boot_status_flag_test(void) {
    u32 previous_mask = cpu_set_int_mask(1);
    u8 flags = D_800AEF9A;
    cpu_set_int_mask(previous_mask);
    return flags & 4;
}

void boot_table_mask_reconcile(void)
{
    s32 port;
    u16 bit;
    u16 button_index;
    u16 previous;
    u16 repeat_threshold = D_800E9C08.initial + D_800E9C08.period;

    func_0001aa00(D_800AEE78);

    /* Keep both repeat scans indexed so KMC derives the per-port pointers. */
    for (port = 0; port < D_800C6D60; ++port) {
        if ((D_800C47F0[port]->button & 0xC00) == 0xC00) {
            D_800C47F0[port]->button &= ~0x400;
        }
        if ((D_800C47F0[port]->button & 0x300) == 0x300) {
            D_800C47F0[port]->button &= ~0x100;
        }

        D_800E8100[port] = D_800E79BC[port] = D_800C47F0[port]->button & ~D_800E79B0[port];
        D_800C4BD0[port] = D_800E79B0[port] & ~D_800C47F0[port]->button;
        D_800E79B0[port] = D_800C47F0[port]->button;

        for (bit = 1, button_index = 0; bit != 0; bit <<= 1, ++button_index) {
            if (D_800E79B0[port] & bit) {
                if (D_800AEE90[port][button_index] >= repeat_threshold) {
                    D_800E79BC[port] |= bit;
                    D_800AEE90[port][button_index] -= D_800E9C08.period;
                } else {
                    D_800AEE90[port][button_index] += 0x100;
                }
            } else {
                D_800AEE90[port][button_index] = 0;
            }
        }

        if (D_800C47F0[port]->stick_x < -61) {
            D_800C47F0[port]->stick_x = -61;
        } else if (D_800C47F0[port]->stick_x > 61) {
            D_800C47F0[port]->stick_x = 61;
        } else if (D_800C47F0[port]->stick_x >= -5 && D_800C47F0[port]->stick_x <= 5) {
            D_800C47F0[port]->stick_x = 0;
        }

        if (D_800C47F0[port]->stick_y < -61) {
            D_800C47F0[port]->stick_y = -61;
        } else if (D_800C47F0[port]->stick_y > 61) {
            D_800C47F0[port]->stick_y = 61;
        } else if (D_800C47F0[port]->stick_y >= -5 && D_800C47F0[port]->stick_y <= 5) {
            D_800C47F0[port]->stick_y = 0;
        }
    }

    for (port = 0; port < D_800C6D60; ++port) {
        previous = D_800C49D2[port];

        /* Retail zero-extends both direction bytes but still tests for -1. */
        switch ((s32)D_800AEF90[port]) {
        case -1:
            if (D_800C47F0[port]->stick_x < -15) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x100) | 0x200;
            } else if (D_800C47F0[port]->stick_x > 25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x200) | 0x100;
                D_800AEF90[port] = 1;
            } else {
                D_800C49D2[port] &= ~0x300;
                D_800AEF90[port] = 0;
            }
            break;
        case 1:
            if (D_800C47F0[port]->stick_x > 15) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x200) | 0x100;
            } else if (D_800C47F0[port]->stick_x < -25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x100) | 0x200;
                D_800AEF90[port] = 0xFF;
            } else {
                D_800C49D2[port] &= ~0x300;
                D_800AEF90[port] = 0;
            }
            break;
        default:
            if (D_800C47F0[port]->stick_x < -25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x100) | 0x200;
                D_800AEF90[port] = 0xFF;
            } else if (D_800C47F0[port]->stick_x > 25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x200) | 0x100;
                D_800AEF90[port] = 1;
            } else {
                D_800C49D2[port] &= ~0x300;
            }
            break;
        }

        switch ((s32)D_800AEF94[port]) {
        case -1:
            if (D_800C47F0[port]->stick_y < -15) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x800) | 0x400;
            } else if (D_800C47F0[port]->stick_y > 25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x400) | 0x800;
                D_800AEF94[port] = 1;
            } else {
                D_800C49D2[port] &= ~0xC00;
                D_800AEF94[port] = 0;
            }
            break;
        case 1:
            if (D_800C47F0[port]->stick_y > 15) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x400) | 0x800;
            } else if (D_800C47F0[port]->stick_y < -25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x800) | 0x400;
                D_800AEF94[port] = 0xFF;
            } else {
                D_800C49D2[port] &= ~0xC00;
                D_800AEF94[port] = 0;
            }
            break;
        default:
            if (D_800C47F0[port]->stick_y < -25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x800) | 0x400;
                D_800AEF94[port] = 0xFF;
            } else if (D_800C47F0[port]->stick_y > 25) {
                D_800C49D2[port] = (D_800C49D2[port] & ~0x400) | 0x800;
                D_800AEF94[port] = 1;
            } else {
                D_800C49D2[port] &= ~0xC00;
            }
            break;
        }

        D_800E7A24[port] = D_800C480A[port] = D_800C49D2[port] & ~previous;
        D_800E797C[port] = previous & ~D_800C49D2[port];

        for (bit = 1, button_index = 0; bit != 0; bit <<= 1, ++button_index) {
            if (D_800C49D2[port] & bit) {
                if (D_800AEF10[port][button_index] >= repeat_threshold) {
                    D_800C480A[port] |= bit;
                    D_800AEF10[port][button_index] -= D_800E9C08.period;
                } else {
                    D_800AEF10[port][button_index] += 0x100;
                }
            } else {
                D_800AEF10[port][button_index] = 0;
            }
        }

        /* Only the four direction bits come from the stick masks. */
        D_800C49D2[port] = (D_800E79B0[port] & 0xF0FF) | (D_800C49D2[port] & 0xF00);
        D_800E7A24[port] = (D_800E8100[port] & 0xF0FF) | (D_800E7A24[port] & 0xF00);
        D_800E797C[port] = (D_800C4BD0[port] & 0xF0FF) | (D_800E797C[port] & 0xF00);
        D_800C480A[port] = (D_800E79BC[port] & 0xF0FF) | (D_800C480A[port] & 0xF00);
    }

    for (port = 0; port < D_800C6D60; ++port) {
        if (D_800C49D2[port] & 0xF00) {
            D_800E9BE4[port] = D_800C49D2[port];
            D_800C4B28[port] = D_800E7A24[port];
            D_800C4BB0[port] = D_800E797C[port];
            D_800E8700[port] = D_800C480A[port];
        } else {
            D_800E9BE4[port] = D_800E79B0[port];
            D_800C4B28[port] = D_800E8100[port];
            D_800C4BB0[port] = D_800C4BD0[port];
            D_800E8700[port] = D_800E79BC[port];
        }
    }
}

void boot_mode_message_accumulator_update(FrameMsg *message) {
    u8 mode;
    D_800C4BB8 = message->fb;
    mode = func_00042c3c();
    if (mode == 2) {
        switch (osTvType) {
            case 1:
                func_000259c0(D_800AB9B0);
                break;
            case 2:
                func_000259c0(D_800ABA50);
                break;
        }
    } else if (mode == 1) {
        switch (osTvType) {
            case 1:
                func_000259c0(&osViModeNtscLan1);
                break;
            case 2:
                func_000259c0(&osViModeMpalLan1);
                break;
        }
    }
    if (mode != 0) {
        func_00025a10(0x5A);
    }
    func_00025bd0(message->fb);
}

void func_00003564(u8 relative, s16 lookat_count, s16 hilite_count, s16 matrix_count,
                          s16 slot3_count, s16 slot4_count, s16 command_count) {
    if (!relative) {
        if (lookat_count >= 0) {
            D_800C4C08 = lookat_count;
        }
        if (hilite_count >= 0) {
            D_800E7D68 = hilite_count;
        }
        if (matrix_count >= 0) {
            D_800C4A18 = matrix_count;
        }
        if (slot3_count >= 0) {
            D_800E7A1C = slot3_count;
        }
        if (slot4_count >= 0) {
            D_800C4BCA = slot4_count;
        }
        if (command_count >= 0) {
            D_800C4AD8 = command_count;
        }
    } else {
        D_800C4C08 += lookat_count;
        D_800E7D68 += hilite_count;
        D_800C4A18 += matrix_count;
        D_800E7A1C += slot3_count;
        D_800C4BCA += slot4_count;
        D_800C4AD8 += command_count;
    }
    D_800AEE72 = 2;
}

void boot_resource_buffer_reset_flags(void) {
    s32 i;
    for (i = 0; i < 2; i++) {
        resource_free(D_800A81C0[i].lookat);
        resource_free(D_800A81C0[i].hilite);
        resource_free(D_800A81C0[i].matrix_slots);
        resource_free(D_800A81C0[i].slot3);
        resource_free(D_800A81C0[i].slot4);
        resource_free(D_800A81C0[i].display_list);
    }
    D_800C4C08 = 0;
    D_800E7D68 = 0;
    D_800C4A18 = 0;
    D_800E7A1C = 0;
    D_800C4BCA = 0;
    D_800C4AD8 = 0;
    D_800AEE72 = 2;
    bzero(D_800A81C0, 0x30);
    D_800A81F0 = 0;
}

void func_0000377C(void) {
    g_resource_state_byte_3 = 1;
}

s32 func_0000378C(void) {
    return g_resource_state_byte_3;
}

void func_00003798(void)
{
    void *resource;
    void *replacement;

    func_00019e10();
    boot_resource_buffer_reset_flags();
    resource = g_resource_state_pointer;
    g_resource_state_byte_3 = 0;
    g_resource_state_byte_2 = 0;
    g_resource_state_byte_1 = 0;
    g_resource_state_byte_0[0] = 0;
    replacement = resource_free(resource);
    g_resource_state_pointer = replacement;
    g_resource_state_word = 0;
}

static void boot_resource_display_list_update(void)
{
    BootFrameBuffers *frame;
    void *allocation;

    frame = &D_800A81C0[D_800A81F0];
    g_active_frame_buffers = frame;
    if (D_800AEE72 != 0) {
        D_800AEE72 -= 1;
        resource_free(frame->lookat);
        g_active_frame_buffers->lookat = resource_alloc_mode1_wrapper(D_800C4C08 << 5);
        resource_free(g_active_frame_buffers->hilite);
        g_active_frame_buffers->hilite = resource_alloc_mode1_wrapper(D_800E7D68 * 0x10);
        resource_free(g_active_frame_buffers->matrix_slots);
        g_active_frame_buffers->matrix_slots = resource_alloc_mode1_wrapper(D_800C4A18 << 6);
        resource_free(g_active_frame_buffers->slot3);
        g_active_frame_buffers->slot3 = resource_alloc_mode1_wrapper(D_800E7A1C * 0x78);
        resource_free(g_active_frame_buffers->slot4);
        g_active_frame_buffers->slot4 = resource_alloc_mode1_wrapper(D_800C4BCA * 0x10);
        resource_free(g_active_frame_buffers->display_list);
        g_active_frame_buffers->display_list = resource_alloc_mode1_wrapper(D_800C4AD8 * 8);
    }
    D_800E79E0 = 0;
    D_800E9BC4 = 0;
    gCardMatrixCount = 0;
    D_800C4BC8 = 0;
    D_800C4C48 = 0;
    g_display_list_cursor = g_active_frame_buffers->display_list;
    if ((g_resource_state_byte_3 != 0) && (g_resource_state_pointer == 0)) {
        allocation = resource_alloc_mode1_wrapper(0x2583F);
        g_resource_state_pointer = allocation;
        g_resource_state_word = ((u32)allocation + 63) & ~0x3F;
    }
    g_resource_state_byte_0[D_800C4BC4 % D_800A9E80] = g_resource_state_byte_3;
    if ((g_resource_state_byte_0[0] == 0) && (g_resource_state_byte_1 == 0) && (g_resource_state_byte_2 == 0) && (g_resource_state_word != 0)) {
        g_resource_state_pointer = resource_free(g_resource_state_pointer);
        g_resource_state_word = 0;
    }
    func_00003BA0();
    boot_display_list_state_emit();
    if (D_800A8215 != 0) {
        func_000228d0(D_800AEDF0, &D_800AEE70, 40.0f, 4.0f / 3.0f, 10.0f, 100.0f, 1.0f);
        func_000210c0(D_800AEE30, 100.0f, 100.0f, 100.0f, 0, 0, 0, 0, 1.0f, 0);
        D_800A8215 = 0;
    }
    {
        COMBAT_DRAW_PAIR(0xDC08000A, (u32)D_800AEE30);
        COMBAT_DRAW_PAIR(0xDC08030A, 16 + (u32)D_800AEE30);
        COMBAT_DRAW_PAIR(0xDB0E0000, D_800AEE70);
        COMBAT_DRAW_PAIR(0xDA380007, (u32)D_800AEDF0 - 0x80000000U);
        {
            CombatDrawCommand *packet = g_display_list_cursor;
            packet->first = 0xDA380005;
            g_display_list_cursor = packet + 1;
            packet->second = (u32)D_800AEE30 + 0x80000000U;
        }
    }
}

static void func_00003BA0(void)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB060000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186E70);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801869C8);
}

void boot_display_list_state_emit(void) {
    if (func_00042c30()) {
        return;
    }
    if (g_resource_state_byte_3) {
        Gfx *command = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = command + 1;
        command[0].w0 = 0xFE000000;
        command[0].w1 = g_resource_state_word - 0x80000000;
        gTitleCardDisplayListCursor = command + 2;
        command[1].w0 = 0xE7000000;
        command[1].w1 = 0;
        gTitleCardDisplayListCursor = command + 3;
        command[2].w0 = 0xE7000000;
        command[2].w1 = 0;
        gTitleCardDisplayListCursor = command + 4;
        command[3].w0 = 0xE3000A01;
        command[3].w1 = 0x300000;
        gTitleCardDisplayListCursor = command + 5;
        command[4].w0 = 0xE7000000;
        command[4].w1 = 0;
        gTitleCardDisplayListCursor = command + 6;
        command[5].w0 = 0xE200001C;
        command[5].w1 = 0;
        gTitleCardDisplayListCursor = command + 7;
        command[6].w0 = 0xFF10013F;
        command[6].w1 = g_resource_state_word - 0x80000000;
        gTitleCardDisplayListCursor = command + 8;
        command[7].w0 = 0xF7000000;
        command[7].w1 = 0xFFFCFFFC;
        gTitleCardDisplayListCursor = command + 9;
        command[8].w0 = 0xE7000000;
        command[8].w1 = 0;
        gTitleCardDisplayListCursor = command + 10;
        command[9].w0 = 0xF64FC3BC;
        command[9].w1 = 0;
        gTitleCardDisplayListCursor = command + 11;
        command[10].w0 = 0xE7000000;
        command[10].w1 = 0;
        gTitleCardDisplayListCursor = command + 12;
        command[11].w0 = 0xE7000000;
        command[11].w1 = 0;
    }
    {
        Gfx *command = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = command + 1;
        command[0].w0 = 0xE7000000;
        command[0].w1 = 0;
        gTitleCardDisplayListCursor = command + 2;
        command[1].w0 = 0xE7000000;
        command[1].w1 = 0;
        gTitleCardDisplayListCursor = command + 3;
        command[2].w0 = 0xE3000A01;
        command[2].w1 = 0x300000;
        gTitleCardDisplayListCursor = command + 4;
        command[3].w0 = 0xE7000000;
        command[3].w1 = 0;
        gTitleCardDisplayListCursor = command + 5;
        command[4].w0 = 0xE200001C;
        command[4].w1 = 0;
        gTitleCardDisplayListCursor = command + 6;
        command[5].w0 = 0xFF10013F;
        command[5].w1 = os_virtual_to_physical(D_800E8210);
    }
    {
        Gfx *command = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = command + 1;
        command[0].w0 = 0xF7000000;
        command[0].w1 = 0x10001;
        gTitleCardDisplayListCursor = command + 2;
        command[1].w0 = 0xE7000000;
        command[1].w1 = 0;
        gTitleCardDisplayListCursor = command + 3;
        command[2].w0 = 0xF64FC3BC;
        command[2].w1 = 0;
        gTitleCardDisplayListCursor = command + 4;
        command[3].w0 = 0xE7000000;
        command[3].w1 = 0;
        gTitleCardDisplayListCursor = command + 5;
        command[4].w0 = 0xDE000000;
        command[4].w1 = (u32)D_801869C8;
    }
}

static void boot_display_list_finalize_flip(void) {
    Gfx *command;
    boot_display_list_counter_step();
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_801869C8;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_80186E70;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xE7000000;
    command->w1 = 0;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xE9000000;
    command->w1 = 0;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xDF000000;
    command->w1 = 0;
    func_00019c04((Gfx *)g_active_frame_buffers->display_list, (gTitleCardDisplayListCursor - (Gfx *)g_active_frame_buffers->display_list) * sizeof(Gfx), D_800C4808, 1);
    g_resource_state_byte_3 = 0;
    D_800A81F0 ^= 1;
}

static void boot_display_list_sync_modes(void) {
    Gfx *command;
    func_00025a10(0x5A);
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xE7000000;
    command->w1 = 0;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xE3001801;
    command->w1 = 0;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xE3001A01;
    command->w1 = 0x30;
}

static void boot_display_list_counter_step(void) {
    if (D_800AEF99 != 0) {
        if (D_800AEF99 > 12) {
            D_800AEF99 = 12;
        }
        boot_display_list_counter_packet_emit(D_800AEF99 * 255 / 12);
    }
}

static void boot_display_list_counter_packet_emit(u8 alpha) {
    if (alpha != 0) {
        {
            Gfx *command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = command + 1;
            command[0].w0 = 0xE7000000;
            command[0].w1 = 0;
            gTitleCardDisplayListCursor = command + 2;
            command[1].w0 = 0xDE000000;
            command[1].w1 = (u32)D_801869C8;
            gTitleCardDisplayListCursor = command + 3;
            command[2].w0 = 0xD9000000;
            command[2].w1 = 0;
            gTitleCardDisplayListCursor = command + 4;
            command[3].w0 = 0xE7000000;
            command[3].w1 = 0;
            gTitleCardDisplayListCursor = command + 5;
            command[4].w0 = 0xE7000000;
            command[4].w1 = 0;
            gTitleCardDisplayListCursor = command + 6;
            command[5].w0 = 0xE3000A01;
            command[5].w1 = 0;
            gTitleCardDisplayListCursor = command + 7;
            command[6].w0 = 0xE7000000;
            command[6].w1 = 0;
            gTitleCardDisplayListCursor = command + 8;
            command[7].w0 = 0xFCFFFFFF;
            command[7].w1 = 0xFFFDF6FB;
            gTitleCardDisplayListCursor = command + 9;
            command[8].w0 = 0xE200001C;
            command[8].w1 = 0x504340;
            gTitleCardDisplayListCursor = command + 10;
            command[9].w0 = 0xFA000000;
            command[9].w1 = alpha;
        }
        if (!func_00042c30()) {
            Gfx *command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = command + 1;
            command[0].w0 = 0xE7000000;
            command[0].w1 = 0;
            gTitleCardDisplayListCursor = command + 2;
            command[1].w0 = 0xE45003C0;
            command[1].w1 = 0;
            gTitleCardDisplayListCursor = command + 3;
            command[2].w0 = 0xE1000000;
            command[2].w1 = 0;
            gTitleCardDisplayListCursor = command + 4;
            command[3].w0 = 0xF1000000;
            command[3].w1 = 0;
            gTitleCardDisplayListCursor = command + 5;
            command[4].w0 = 0xE7000000;
            command[4].w1 = 0;
        } else {
            Gfx *command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = command + 1;
            command[0].w0 = 0xDE000000;
            command[0].w1 = (u32)D_80186358;
            gTitleCardDisplayListCursor = command + 2;
            command[1].w0 = 0xDE000000;
            command[1].w1 = (u32)D_80186610;
        }
        {
            Gfx *command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = command + 1;
            command[0].w0 = 0xE7000000;
            command[0].w1 = 0;
        }
    }
}

static void boot_resource_window_cache_update(void) {
    if (D_800A81F4 == 0) {
        D_800EB0DC = 0;
        D_800EB12C = 0;
        D_800EB17C = 0;
        D_800EB1CC = 0;
        D_800EB21C = 0;
        D_800EB26C = 0;
        D_800EB2BC = 0;
        func_00011d08(3U, 12);
        D_800A81F4 = 12;
        D_800A81F8 = D_800C4BCC;
    }
}

s32 func_00004358(void) {
    u32 start = D_800A81F8;
    u32 end = start + 60;
    if (D_800A81F4 == 0) {
        return 0;
    }
    if (start < end) {
        if (D_800C4BCC >= end || D_800C4BCC < start) {
            D_800A81F4 = 0;
        }
    } else if (D_800C4BCC > end && D_800C4BCC < start) {
        D_800A81F4 = 0;
    }
    return D_800A81F4;
}

/*
 * Owner 0x43D4..0x46F4 (six bodies in one preserved physical owner):
 *   43D4 clear per-slot counters under masked interrupts, 4450 open, 4480 read one bit,
 *   44F0 read n bits, 45A8 write one bit, 462C write n bits.
 */
void boot_bitstream_cursor_helpers(void)
{
    int saved;
    int i;

    saved = cpu_set_int_mask(1);
    for (i = 0; i < 7; i++) {
        g_boot_slot_counters[i]->field_2C = 0;
        g_boot_slot_counters[i]->field_30 = 0;
        g_boot_slot_counters[i]->field_34 = 0;
        g_boot_slot_counters[i]->field_38 = 0;
        g_boot_slot_counters[i]->field_3C = 0;
        g_boot_slot_counters[i]->field_40 = 0;
        g_boot_slot_counters[i]->field_4C = 0;
    }
    cpu_set_int_mask(saved);
}

static void func_00004450(u8 *buffer)
{
    g_bits_buffer = buffer;
    g_bits_pos = 0;
    g_bits_read_left = 0;
    g_bits_write_left = 8;
    g_bits_current = 0;
}

/* Separate returns preserve the pinned compiler's ABI result allocation. */
static unsigned int func_00004480(void)
{
    if (--g_bits_read_left >= 0)
        return (g_bits_current >> g_bits_read_left) & 1;
    g_bits_read_left = 7;
    g_bits_current = g_bits_buffer[g_bits_pos++];
    return g_bits_current >> 7;
}

static unsigned int func_000044F0(int n)
{
    unsigned int value = 0;

    while (g_bits_read_left < n) {
        n -= g_bits_read_left;
        value |= (g_bits_current & ((1 << g_bits_read_left) - 1)) << n;
        g_bits_current = g_bits_buffer[g_bits_pos++];
        g_bits_read_left = 8;
    }
    g_bits_read_left -= n;
    return value | ((g_bits_current >> g_bits_read_left) & ((1 << n) - 1));
}

static void func_000045A8(int bit)
{
    g_bits_write_left--;
    if (bit) {
        g_bits_current |= 1 << g_bits_write_left;
    }
    if (g_bits_write_left == 0) {
        g_bits_buffer[g_bits_pos++] = g_bits_current;
        g_bits_current = 0;
        g_bits_write_left = 8;
    }
}

static void func_0000462C(int n, unsigned int value)
{
    while (n >= g_bits_write_left) {
        n -= g_bits_write_left;
        g_bits_current |= (value >> n) & ((1 << g_bits_write_left) - 1);
        g_bits_buffer[g_bits_pos++] = g_bits_current;
        g_bits_current = 0;
        g_bits_write_left = 8;
    }
    g_bits_write_left -= n;
    g_bits_current |= (value & ((1 << n) - 1)) << g_bits_write_left;
}

/* Unpack a descriptor-driven list of record arrays from a bit buffer. */
void boot_bitstream_descriptor_decode(u8 *buffer, BitRecordSet *set)
{
    u8 *base;
    int j;
    unsigned int i;
    BitField *field;
    int size;
    unsigned int value;
    u8 *dst;

    bits_open(buffer);
    for (j = 0; (base = set[j].base) != 0; j++) {
        for (i = 0; i < set[j].count; i++, base += set[j].stride) {
            for (field = set[j].fields; (size = field->size) != 0; field++) {
                dst = base + field->offset;
                value = bits_read(field->bits);
                if (size & 0x80) {
                    /* signed field: the value's upper bits are set */
                    size &= 0x7F;
                    value |= -(1 << field->bits);
                }
                while (--size >= 0) {
                    *dst++ = value >> (size * 8);
                }
            }
        }
    }
}

void boot_bitstream_descriptor_encode(u8 *buffer, BitRecordSet *set)
{
    u8 *base;
    int j;
    unsigned int i;
    BitField *field;
    int size;
    unsigned int value;
    u8 *src;

    bits_open(buffer);
    for (j = 0; (base = set[j].base) != 0; j++) {
        for (i = 0; i < set[j].count; i++, base += set[j].stride) {
            for (field = set[j].fields; (size = field->size & 0x7F) != 0; field++) {
                src = base + field->offset;
                value = 0;
                for (; size > 0; size--) {
                    value = (value << 8) | *src++;
                }
                bits_write(field->bits, value);
            }
        }
    }
    bits_write(7, 0);
}
