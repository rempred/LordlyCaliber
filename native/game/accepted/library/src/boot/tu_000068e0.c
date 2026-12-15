#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/boot_slot_payload.h"
#include "game/boot_state_slot_callbacks.h"
#include "game/cutscene_panels.h"
#include "game/ovl04_window_records.h"
#include "game/rdp_setup_displaylist.h"

typedef unsigned long long u64;


typedef struct {
    void *unk00;
    Panel *win;
} SceneWinList;

typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;
} OSContPad;

u16 g_boot_state_slot_queue_service_gate;
u16 D_800C4C10[6];
extern s32 D_800E79A0;

static OSContPad *D_800AF090[4];
static OSContPad D_800AF0A0;
static u16 D_800AF0A6[4];
static SceneWinList *D_800AF0B0;
s32 D_800C4C20;

extern Scene D_800E7A30;
extern u8 D_800E91D0[];
extern Gfx *gTitleCardDisplayListCursor;
#include "game/combat_draw_commands.h"
extern const CombatDrawCommand D_801869C8[];
extern u16 D_800E810E;
extern u8 D_800E7A32;
extern volatile u16 g_state_slot_status;
extern const char D_800ADF88[];
extern u8 **D_800C4BE0;
extern u16 *D_800E8108;
extern u16 *D_800C4BDC;
u16 *D_800C4804;
extern u16 *D_800C4C0C;
u16 *D_800C4BE8;
u16 *D_800C4AD4;
u16 *D_800E9BC0;
u16 *D_800E7A08;
extern u16 *D_800C4BAC;
u16 *D_800C4B24;
u16 *D_800E7D6C;
extern u16 *D_800C4C4C;
extern OSContPad *D_800C47F0[4];
extern u16 D_800E79B0[4];
extern u16 D_800E8100[4];
extern u16 D_800C4BD0[4];
extern u16 D_800E79BC[4];
extern u16 D_800C49D2[4];
extern u16 D_800E7A24[4];
extern u16 D_800E797C[4];
extern u16 D_800C480A[4];
extern u16 D_800E9BE4[4];
extern u16 D_800C4B28[4];
extern u16 D_800C4BB0[4];
extern u16 D_800E8700[4];

u64 func_00025090(void);
void srand(u32 seed);
void boot_state_slot_queue_rebuild_priority_order(void);
void *func_00049a60(void *p);
void boot_state_slot_record_release_recursive(s32 slot);
s32 rand(void);
void func_00049c14(void *list);
void func_00049c4c(void *list);
Panel *func_0005219c(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1);
void func_00049c84(void *list);
void func_00049cbc(s32 kind, s16 x, s16 y, s16 x2, s16 y2);
extern void boot_state_slot_queue_record_step(void);
extern void boot_state_slot_queue_f000_record_step(void);
extern void *func_00049aa0(void *resource);
extern void boot_state_slot_noop_return_tail(void);
void *resource_free(void *record);
void *resource_alloc_mode1_wrapper(unsigned int size);

void func_00007688(void);
static void func_00007894(s32 slot);
static void boot_state_slot_payload_alloc_copy(u8 kind, void *src, u16 n, u8 **out);
static void boot_state_slot_render_noop_tail(s32 color, s32 shade, s32 x, s32 y, s32 x2, s32 y2);

void boot_state_global_reset(void) {
    u16 i;
    func_00025090();
    bzero(g_state_slot_records, 0x3F0);
    bzero(D_800C4C10, sizeof(D_800C4C10));
    D_800C4C20 = 1;
    D_800E79A0 = 8;
    g_boot_state_slot_queue_service_gate = 0;
    D_800AF0B0 = 0;
    D_800AF0A0.button = 0;
    D_800AF0A0.stick_y = 0;
    D_800AF0A0.stick_x = 0;
    D_800AF0A0.errno = 0;
    for (i = 0; i < 4; i++) {
        D_800AF0A6[i] = 0;
        D_800AF090[i] = &D_800AF0A0;
    }
    srand(func_00025090());
    D_800AF0B0 = func_00049a60(D_800AF0B0);
    boot_state_slot_queue_rebuild_priority_order();
}

