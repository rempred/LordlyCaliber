/*
 * Run the shared stage map and army organization tutorial scripts.
 * func_001BAC6C dispatches common and mode-specific commands across eight
 * slots. Other handlers manage input masks and panel order.
 */
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/cutscene_panels.h"
#include "game/ovl18_table_panels.h"
#include "game/tutorial_overlays.h"
#include "game/panel_list_aliases.h"
#include "overlays/descriptor_18_panels.h"
#include "overlays/descriptor_18_script_records.h"

typedef struct {
    u8 used;
    u8 value;
    u16 id;
} ScriptSlot;

typedef struct { s32 order; Panel *panel; } Entry;

typedef struct {
    u8 opcode, slot;
    u16 id;
    s16 left, top, right, bottom;
    s32 text_index;
    u16 sprite;
    u8 palette, flags;
} ScriptCommand;

typedef struct {
    u8 pad00[8];
    ScriptCommand *volatile pc;
} ScriptCommandContext;

typedef struct {
    u8 *vram;
    u8 *vramEnd;
    u32 romStart;
    u32 romEnd;
    u8 *bssStart;
    u8 *bssEnd;
    u8 *textStart;
    u8 *textEnd;
    u8 *dataStart;
    u8 *dataEnd;
} OvlDesc;

typedef struct {
    s32 a;
    TableScriptHandler *handlers;
    void (*init)(void);
    void (*update)(void);
    void (**callbacks)(void);
    u8 *e;
    s32 f;
} EvSetup;

typedef struct {
    u8 pad00;
    u8 state;
    u8 pad02[6];
    u8 *pc;
} ScriptContext;

typedef struct { s32 used; u8 b[0x58]; } ScriptRes;

extern ScriptSlot D_8022A1F0[8];
static s32 D_8022A210;
static s32 *D_8022A214;
static u16 D_8022A218[12];
static s32 D_8022A230;
static u8 *D_8022A234;
static s32 D_8022A238;
static s32 D_8022A23C;
static s32 D_8022A240;
static s32 D_8022A244;
static u8 *D_8022A248;
static s32 D_8022A24C;
static volatile s32 D_8022A250;
static u16 D_8022A254;
static u16 D_8022A256;
/* The flag save order differs from the restore groups and enable masks. */
extern u16 D_800E79B0[4];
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

static u16 *D_80229CB0[12] = {
    D_800E79B0, &D_800E8100, D_800C4BD0,
    D_800E79BC, D_800C49D2, D_800E7A24,
    D_800E797C, D_800C480A, D_800E9BE4,
    D_800C4B28, D_800C4BB0, D_800E8700,
};
static u16 *D_80229CE0[3] = {
    &D_800E8100, D_800E7A24, D_800C4B28,
};
static u16 *D_80229CEC[3] = {
    D_800E79B0, D_800C49D2, D_800E9BE4,
};
static u16 *D_80229CF8[3] = {
    D_800E79BC, D_800C480A, D_800E8700,
};
static u16 *D_80229D04[3] = {
    D_800C4BD0, D_800E797C, D_800C4BB0,
};
static u16 *D_80229D10[6] = {
    &D_800E8100, D_800E79BC, D_800E7A24,
    D_800C480A, D_800C4B28, D_800E8700,
};
static u16 *D_80229D28[3] = {
    D_800E79B0, D_800C49D2, D_800E9BE4,
};

extern u16 D_8022A822;
extern u16 D_8022A830;
u16 D_8022A828;
extern u8 *D_800C47F0[];
extern u8 D_801936E0;
typedef s32 (*TutorialHandler)(ScriptCtx *);
static TutorialHandler D_80229D34[44];
extern u8 D_80196AEC;
extern s32 D_8022A82C;
static OvlDesc s_tutorialOverlays[2];
static const u32 s_80229E34[13] = { 0 };
/* Mode zero has no handler table. The army setup ends this row
 * after the update callback, with the remaining fields zero in the next row. */
static const EvSetup D_80229E68[2] = {
    { 0 },
    { 0xAC, D_8022D010, func_001C3534, func_001C332C, D_8022D164, &D_802305C4, 8 },
};
static const struct {
    s32 limit;
    TableScriptHandler *handlers;
    void (*init)(void);
    void (*update)(void);
} s_armySetup = { 0x84, D_8022A9E0, func_001C906C, func_001C9050 };

extern s8 D_800E9C0A[];
extern u8 D_8022A821;

