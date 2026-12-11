#include "game/boot_display_frame_buffers.h"
#include "game/dispatch_view.h"
#include "game/combat_draw_commands.h"

extern BootFrameBuffers D_800A81C0[];
extern u8 D_800A81F0, D_800A8215, D_800AEE72;
extern u32 D_800A9E80, D_800C4BC4;
extern u8 D_800AEDF0[], D_800AEE30[], D_801869C8[], D_80186E70[];
extern u16 D_800AEE70, D_800C4A18, D_800C4AD8, D_800C4BCA, D_800C4C08, D_800E7A1C, D_800E7D68;
extern s16 D_800C4BC8, D_800C4C48, D_800E79E0, D_800E9BC4;
extern u16 gCardMatrixCount;
extern u8 g_resource_state_byte_0[], g_resource_state_byte_1, g_resource_state_byte_2, g_resource_state_byte_3;
extern void *g_resource_state_pointer;
extern u32 g_resource_state_word;
void *resource_free(void *ptr);
void *resource_alloc_mode1_wrapper(u32 size);
void boot_display_list_state_emit(void);
static void func_00003BA0(void);

void boot_resource_display_list_update(void)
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