void boot_state_slot_callback_dispatch(void) {
    s32 i;
    s32 last;
    last = 0;
    i = 0;
    do {
        D_800C4C20 = i;
        if (!(g_state_slot_records[i].flags & 0x2000) && (g_state_slot_records[i].flags & 0x8000) && g_state_slot_records[i].owner != 0) {
            bcopy(&g_state_slot_records[i], &D_800E7A30, 0xA8);
            if (i == D_800C4C10[0]) {
                D_800E7A30.flags2 |= 4;
            }
            D_800E7A30.unk04[0] = 6;
            D_800E7A30.unk98 = D_800AF0B0;
            ((BootStateSlotCallback)D_800E7A30.owner)(i);
            if (((SceneWinList *)D_800E7A30.unk98)->win != 0) {
                D_800E7A30.unk98 = func_00049a60(D_800E7A30.unk98);
                ((SceneWinList *)D_800E7A30.unk98)->win = D_800AF0B0->win;
                D_800AF0B0->win = 0;
                D_800E7A30.flags3 |= 2;
            } else {
                D_800E7A30.unk98 = 0;
            }
            D_800E7A30.flags |= 0x2000;
            if (i == D_800C4C10[0]) {
                D_800E7A30.flags2 &= ~4;
            }
            boot_state_slot_payload_alloc_copy(D_800E7A30.flags, D_800E91D0, D_800E7A30.size, &D_800E7A30.data);
            bcopy(&D_800E7A30, &g_state_slot_records[i], 0xA8);
            if (g_state_slot_records[i].flags2 & 2) {
                boot_state_slot_record_release_recursive(i);
            }
            last = i;
        }
        i++;
        i %= 6;
    } while (i != last);
    boot_state_slot_queue_rebuild_priority_order();
    for (i = 0; i < 6; i++) {
        D_800C4C20 = i;
        if (!(g_state_slot_records[i].flags & 0x2000) || !(g_state_slot_records[i].flags & 0x8000) || g_state_slot_records[i].update == 0) {
            continue;
        }
        bcopy(&g_state_slot_records[i], &D_800E7A30, 0xA8);
        if (i == D_800C4C10[0]) {
            D_800E7A30.flags2 |= 4;
        }
        func_00008564((BootStateSlotPayload *)D_800E7A30.data, D_800E91D0);
        func_00007894(i);
        D_800E7A30.update(i);
        if (D_800E7A30.flags3 & 2) {
            if (!(D_800E7A30.flags & 0x1000) && !(D_800E7A30.flags & 0x0800)) {
                func_0005219c(((SceneWinList *)D_800E7A30.unk98)->win, D_800E7A30.x - 6, D_800E7A30.y - 6,
                              D_800E7A30.x2 + 6, D_800E7A30.y2 + 6);
            }
            func_00049c14(D_800E7A30.unk98);
            func_00049c4c(D_800E7A30.unk98);
            if (((SceneWinList *)D_800E7A30.unk98)->win == 0) {
                D_800E7A30.flags2 |= 2;
            } else if (((SceneWinList *)D_800E7A30.unk98)->win->field26 == 0) {
                if (D_800E7A30.flags & 0x800) {
                    D_800E7A30.flags &= ~0x800;
                }
            } else {
                D_800E7A30.x = ((SceneWinList *)D_800E7A30.unk98)->win->field2C + 6;
                D_800E7A30.x2 = ((SceneWinList *)D_800E7A30.unk98)->win->field34 - 6;
                if (D_800E7A30.x2 < D_800E7A30.x) {
                    D_800E7A30.x = D_800E7A30.x2;
                }
                D_800E7A30.y = ((SceneWinList *)D_800E7A30.unk98)->win->field30 + 6;
                D_800E7A30.y2 = ((SceneWinList *)D_800E7A30.unk98)->win->field38 - 6;
                if (D_800E7A30.y2 < D_800E7A30.y) {
                    D_800E7A30.y = D_800E7A30.y2;
                }
            }
        }
        if (i == D_800C4C10[0]) {
            D_800E7A30.flags2 &= ~4;
        }
        boot_state_slot_payload_alloc_copy(D_800E7A30.flags, D_800E91D0, D_800E7A30.size, &D_800E7A30.data);
        bcopy(&D_800E7A30, &g_state_slot_records[i], 0xA8);
        if (g_state_slot_records[i].flags2 & 2) {
            boot_state_slot_record_release_recursive(i);
        }
        rand();
        if (--g_boot_state_slot_queue_service_gate == 0) {
            break;
        }
    }
    boot_state_slot_queue_rebuild_priority_order();
    D_800C4C20 = -1;
    func_00007688();
}