void bzero(void *p, s32 size);
void *resource_alloc(u32);
void *resource_free(void *);
void func_001BF4DC(void);
void func_001C0FC8(u8 *, s32, s32, s32);
void func_001C1024(u32, s32);
void func_001BDC6C(void);
void func_001C13E0(void);
void func_001C1DF4(void);
void func_001C2938(void);
void func_001C2A40(void);
void func_001C1FF4(void);
void func_001C1488(void);
void func_001BDF2C(void);
void func_001BDCF8(void);
void func_001C156C(void);
void func_001C2064(void);
void os_inval_icache(void *p, s32 n);
void os_inval_dcache(void *p, s32 n);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_001BDD70(void);
void func_001BDE70(void);
void func_001C2A6C(void);
s32 func_001C1078(s32 index);
void func_00052284(struct Panel *);
ScriptRes *func_001BF274(unsigned int id);
void func_001C1F98(s32 i);
void func_001C20F8(s32 i);
s32 func_001C2150(s32 i);
void func_001BD430(u8 *o, u16 a);
void func_001C2714(s16 *list);

void func_001BA050(void)
{
    bzero(D_8022A1F0, 0x20);
}

inline void func_001BA074(u16 id, u8 v)
{
    s32 i;
    for (i = 0; i < 8; i++) {
        if (D_8022A1F0[i].used == 0) {
            break;
        }
    }
    if (i >= 8) {
        for (;;) {
        }
    }
    D_8022A1F0[i].value = v;
    D_8022A1F0[i].id = id;
    D_8022A1F0[i].used = 1;
}

void func_001BA0E0(u16 id)
{
    s32 i;
    for (i = 0; i < 8; i++) {
        if (D_8022A1F0[i].used != 0 && D_8022A1F0[i].id == id) {
            D_8022A1F0[i].value = 0;
            D_8022A1F0[i].id = 0;
            D_8022A1F0[i].used = 0;
            return;
        }
    }
}

static __inline__ void detach(Panel *panel)
{
    Panel *previous = panel->link00;
    if (!previous) previous = (Panel *)g_panel_list;
    previous->link04 = panel->link04;
    if (panel->link04) panel->link04->link00 = panel->link00;
    panel->link04 = 0;
    panel->link00 = 0;
}

static __inline__ void append_sorted(Entry **entries, s32 count)
{
    s32 left, right;
    s32 next;
    Panel *tail;
    if (count <= 0) return;
    for (left = 0; left < count - 1; left++) {
        for (right = left + 1; right < count; right++) {
            if (entries[right]->order < entries[left]->order) {
                Entry *swap = entries[left];
                entries[left] = entries[right];
                entries[right] = swap;
            }
        }
    }
    tail = g_panel_list->link04;
    if (tail) {
        while (tail->link04) tail = tail->link04;
        next = 0;
    } else {
        g_panel_list->link04 = entries[0]->panel;
        tail = entries[0]->panel;
        next = 1;
    }
    for (; next < count; next++) {
        tail->link04 = entries[next]->panel;
        entries[next]->panel->link00 = tail;
        tail = entries[next]->panel;
    }
}

static __inline__ s32 collect(Entry *pool, Entry **entries)
{
    s32 count = 0, slot;
    for (slot = 0; slot < 8; slot++) {
        if (D_8022A1F0[slot].used) {
            Panel *panel = panel_find_by_id(D_8022A1F0[slot].id);
            if (panel) {
                detach(panel);
                pool[count].order = D_8022A1F0[slot].value;
                pool[count].panel = panel;
                entries[count] = &pool[count];
                count++;
            } else {
                D_8022A1F0[slot].used = 0;
            }
        }
    }
    entries[count] = 0;
    return count;
}

void func_001BA140(void)
{
    Entry *pool = resource_alloc(9 * sizeof(*pool));
    Entry **entries = resource_alloc(9 * sizeof(*entries));
    s32 count = collect(pool, entries);
    append_sorted(entries, count);
    resource_free(entries);
    resource_free(pool);
}

inline void func_001BA37C(void)
{
    if (D_8022A248 != 0 && D_8022A24C != 0) {
        bzero(D_8022A248, D_8022A24C);
    }
    D_8022A250 = 0;
}

u8 *func_001BA3BC(s32 i)
{
    if (D_8022A214 == 0) {
        for (;;) {
        }
    }
    return (u8 *)((s32)D_8022A214 + D_8022A214[i]);
}

void func_001BA3EC(s32 id)
{
    if (D_8022A210 != id) {
        if (D_8022A210 != -1) {
            boot_command_stream_resource_node_dispatch(0x21C3C38, D_8022A210, -0x11);
        }
        D_8022A210 = id;
    }
    if (id != -1) {
        D_8022A214 = boot_command_stream_dispatch(0x21C3C38, id, -4, 0);
    } else {
        D_8022A214 = 0;
    }
}