void boot_state_slot_render_callback_walk(void) {
    s32 i;
    s32 s;
    for (i = g_boot_state_slot_queue_service_gate - 1; i >= 0; i--) {
        s = D_800C4C10[i];
        D_800C4C20 = s;
        if (!(g_state_slot_records[s].flags & 0x2000) && g_state_slot_records[s].draw == 0) {
            continue;
        }
        bcopy(&g_state_slot_records[s], &D_800E7A30, 0xA8);
        if (i == 0) {
            D_800E7A30.flags2 |= 4;
        }
        func_00008564((BootStateSlotPayload *)D_800E7A30.data, D_800E91D0);
        if (D_800E7A30.flags3 & 2) {
            Gfx *g = gTitleCardDisplayListCursor;
            g->w0 = 0xDE000000;
            g->w1 = (u32)D_801869C8;
            gTitleCardDisplayListCursor = g + 1;
            func_00049c84(D_800E7A30.unk98);
        } else if (!(D_800E7A30.flags2 & 1) && D_800E7A30.unkA0 != 0) {
            Gfx *g = gTitleCardDisplayListCursor;
            g->w0 = 0xDE000000;
            g->w1 = (u32)D_801869C8;
            gTitleCardDisplayListCursor = g + 1;
            func_00049cbc(D_800E7A30.unkA0, D_800E7A30.x, D_800E7A30.y, D_800E7A30.x2, D_800E7A30.y2);
        }
        {
            Gfx *g = gTitleCardDisplayListCursor;
            g->w0 = 0xDE000000;
            g->w1 = (u32)D_801869C8;
            gTitleCardDisplayListCursor = g + 1;
        }
        D_800E7A30.draw(s);
        {
            Gfx *g = gTitleCardDisplayListCursor;
            g->w0 = 0xE7000000;
            g->w1 = 0;
            gTitleCardDisplayListCursor = g + 1;
        }
        if (!(D_800E7A30.flags2 & 1) && D_800E7A30.unkA0 == 0) {
            if (i == 0) {
                boot_state_slot_render_noop_tail(0xFFFF, 0x18C1, D_800E7A30.x, D_800E7A30.y, D_800E7A30.x2, D_800E7A30.y2);
            } else {
                boot_state_slot_render_noop_tail(0x4211, 0x843, D_800E7A30.x, D_800E7A30.y, D_800E7A30.x2, D_800E7A30.y2);
            }
        }
        if (i == 0) {
            D_800E7A30.flags2 &= ~4;
        }
        boot_state_slot_payload_alloc_copy(D_800E7A30.flags, D_800E91D0, D_800E7A30.size, &D_800E7A30.data);
        bcopy(&D_800E7A30, &g_state_slot_records[s], 0xA8);
    }
    D_800C4C20 = -1;
}

void func_000071C8(void)
{
    if (g_boot_state_slot_queue_service_gate != 0) {
        boot_state_slot_queue_record_step();
        boot_state_slot_queue_f000_record_step();
        boot_state_slot_queue_rebuild_priority_order();
    }
}

void boot_resource_global_handle_release(void)
{
    func_00049aa0(D_800AF0B0);
    D_800AF0B0 = 0;
}

static inline u16 SceneFindFree(void) {
    u16 i;
    for (i = 0; i < 6; i++) {
        if (!(g_state_slot_records[i].flags & 0x8000)) {
            return i;
        }
    }
    for (;;);
}

static inline u16 SceneFindAfterLast(void) {
    s16 i;
    for (i = 4; i >= 0; i--) {
        if (g_state_slot_records[i].flags & 0x8000) {
            return i + 1;
        }
    }
    for (;;);
}

void boot_resource_global_handle_slot_record_prepare(void) {
    D_800AF0B0 = func_00049a60(D_800AF0B0);
}

static u16 func_00007258(void) {
    u16 i;
    for (i = 0; i < 6; i++) {
        if (!(g_state_slot_records[i].flags & 0x8000)) {
            return i;
        }
    }
    for (;;) {
    }
}

static u16 func_000072AC(u16 start) {
    u16 i;
    for (i = start + 1; i < 6; i++) {
        if (!(g_state_slot_records[i].flags & 0x8000)) {
            return i;
        }
    }
    for (;;) {
    }
}

static u16 func_00007300(void) {
    s16 i;
    for (i = 4; i >= 0; i--) {
        if (g_state_slot_records[i].flags & 0x8000) {
            return i + 1;
        }
    }
    for (;;) {
    }
}

int func_0000735C(u16 flags, void *fn, s16 x, s16 y, s16 x2, s16 y2, u16 z) {
    u16 i = SceneFindFree();
    g_state_slot_records[i].flags = flags;
    g_state_slot_records[i].owner = fn;
    g_state_slot_records[i].x = x;
    g_state_slot_records[i].y = y;
    g_state_slot_records[i].x2 = x2;
    g_state_slot_records[i].y2 = y2;
    g_state_slot_records[i].unk0E = z;
    g_state_slot_records[i].parent = D_800C4C20;
    *(u16 *)g_state_slot_records[i].unkA4 = D_800E810E;
    return i;
}

s32 func_0000745C(u16 flags, void *fn, s16 x, s16 y, s16 x2, s16 y2, u16 z) {
    u16 i = SceneFindAfterLast();
    g_state_slot_records[i].flags = flags;
    g_state_slot_records[i].owner = fn;
    g_state_slot_records[i].x = x;
    g_state_slot_records[i].y = y;
    g_state_slot_records[i].x2 = x2;
    g_state_slot_records[i].y2 = y2;
    g_state_slot_records[i].unk0E = z;
    g_state_slot_records[i].parent = D_800C4C20;
    *(u16 *)g_state_slot_records[i].unkA4 = D_800E810E;
    return i;
}

void boot_state_slot_current_peer_record_flag_mark(void) {
    s32 i;
    if (D_800C4C20 < 0) {
        return;
    }
    for (i = 0; i < 6; i++) {
        if (i == D_800C4C20) {
            continue;
        }
        if (!(g_state_slot_records[i].flags & 0x8000)) {
            continue;
        }
        if ((g_state_slot_records[i].parent) != D_800C4C20) {
            continue;
        }
        boot_state_slot_record_release_recursive(i);
    }
    {
        u8 *p = &D_800E7A32;
        *p |= 2;
    }
}

void func_00007600(int target)
{
    int slot;

    if (target < 0) {
        return;
    }
    for (slot = 0; slot < 6; slot++) {
        if (slot != target && (g_state_slot_records[slot].flags & 0x8000)
            && g_state_slot_records[slot].parent == target) {
            boot_state_slot_record_release_recursive(slot);
        }
    }
}

void func_00007688(void)
{
    int slot;
    boot_state_slot_noop_return_tail();
    if ((u32)g_state_slot_status != 0xFFFF) {
        for (slot = 0; slot < 6; slot++) {
            if ((g_state_slot_records[slot].flags & 0x8000) &&
                (g_state_slot_records[slot].flags3 & 4)) {
                boot_state_slot_record_release_recursive(slot);
            }
        }
    }
}

int func_00007714(unsigned int target)
{
    int slot;
    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            (u32)g_state_slot_records[slot].owner == target) {
            return slot;
        }
    }
    return -1;
}

s32 func_00007768(s32 slot)
{
    s32 index;
    void **entries = g_state_slot_records[slot].slotsA;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    func_00023940(D_800ADF88, index);
    for (;;) {
    }
}