void func_001BA464(void)
{
    u32 i;
    for (i = 0; i < 12; i++) {
        *D_80229CB0[i] = D_8022A218[i] & ~D_8022A822;
    }
}

void func_001BA4B0(u16 bits)
{
    s32 i;
    s32 j;
    for (i = 0; i < 3; i++) {
        u16 *p = D_80229CE0[i];
        for (j = 0; j < 4; j++) {
            *p &= ~bits;
        }
    }
}

void func_001BA4FC(u16 bits)
{
    s32 i;
    s32 j;
    for (i = 0; i < 3; i++) {
        u16 *p = D_80229CEC[i];
        for (j = 0; j < 4; j++) {
            *p &= ~bits;
        }
    }
}

void func_001BA548(u16 bits)
{
    s32 i;
    s32 j;
    for (i = 0; i < 3; i++) {
        u16 *p = D_80229CF8[i];
        for (j = 0; j < 4; j++) {
            *p &= ~bits;
        }
    }
}

void func_001BA594(u16 bits)
{
    s32 i;
    s32 j;
    for (i = 0; i < 3; i++) {
        u16 *p = D_80229D04[i];
        for (j = 0; j < 4; j++) {
            *p &= ~bits;
        }
    }
}

static __inline__ void clear_flags(u16 **slots, u16 bits)
{
    s32 slot, pass;
    for (slot = 0; slot < 3; slot++) {
        u16 *flags = slots[slot];
        for (pass = 0; pass < 4; pass++) {
            *flags &= ~bits;
        }
    }
}

void func_001BA5E8(void)
{
    u32 index;
    u32 mask_slot;
    u32 enable_slot;
    if (D_8022A254 & 0x8000) return;
    D_8022A254 |= 0x8000;
    for (index = 0; index < 12; index++) {
        D_8022A218[index] = *D_80229CB0[index];
    }
    func_001BF4DC();
    clear_flags(D_80229CE0, D_8022A830);
    clear_flags(D_80229CEC, D_8022A830);
    clear_flags(D_80229CF8, D_8022A830);
    clear_flags(D_80229D04, D_8022A830);
    if (D_8022A254 & 1) {
        s32 slot;
        for (slot = 0; slot < 4; slot++) {
            D_800C47F0[slot][2] = 0;
            D_800C47F0[slot][3] = 0;
        }
    }
    if (D_8022A254 & 2) {
        for (enable_slot = 0; enable_slot < 6; enable_slot++) {
            *D_80229D10[enable_slot] |= D_8022A828;
        }
        D_8022A254 &= ~2;
    }
    for (mask_slot = 0; mask_slot < 3; mask_slot++) {
        *D_80229D28[mask_slot] |= D_8022A256;
    }
    {
        void (*callback)(void) = (void (*)(void))D_8022A250;
        if (callback) callback();
    }
}

void func_001BA860(ScriptCtx *ctx)
{
    bzero(ctx, 0x38);
}

s32 func_001BA87C(ScriptCtx *script)
{
    ScriptCommandContext *context = (ScriptCommandContext *)script;
    ScriptCommand *initial = context->pc;
    ScriptCommand *command;
    s32 id = initial->id;
    s32 text_index = initial->text_index;
    u8 *base;
    u8 *text;
    u8 *record;
    s16 left, top, right, bottom;
    if (!D_8022A214) {
        for (;;) {}
    }
    base = (u8 *)D_8022A214;
    text = base + ((s32 *)base)[text_index];
    command = context->pc;
    if (command->flags & 0x10) {
        s32 mid_x = (command->left + command->right) / 2;
        s32 mid_y = (command->top + command->bottom) / 2;
        left = mid_x - 4;
        right = mid_x + 4;
        top = mid_y - 4;
        bottom = mid_y + 4;
    } else {
        left = command->left;
        top = command->top;
        right = command->right;
        bottom = command->bottom;
    }
    record = func_001C1158(id, text, context->pc->flags, left, top, right, bottom,
                           context->pc->left, context->pc->top, context->pc->right, context->pc->bottom);
    {
        ScriptCommand *next = context->pc;
        if (next->sprite) {
            func_001C0FC8(record, next->sprite, next->palette, next->flags);
        }
    }
    func_001C1024(id, (u8)(context->pc->slot + 1));
    context->pc += 1;
    return 0;
}

s32 func_001BA9F4(ScriptCtx *script)
{
    u8 *ctx = (u8 *)script;
    s32 k = *(s32 *)(*(u8 **)(ctx + 8) + 8);
    u8 *cmd;
    u8 *text;
    s32 i;
    u16 id;
    u8 v;
    if (D_8022A214 == 0) {
        for (;;);
    }
    text = (u8 *)D_8022A214 + D_8022A214[k];
    func_001C216C((*(u8 **)(ctx + 8))[3], text,
                             *(s16 *)(*(u8 **)(ctx + 8) + 4), *(s16 *)(*(u8 **)(ctx + 8) + 6), (*(u8 **)(ctx + 8))[1]);
    cmd = *(u8 **)(ctx + 8);
    id = cmd[3] | 0x5400;
    v = cmd[2] + 1;
    for (i = 0; i < 8; i++) {
        if (D_8022A1F0[i].used == 0) {
            break;
        }
    }
    if (i >= 8) {
        for (;;) {
        }
    }
    D_8022A1F0[i].id = id;
    D_8022A1F0[i].value = v;
    D_8022A1F0[i].used = 1;
    *(u8 **)(ctx + 8) += 12;
    return 0;
}

ScriptCtx *func_001BAAF0(u8 *base, s32 off, s32 idx)
{
    ScriptCtx *c;
    if (idx < 0 || idx >= D_8022A230) {
        for (;;) {
        }
    }
    c = (ScriptCtx *)(D_8022A234 + idx * 0x38);
    bzero(c, 0x38);
    c->pc = base + off;
    c->unk00 = 1;
    c->base = base;
    return c;
}

ScriptCtx *func_001BAB84(u8 *base, s32 off)
{
    ScriptCtx *ctx;
    s32 i;
    if (!D_801936E0) {
        return 0;
    }
    if (D_8022A234 == 0) {
        for (;;) {
        }
    }
    for (i = 0; i < D_8022A230; i++) {
        if (D_8022A234[i * 0x38] == 0) {
            break;
        }
    }
    if (i < 0 || i >= D_8022A230) {
        for (;;) {
        }
    }
    ctx = (ScriptCtx *)(D_8022A234 + i * 0x38);
    bzero(ctx, 0x38);
    ctx->pc = base + off;
    ctx->base = base;
    ctx->unk00 = 1;
    return ctx;
}

void func_001BAC6C(void)
{
    s32 i;
    if (D_801936E0 != 0) {
        D_8022A828 = 0;
        D_8022A254 &= 0x7FFF;
        for (i = 0; i < D_8022A230; i++) {
            ScriptCtx *c = (ScriptCtx *)(D_8022A234 + i * 0x38);
            if (c->unk00 == 0) {
                continue;
            }
            for (;;) {
                s32 (**tbl)(ScriptCtx *);
                u8 t = *c->pc;
                u8 op;
                if (t & 0x80) {
                    if (D_8022A23C == 0) {
                        for (;;) {
                        }
                    }
                    if (*c->pc >= D_8022A238) {
                        for (;;) {
                        }
                    }
                    tbl = (s32 (**)(ScriptCtx *))D_8022A23C;
                    op = *c->pc & 0x7F;
                } else {
                    tbl = D_80229D34;
                    op = t;
                }
                if (tbl[op](c) != 0) {
                    break;
                }
            }
        }
        if (D_8022A240 != 0) {
            ((void (*)(void))D_8022A240)();
        }
        func_001BDC6C();
        func_001C13E0();
        func_001C1DF4();
        func_001C2938();
    }
}

void func_001BADD0(void)
{
    if (D_801936E0) {
        resource_free(D_8022A234);
        func_001C2A40();
        func_001C1FF4();
        func_001C1488();
        func_001BDF2C();
        func_001BDCF8();
        D_80196AEC &= 0x7F;
        boot_command_stream_resource_node_dispatch(0x21C3C38, -0x11);
    }
}

void func_001BAE48(void)
{
    OvlDesc *o;
    const EvSetup *e;
    if (D_801936E0 == 0) {
        return;
    }
    D_8022A230 = 8;
    D_8022A234 = resource_alloc(0x1C0);
    bzero(D_8022A234, 0x1C0);
    D_8022A82C = 0;
    bzero(D_8022A218, 0x18);
    D_8022A254 = 0;
    D_8022A256 = 0;
    D_8022A828 = 0;
    D_8022A830 = 0;
    D_8022A822 = 0;
    bzero(D_8022A1F0, 0x20);
    o = &s_tutorialOverlays[D_801936E0 - 1];
    D_8022A214 = 0;
    D_8022A210 = -1;
    if (o->vram != 0) {
        os_inval_icache(o->textStart, o->textEnd - o->textStart);
        os_inval_dcache(o->dataStart, o->dataEnd - o->dataStart);
        func_0002de50(o->romStart, o->vram, o->romEnd - o->romStart);
        if (o->bssEnd != o->bssStart) {
            bzero(o->bssStart, o->bssEnd - o->bssStart);
        }
    }
    e = (const EvSetup *)((u32)&D_80229E68 + D_801936E0 * sizeof(EvSetup));
    D_8022A238 = e->a;
    D_8022A23C = (s32)e->handlers;
    if (e->init != 0) {
        e->init();
    }
    D_8022A240 = (s32)e->update;
    D_8022A244 = (s32)e->callbacks;
    D_8022A248 = e->e;
    D_8022A24C = e->f;
    func_001BDD70();
    func_001BA074(0x5100, 0xFF);
    func_001BDE70();
    func_001C156C();
    func_001C2064();
    func_001C2A6C();
    func_001BA074(0x5500, 0);
    func_001BA37C();
    D_80196AEC |= 0x80;
}