s32 func_000077D4(void)
{
    s32 index;
    void **entries = D_800E7A30.slotsA;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

static s32 func_0000780C(s32 slot)
{
    s32 index;
    void **entries = g_state_slot_records[slot].slotsB;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

s32 func_0000785C(void)
{
    s32 index;
    void **entries = D_800E7A30.slotsB;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

static void func_00007894(s32 slot)
{
    if (slot == D_800C4C10[0]) {
        D_800C4BE0 = (u8 **)D_800C47F0;
        D_800E8108 = D_800E79B0;
        D_800C4BDC = D_800E8100;
        D_800C4804 = D_800C4BD0;
        D_800C4C0C = D_800E79BC;
        D_800C4BE8 = D_800C49D2;
        D_800C4AD4 = D_800E7A24;
        D_800E9BC0 = D_800E797C;
        D_800E7A08 = D_800C480A;
        D_800C4BAC = D_800E9BE4;
        D_800C4B24 = D_800C4B28;
        D_800E7D6C = D_800C4BB0;
        D_800C4C4C = D_800E8700;
    } else {
        D_800C4BE0 = (u8 **)D_800AF090;
        D_800E8108 = D_800AF0A6;
        D_800C4BDC = D_800AF0A6;
        D_800C4804 = D_800AF0A6;
        D_800C4C0C = D_800AF0A6;
        D_800C4BE8 = D_800AF0A6;
        D_800C4AD4 = D_800AF0A6;
        D_800E9BC0 = D_800AF0A6;
        D_800E7A08 = D_800AF0A6;
        D_800C4BAC = D_800AF0A6;
        D_800C4B24 = D_800AF0A6;
        D_800E7D6C = D_800AF0A6;
        D_800C4C4C = D_800AF0A6;
    }
}

void boot_state_slot_queue_record_step(void)
{
    s32 x_fixed = 0, y_fixed = 0;
    s32 index;
    const s32 right = 319, bottom = 239;

    for (index = 0; index < g_boot_state_slot_queue_service_gate; ++index) {
        s32 slot = D_800C4C10[index];
        u16 flags = g_state_slot_records[slot].flags;
        u8 finished_axes;

        if ((flags & 0xE800) != 0xE800 || (g_state_slot_records[slot].flags3 & 2)) {
            continue;
        }
        finished_axes = 0;
        if (!(flags & 0x400)) {
            g_state_slot_records[slot].unk2C = 0;
            g_state_slot_records[slot].flags |= 0x400;
        }

        {
            s32 stride = ((s32)g_state_slot_records[slot].unk28 * 256) / g_state_slot_records[slot].unk04[0];
            s32 mode = (g_state_slot_records[slot].flags2 & 0xC0);
            if ((mode == 0) || (mode == 0x40)) {
                x_fixed = ((g_state_slot_records[slot].x2 * 256) | (u8)g_state_slot_records[slot].unk2C) + stride;
                g_state_slot_records[slot].x2 = x_fixed >> 8;
                if (g_state_slot_records[slot].x2 >= g_state_slot_records[slot].x + g_state_slot_records[slot].unk28 - 1) {
                    g_state_slot_records[slot].x2 = g_state_slot_records[slot].x + g_state_slot_records[slot].unk28 - 1;
                    finished_axes |= 1;
                }
                if (g_state_slot_records[slot].x2 >= 320) {
                    g_state_slot_records[slot].x += right - g_state_slot_records[slot].x2;
                    g_state_slot_records[slot].x2 = right;
                    if (g_state_slot_records[slot].x < 0) {
                        g_state_slot_records[slot].x = 0;
                        finished_axes |= 1;
                    }
                }
            } else if ((mode == 0x40) || (mode == 0x80)) {
                x_fixed = ((g_state_slot_records[slot].x * 256) | (u8)g_state_slot_records[slot].unk2C) - stride;
                g_state_slot_records[slot].x = x_fixed >> 8;
                if (g_state_slot_records[slot].x <= g_state_slot_records[slot].x2 - g_state_slot_records[slot].unk28 + 1) {
                    g_state_slot_records[slot].x = g_state_slot_records[slot].x2 - g_state_slot_records[slot].unk28 + 1;
                    finished_axes |= 1;
                }
                if (g_state_slot_records[slot].x < 0) {
                    g_state_slot_records[slot].x2 -= g_state_slot_records[slot].x;
                    g_state_slot_records[slot].x = 0;
                    if (g_state_slot_records[slot].x2 >= 320) {
                        g_state_slot_records[slot].x2 = right;
                        finished_axes |= 1;
                    }
                }
            }
        }

        {
            s32 stride = ((s32)g_state_slot_records[slot].unk2A * 256) / g_state_slot_records[slot].unk04[0];
            s32 mode = (g_state_slot_records[slot].flags2 & 0x30);
            if ((mode == 0) || (mode == 0x20)) {
                y_fixed = ((g_state_slot_records[slot].y2 * 256) | (g_state_slot_records[slot].unk2C >> 8)) + stride;
                g_state_slot_records[slot].y2 = y_fixed >> 8;
                if (g_state_slot_records[slot].y2 >= g_state_slot_records[slot].y + g_state_slot_records[slot].unk2A - 1) {
                    g_state_slot_records[slot].y2 = g_state_slot_records[slot].y + g_state_slot_records[slot].unk2A - 1;
                    finished_axes |= 2;
                }
                if (g_state_slot_records[slot].y2 >= 240) {
                    g_state_slot_records[slot].y += bottom - g_state_slot_records[slot].y2;
                    g_state_slot_records[slot].y2 = bottom;
                    if (g_state_slot_records[slot].y < 0) {
                        g_state_slot_records[slot].y = 0;
                        finished_axes |= 2;
                    }
                }
            } else if ((mode == 0x10) || (mode == 0x20)) {
                y_fixed = ((g_state_slot_records[slot].y * 256) | (g_state_slot_records[slot].unk2C >> 8)) - stride;
                g_state_slot_records[slot].y = y_fixed >> 8;
                if (g_state_slot_records[slot].y <= g_state_slot_records[slot].y2 - g_state_slot_records[slot].unk2A + 1) {
                    g_state_slot_records[slot].y = g_state_slot_records[slot].y2 - g_state_slot_records[slot].unk2A + 1;
                    finished_axes |= 2;
                }
                if (g_state_slot_records[slot].y < 0) {
                    g_state_slot_records[slot].y2 -= g_state_slot_records[slot].y;
                    g_state_slot_records[slot].y = 0;
                    if (g_state_slot_records[slot].y2 >= 240) {
                        g_state_slot_records[slot].y2 = bottom;
                        finished_axes |= 2;
                    }
                }
            }
        }
        g_state_slot_records[slot].unk2C = ((u8)x_fixed << 8) | (u8)y_fixed;
        if (finished_axes == 3) {
            g_state_slot_records[slot].flags &= 0xF3FF;
        }
    }
}

void boot_state_slot_queue_f000_record_step(void) {
    s32 i;
    s32 s;
    s32 dx;
    s32 dy;
    for (i = 0; i < g_boot_state_slot_queue_service_gate; i++) {
        s = D_800C4C10[i];
        if ((g_state_slot_records[s].flags & 0xF000) != 0xF000) {
            continue;
        }
        if (g_state_slot_records[s].flags3 & 2) {
            continue;
        }
        if (g_state_slot_records[s].x2 == g_state_slot_records[s].x + D_800E79A0 - 1
            && g_state_slot_records[s].y2 == g_state_slot_records[s].y + D_800E79A0 - 1) {
            boot_state_slot_record_release_recursive(s);
            continue;
        }
        if (!(g_state_slot_records[s].flags & 0x400)) {
            dx = ((g_state_slot_records[s].x2 - g_state_slot_records[s].x + 1) << 8) / g_state_slot_records[s].unk04[0];
            dy = ((g_state_slot_records[s].y2 - g_state_slot_records[s].y + 1) << 8) / g_state_slot_records[s].unk04[0];
            g_state_slot_records[s].unk2E = 0;
            g_state_slot_records[s].flags |= 0x400;
            g_state_slot_records[s].unk28 = dx >> 8;
            g_state_slot_records[s].unk2A = dy >> 8;
            g_state_slot_records[s].unk2C = ((u8)dy << 8) | (u8)dx;
        }
        dx = (g_state_slot_records[s].unk28 << 8) | (g_state_slot_records[s].unk2C & 0xFF);
        dy = (g_state_slot_records[s].unk2A << 8) | (g_state_slot_records[s].unk2C >> 8);
        {
            s32 nx = ((g_state_slot_records[s].x2 << 8) | (g_state_slot_records[s].unk2E & 0xFF)) - dx;
            s32 ny = ((g_state_slot_records[s].y2 << 8) | (g_state_slot_records[s].unk2E >> 8)) - dy;
            g_state_slot_records[s].x2 = nx >> 8;
            g_state_slot_records[s].y2 = ny >> 8;
            g_state_slot_records[s].unk2E = (nx & 0xFF) | ((ny & 0xFF) << 8);
        }
        if (g_state_slot_records[s].x2 < g_state_slot_records[s].x + D_800E79A0 - 1) {
            g_state_slot_records[s].x2 = g_state_slot_records[s].x + D_800E79A0 - 1;
        }
        if (g_state_slot_records[s].y2 < g_state_slot_records[s].y + D_800E79A0 - 1) {
            g_state_slot_records[s].y2 = g_state_slot_records[s].y + D_800E79A0 - 1;
        }
    }
}

void boot_state_slot_noop_return_tail(void)
{
}

static inline void release_children(s32 slot)
{
    s32 index;
    if (slot >= 0) {
        for (index = 0; index < 6; index++) {
            if (index != slot && (g_state_slot_records[index].flags & 0x8000) &&
                g_state_slot_records[index].parent == slot) {
                boot_state_slot_record_release_recursive(index);
            }
        }
    }
}

void boot_state_slot_record_release_recursive(s32 slot)
{
    s32 index;
    if (g_state_slot_records[slot].flags3 & 8) {
        release_children(slot);
    }
    if (g_state_slot_records[slot].exit) {
        g_state_slot_records[slot].exit(slot);
    }
    for (index = 0; index < 10; index++) {
        if (g_state_slot_records[slot].slotsA[index]) {
            resource_free(g_state_slot_records[slot].slotsA[index]);
        }
    }
    resource_free(g_state_slot_records[slot].data);
    bzero(&g_state_slot_records[slot], sizeof(Scene));
}

static void boot_state_slot_payload_alloc_copy(u8 kind, void *source, u16 size, u8 **out) {
    u8 *payload;
    if (size == 0) {
        *out = 0;
        return;
    }
    if (kind & 1) {
        return;
    }
    payload = resource_alloc_mode1_wrapper(size + 6);
    *out = payload;
    payload[0] = kind;
    ((BootStateSlotPayload *)payload)->payload_size_02 = size;
    ((u16 *)payload)[2] = size;
    bcopy(source, payload + 6, size);
}

void func_00008564(BootStateSlotPayload *payload, void *destination)
{
    if (payload != 0) {
        bcopy((unsigned char *)payload + 6, destination, payload->payload_size_02);
        resource_free(payload);
    }
}

void boot_state_slot_queue_rebuild_priority_order(void)
{
    s32 slot, rank, ordered_slot, count;
    u16 *const order = D_800C4C10;
    u16 *const following = D_800C4C10 + 1;

    g_boot_state_slot_queue_service_gate = 0;
    for (slot = 0; slot < 6; slot++) {
        if (g_state_slot_records[slot].flags & 0x8000) {
            for (rank = g_boot_state_slot_queue_service_gate - 1; rank >= 0; rank--) {
                u16 previous = order[rank];
                u16 active = g_state_slot_records[slot].unk0E;
                u16 earlier = g_state_slot_records[previous].unk0E;
                if (active <= earlier) {
                    break;
                }
                following[rank] = previous;
            }
            following[rank] = slot;
            g_boot_state_slot_queue_service_gate++;
        }
    }

    count = g_boot_state_slot_queue_service_gate;
    rank = count + 10;
    for (slot = 0; slot < g_boot_state_slot_queue_service_gate; slot++) {
        ordered_slot = order[slot];
        if (g_state_slot_records[ordered_slot].unk0E) {
            g_state_slot_records[ordered_slot].unk0E = rank--;
        }
    }
}

static void boot_state_slot_render_noop_tail(s32 color, s32 shade, s32 x, s32 y, s32 x2, s32 y2)
{
}