s32 func_001BB11C(ScriptCtx *context)
{
    context->pc += 4;
    return 0;
}

s32 func_001BB130(ScriptCtx *ctx)
{
    bzero(ctx, 0x38);
    return 1;
}

s32 func_001BB154(ScriptCtx *ctx)
{
    s32 r = 0;
    s16 n;
    if (ctx->state == 0) {
        ctx->cond = 0;
        ctx->state = 1;
    }
    n = *(s16 *)(ctx->pc + 2);
    if (n == -1) {
        r = 1;
    } else if ((s16)ctx->cond < n) {
        ctx->cond++;
        r = 1;
    } else {
        ctx->state = 0;
        ctx->pc += 4;
    }
    return r;
}

s32 func_001BB1C4(ScriptCtx *ctx)
{
    u8 *ret;
    if (ctx->loopDepth >= 4) {
        for (;;) {
        }
    }
    ctx->loopCount[ctx->loopDepth++] = 0;
    ret = ctx->pc;
    if (ctx->depth >= 4) {
        for (;;) {
        }
    }
    ctx->stack[ctx->depth++] = ret;
    ctx->pc += 4;
    return 0;
}

s32 func_001BB23C(ScriptCtx *ctx)
{
    s16 n;
    u16 *p;
    u8 *start;
    if (ctx->loopDepth == 0) {
        for (;;) {
        }
    }
    p = &ctx->loopCount[ctx->loopDepth - 1];
    start = ctx->stack[ctx->depth - 1];
    n = ++*p;
    if (*(s16 *)(start + 2) < 0 || n < *(s16 *)(start + 2)) {
        ctx->pc = start + 4;
    } else {
        if (ctx->depth == 0) {
            for (;;) {
            }
        }
        ctx->depth--;
        ctx->loopDepth--;
        ctx->pc += 4;
    }
    return 0;
}

s32 func_001BB2E0(ScriptCtx *ctx)
{
    u8 *ret = ctx->pc + 8;
    if (ctx->depth >= 4) {
        for (;;) {
        }
    }
    ctx->stack[ctx->depth++] = ret;
    ctx->pc = (u8 *)(*(s32 *)(ctx->pc + 4) + (s32)ctx->base);
    return 0;
}

s32 func_001BB330(ScriptCtx *ctx)
{
    if (ctx->depth == 0) {
        for (;;) {
        }
    }
    ctx->depth--;
    ctx->pc = ctx->stack[ctx->depth];
    return 0;
}

s32 func_001BB36C(ScriptCtx *ctx)
{
    ctx->pc = (u8 *)(*(s32 *)(ctx->pc + 4) + (s32)ctx->base);
    return 0;
}

s32 func_001BB388(ScriptCtx *ctx)
{
    ctx->pc = ctx->cond ? (u8 *)(*(s32 *)(ctx->pc + 4) + (s32)ctx->base) : ctx->pc + 8;
    return 0;
}

s32 func_001BB3BC(ScriptCtx *ctx)
{
    ctx->pc = !ctx->cond ? (u8 *)(*(s32 *)(ctx->pc + 4) + (s32)ctx->base) : ctx->pc + 8;
    return 0;
}

s32 func_001BB3F0(ScriptCtx *ctx)
{
    u16 n = ctx->cond;
    if (n != 0) {
        ctx->pc = (u8 *)(((s32 *)(*(s32 *)(ctx->pc + 4) + (s32)ctx->base))[n - 1] + (s32)ctx->base);
    } else {
        ctx->pc += 8;
    }
    return 0;
}

s32 func_001BB438(ScriptCtx *script)
{
    ScriptContext *context = (ScriptContext *)script;
    s32 pending = 1;
    switch (context->state) {
        case 0:
            if (func_001C1078(*(u16 *)(context->pc + 2))) context->state = 1;
            break;
        case 1:
            pending = 0;
            context->state = 0;
            context->pc += 4;
            break;
        default:
            break;
    }
    return pending;
}

s32 func_001BB4AC(ScriptCtx *c)
{
    void *o = panel_find_by_id(c->pc[3] | 0x5200);
    if (o == 0) {
        for (;;) {
        }
    }
    if (c->pc[2] != 0) {
        func_00052284(o);
    } else {
        panel_destroy(o);
    }
    c->pc += 4;
    return 0;
}

s32 func_001BB528(ScriptCtx *ctx)
{
    u8 *o = (u8 *)func_001BF274(ctx->pc[3]);
    o[0x10] |= ctx->pc[2];
    ctx->pc += 4;
    return 0;
}

s32 func_001BB578(ScriptCtx *ctx)
{
    u8 *o = (u8 *)func_001BF274(ctx->pc[3]);
    o[0x10] &= ~ctx->pc[2];
    ctx->pc += 4;
    return 0;
}

s32 func_001BB5CC(ScriptCtx *ctx)
{
    u8 *pc = ctx->pc;
    u8 id = pc[3];
    s32 r = 1;
    switch (ctx->state) {
        case 0:
            if (pc[2] != 0) {
                func_001C20F8(id);
                ctx->state++;
            } else {
                r = 0;
            }
            break;
        case 1:
            r = func_001C2150(id) == 0;
            break;
    }
    if (!r) {
        func_001C1F98(id);
        ctx->state = 0;
        ctx->pc += 4;
    }
    return r;
}

s32 func_001BB674(ScriptCtx *ctx)
{
    s32 v = *(s32 *)(ctx->pc + 4);
    ctx->pc = ctx->pc + 8;
    D_8022A82C = v;
    return 0;
}

s32 func_001BB698(ScriptCtx *ctx)
{
    s32 r = 0;
    if (D_8022A82C == *(s32 *)(ctx->pc + 4)) {
        D_8022A82C = 0;
        ctx->pc += 8;
    } else {
        r = 1;
    }
    return r;
}

s32 func_001BB6D4(ScriptCtx *ctx)
{
    u16 a = D_8022A830 | ((ScriptCommand *)ctx->pc)->id;
    u16 b = D_8022A822 | ((ScriptCommand *)ctx->pc)->id;
    ctx->pc += 4;
    D_8022A830 = a;
    D_8022A822 = b;
    return 0;
}

s32 func_001BB720(ScriptCtx *ctx)
{
  u16 a = ~(*((u16 *) (ctx->pc + 2)));
  u16 b = ~(*((u16 *) (ctx->pc + 2)));
  ctx->pc += 4;
  D_8022A830 &= a;
  D_8022A822 &= b;
  return 0;
}

s32 func_001BB774(ScriptCtx *ctx)
{
    D_8022A254 |= 1;
    ctx->pc += 4;
    return 0;
}

s32 func_001BB79C(ScriptCtx *ctx)
{
    D_8022A254 &= ~1;
    ctx->pc += 4;
    return 0;
}

s32 func_001BB7C4(ScriptCtx *ctx)
{
  u16 a = D_8022A828 | (*((u16 *) (ctx->pc + 2)));
  ScriptCtx *new_var;
  D_8022A254 |= 2;
  new_var = ctx;
  new_var->pc += 4;
  D_8022A828 = a;
  return 0;
}

s32 func_001BB808(ScriptCtx *ctx)
{
    D_8022A256 |= ((ScriptCommand *)ctx->pc)->id;
    ctx->pc += 4;
    return 0;
}

s32 func_001BB838(ScriptCtx *ctx)
{
    u16 bits = ((ScriptCommand *)ctx->pc)->id;
    ctx->pc += 4;
    D_8022A256 &= ~bits;
    return 0;
}

s32 func_001BB86C(ScriptCtx *ctx)
{
    u8 *pc = ctx->pc;
    func_001BAAF0(*(u8 **)(pc + 4), *(s32 *)(pc + 8), *(u16 *)(pc + 2));
    ctx->pc += 12;
    return 0;
}

s32 func_001BB8B0(ScriptCtx *ctx)
{
    u8 *p = D_8022A234 + ((ScriptCommand *)ctx->pc)->id * 0x38;
    if (p[0] == 0) {
        for (;;) {
        }
    }
    bzero(p, 0x38);
    ctx->pc += 4;
    return 0;
}

s32 func_001BB91C(ScriptCtx *ctx)
{
    *func_001BBFFC(((ScriptCommand *)ctx->pc)->id) = 0;
    ctx->pc += 4;
    return 0;
}

typedef struct {
    u8 type, field_01;
    u16 x, y;
    u16 start_x, start_y;
    u16 end_x, end_y;
    u16 field_0E, field_10;
} ScriptPosition;

s32 func_001BB95C(ScriptCtx *context)
{
    ScriptPosition *position = (ScriptPosition *)func_001BBFB0(context->pc[1]);
    position->type = 1;
    position->x = ((ScriptCommand *)context->pc)->left;
    position->y = ((ScriptCommand *)context->pc)->top;
    position->field_10 = 0;
    position->field_0E = 0;
    position->start_x = position->end_x = position->x;
    position->start_y = position->end_y = position->y;
    func_001BD378((u8 *)position, ((ScriptCommand *)context->pc)->id, 1);
    context->pc += 8;
    return 0;
}

s32 func_001BB9EC(ScriptCtx *context)
{
    ScriptPosition *position = (ScriptPosition *)func_001BBFFC(context->pc[1]);
    if (position->type != 1) {
        for (;;) {
        }
    }
    position->start_x = position->x;
    position->start_y = position->y;
    position->end_x = ((ScriptCommand *)context->pc)->left;
    position->end_y = ((ScriptCommand *)context->pc)->top;
    position->field_0E = ((ScriptCommand *)context->pc)->id;
    position->field_10 = 0;
    context->pc += 8;
    return 0;
}

s32 func_001BBA7C(ScriptCtx *ctx)
{
    u8 *o = func_001BBFFC(((ScriptCommand *)ctx->pc)->slot);
    if (*o != 1) {
        for (;;) {
        }
    }
    func_001BD378(o, ((ScriptCommand *)ctx->pc)->id, 1);
    ctx->pc += 4;
    return 0;
}

s32 func_001BBAE4(ScriptCtx *ctx)
{
    u8 *o = func_001BBFFC(((ScriptCommand *)ctx->pc)->slot);
    if (*o != 1) {
        for (;;) {
        }
    }
    func_001BD430(o, ((ScriptCommand *)ctx->pc)->id);
    ctx->pc += 4;
    return 0;
}

s32 func_001BBB48(ScriptCtx *ctx)
{
    u8 *o = func_001BBFFC(((ScriptCommand *)ctx->pc)->slot);
    if (*o != 1) {
        for (;;) {
        }
    }
    func_001BD378(o, ((ScriptCommand *)ctx->pc)->id, 0);
    ctx->pc += 4;
    return 0;
}

s32 func_001BBBB0(ScriptCtx *ctx)
{
    u8 *o = func_001BBFB0(((ScriptCommand *)ctx->pc)->id);
    o[0] = 2;
    *(u16 *)(o + 2) = *(u16 *)(ctx->pc + 4);
    *(u16 *)(o + 4) = *(u16 *)(ctx->pc + 6);
    *(s16 *)(o + 6) = -20;
    *(s16 *)(o + 8) = -20;
    *(s16 *)(o + 0xA) = 20;
    *(s16 *)(o + 0xC) = 20;
    *(s16 *)(o + 0xE) = -12;
    *(s16 *)(o + 0x10) = -12;
    *(s16 *)(o + 0x12) = 12;
    *(s16 *)(o + 0x14) = 12;
    o[0x16] = 16;
    ctx->pc += 8;
    return 0;
}

s32 func_001BBC44(ScriptCtx *ctx)
{
    u8 *o = func_001BBFFC(((ScriptCommand *)ctx->pc)->slot);
    u8 *p;
    s16 x0;
    s16 x1;
    s16 y0;
    s16 y1;
    if (o[0] != 2) {
        for (;;) {
        }
    }
    o[0x16] = ((ScriptCommand *)ctx->pc)->id;
    p = ctx->pc;
    x0 = *(u16 *)(p + 4);
    x1 = *(u16 *)(p + 6);
    y0 = *(u16 *)(p + 8);
    y1 = *(u16 *)(p + 0xA);
    *(s16 *)(o + 6) = -x0;
    *(s16 *)(o + 8) = -x1;
    *(s16 *)(o + 0xE) = -y0;
    *(s16 *)(o + 0xA) = x0;
    *(s16 *)(o + 0xC) = x1;
    *(s16 *)(o + 0x10) = -y1;
    *(s16 *)(o + 0x12) = y0;
    *(s16 *)(o + 0x14) = y1;
    ctx->pc += 0xC;
    return 0;
}

s32 func_001BBCEC(ScriptCtx *ctx)
{
    u8 *o = func_001BBFFC(((ScriptCommand *)ctx->pc)->slot);
    if (o[0] != 2) {
        for (;;) {
        }
    }
    o[0x16] = ((ScriptCommand *)ctx->pc)->id;
    *(s16 *)(o + 6) = *(u16 *)(ctx->pc + 4);
    *(s16 *)(o + 8) = *(u16 *)(ctx->pc + 6);
    *(s16 *)(o + 0xA) = *(u16 *)(ctx->pc + 8);
    *(s16 *)(o + 0xC) = *(u16 *)(ctx->pc + 0xA);
    *(s16 *)(o + 0xE) = *(u16 *)(ctx->pc + 0xC);
    *(s16 *)(o + 0x10) = *(u16 *)(ctx->pc + 0xE);
    *(s16 *)(o + 0x12) = *(u16 *)(ctx->pc + 0x10);
    *(s16 *)(o + 0x14) = *(u16 *)(ctx->pc + 0x12);
    ctx->pc += 0x14;
    return 0;
}

s32 func_001BBDB0(ScriptCtx *ctx)
{
    *func_001BBFB0(((ScriptCommand *)ctx->pc)->id) = 3;
    ctx->pc += 4;
    return 0;
}

static inline void func_80222CE4_clear(void)
{
    if (D_8022A248 != 0 && D_8022A24C != 0) {
        bzero(D_8022A248, D_8022A24C);
    }
    D_8022A250 = 0;
}

s32 func_001BBDF4(ScriptCtx *ctx)
{
    switch (((ScriptCommand *)ctx->pc)->slot) {
        case 0: {
            s32 v;
            if (D_8022A248 != 0 && D_8022A24C != 0) {
                bzero(D_8022A248, D_8022A24C);
            }
            v = ((s32 *)D_8022A244)[((ScriptCommand *)ctx->pc)->id];
            D_8022A250 = 0;
            D_8022A250 = v;
            break;
        }
        case 1:
            func_80222CE4_clear();
            break;
    }
    ctx->pc += 4;
    return 0;
}

s32 func_001BBECC(ScriptCtx *ctx)
{
    u8 *pc = ctx->pc;
    s32 v = *(s16 *)(pc + 2);
    switch (pc[1]) {
        case 0:
            D_800E9C0A[6] = v;
            break;
        case 1:
            D_800E9C0A[9] = v;
            break;
    }
    ctx->pc += 4;
    return 0;
}

s32 func_001BBF18(ScriptCtx *ctx)
{
    switch (ctx->pc[3]) {
        case 0:
            D_8022A821 = 2;
            break;
        case 1:
            D_8022A821 = 1;
            break;
    }
    ctx->pc += 4;
    return 0;
}

s32 func_001BBF58(ScriptCtx *ctx)
{
    func_001C2714(*(s16 **)(ctx->pc + 4));
    ctx->pc += 8;
    return 0;
}

s32 func_001BBF94(ScriptCtx *context)
{
    context->pc += 8;
    return 0;
}

static TutorialHandler D_80229D34[44] = {
    func_001BB11C, func_001BB130, func_001BB154, func_001BB1C4,
    func_001BB23C, func_001BB2E0, func_001BB330, func_001BB36C,
    func_001BB388, func_001BB3BC, func_001BB3F0, func_001BA87C,
    func_001BB438, func_001BB4AC, func_001BB528, func_001BB578,
    func_001BA9F4, func_001BB5CC, func_001BB674, func_001BB698,
    func_001BB6D4, func_001BB720, func_001BB774, func_001BB79C,
    func_001BB7C4, func_001BB808, func_001BB838, func_001BB86C,
    func_001BB8B0, func_001BB91C, func_001BB95C, func_001BB9EC,
    func_001BBA7C, func_001BBAE4, func_001BBB48, func_001BBBB0,
    func_001BBC44, func_001BBCEC, func_001BBDB0, func_001BBDF4,
    func_001BBECC, func_001BBF18, func_001BBF58, func_001BBF94,
};

/* The two script overlays load at the same address. Their BSS limits
 * and ROM source intervals belong to separate loader records. */
extern s32 D_80230590;
extern u8 D_802305D0[], D_8022F860[];
static OvlDesc s_tutorialOverlays[2] = {
    {
        (u8 *)func_001C3300, D_802305D0, 0x001C3300, 0x001C9050,
        (u8 *)&D_80230590, D_802305D0, (u8 *)func_001C3300,
        (u8 *)&g_tutorial_panel_text, (u8 *)&g_tutorial_panel_text, (u8 *)&D_80230590,
    },
    {
        (u8 *)func_001C9050, D_8022F860, 0x001C9050, 0x001CE070,
        D_8022F860, D_8022F860, (u8 *)func_001C9050,
        (u8 *)D_8022A9E0, (u8 *)D_8022A9E0, D_8022F860,
    },
};
