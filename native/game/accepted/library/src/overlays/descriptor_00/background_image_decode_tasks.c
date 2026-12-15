/*
 * Decode background images through queued tasks and framebuffer tiles.
 * func_00069328 starts the request. func_0006947c collects the image
 * after the final tile pass and any multipart assembly.
 */
#include "common/os_message_queue.h"
#include "common/task_framebuffer.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"
#include "game/ovl00_image.h"
#include "game/ovl00_image_layout.h"

typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} BgTile680;

typedef struct BgPart680 {
    u8 unk0[2];
    u8 type;
    u8 unk3;
    u16 w;
    u16 h;
    s32 size;
    struct BgPart680 *next;
} BgPart680;

typedef struct {
    NUScTask task;
    CombatDrawCommand *end;
    CombatDrawCommand *start;
    BgTile680 *tiles;
    u8 *framebuffer;
    u8 *img;
    u8 *source;
    u8 *cursor;
    u8 *out;
    s16 width, height;
    s16 type;
    u8 step, release_source, mode, part_index, own, unk83;
    u8 *data[65];
    s32 size;
} BgSeq680;

#define BG_STATE ((BgSeq680 *)D_8019A660)

extern u8 *D_8019A660;
extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8;
extern OSMesgQueue D_800E8B4C;
extern u8 D_8019A388[];
extern volatile u32 D_800E79A4;
extern u64 D_8009ECB0[];
extern u64 rspbootTextEnd[];
extern u64 D_8009ED80[];
extern u64 D_8009F540[];
extern u64 D_800AC050[];
extern u64 D_800AC140[];
extern u64 D_800A5110[];
extern u64 D_800A69D0[];
extern u64 D_800AD590[];
extern u64 D_800AD920[];
extern u64 D_800E8710[];
extern u64 D_800C7970[];
extern u64 D_800C6D70[];
extern u32 D_800A9E70;
extern const u8 D_8019A370[];
extern u8 D_800E7A0C;
extern void *D_800C4BB8;
extern void *D_800A8204[3];

void osWritebackDCacheAll(void);
u32 cpu_set_int_mask(u32 mask);
void func_00019e10(void);
void *resource_alloc(unsigned int size);
extern void *resource_alloc_mode1_wrapper(unsigned int);
void *resource_free(void *ptr);
void bzero(void *p, s32 n);
void func_0001b650(void *src, void *dst);
void func_0001b3a0(void (*func)(NUScTask *));

void func_000680f0(s8 mode, s32 data, s16 width, s16 height)
{
    NUScTask *task;
    s32 tile_count = (width / 16) * (height / 16);
    u32 mask;

    for (;;) {
        if (D_800E79A4 != 0) {
            continue;
        }
        task = (NUScTask *)D_8019A660;
        task->framebuffer = BG_STATE->framebuffer;
        task->state = 1;
        task->next = D_800E7D90;
        task->msgQ = &D_800E9BA8;
        task->msg = D_8019A388;
        task->flags = 2;
        task->list.type = 4;
        task->list.flags = 0;
        task->list.ucode_boot = D_8009ECB0;
        task->list.ucode_boot_size = (u32)rspbootTextEnd - (u32)D_8009ECB0;
        task->list.ucode = D_8009ED80;
        task->list.ucode_size = (u32)D_8009F540 - (u32)D_8009ED80;
        task->list.ucode_data = D_800AC050;
        task->list.ucode_data_size = (u32)D_800AC140 - (u32)D_800AC050;
        task->list.dram_stack = 0;
        task->list.dram_stack_size = 0;
        task->list.output_buff = 0;
        task->list.output_buff_size = 0;
        task->list.data_ptr = (u64 *)data;
        task->list.data_size = tile_count;
        task->list.yield_data_ptr = 0;
        task->list.yield_data_size = mode;
        osWritebackDCacheAll();
        mask = cpu_set_int_mask(1);
        D_800E79A4++;
        cpu_set_int_mask(mask);
        BG_STATE->step++;
        osSendMesg(&D_800E8B4C, D_8019A660, 1);
        break;
    }
}

void func_00068268(void *data_ptr, u32 data_size, s32 unused, u32 flags) {
    NUScTask *t = (NUScTask *)D_8019A660;
    u32 mask;
    t->framebuffer = ((BgSeq680 *)t)->framebuffer;
    t->state = 1;
    t->next = D_800E7D90;
    t->msgQ = &D_800E9BA8;
    t->msg = D_8019A388;
    t->list.type = 1;
    t->list.ucode_boot = D_8009ECB0;
    t->list.ucode_boot_size = (s32)D_8009ED80 - (s32)D_8009ECB0;
    t->list.ucode = D_800A5110;
    t->list.ucode_size = (s32)D_800A69D0 - (s32)D_800A5110;
    t->list.data_ptr = data_ptr;
    t->flags = flags;
    t->list.flags = 0;
    t->list.ucode_data = D_800AD590;
    t->list.ucode_data_size = (s32)D_800AD920 - (s32)D_800AD590;
    t->list.dram_stack = D_800E8710;
    t->list.dram_stack_size = 0x400;
    t->list.output_buff = D_800C7970;
    t->list.data_size = data_size;
    t->list.output_buff_size = (u64 *)(D_800A9E70 + (u32)D_800C7970);
    t->list.yield_data_ptr = D_800C6D70;
    t->list.yield_data_size = 0xC00;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_8019A660, 1);
}

static void func_000683b0(CombatDrawCommand **gp) {
    CombatDrawCommand *g = *gp;
    u8 *img;
    u8 i;
    u8 j;
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE7000000;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xDB060000;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE7000000;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3000A01;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3000800;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xFF10013F;
        _g->second = (u32)BG_STATE->framebuffer;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xED000000;
        _g->second = 0x005003C0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3000C00;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3000F00;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3001001;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3000D01;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3001402;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xEC15FD5D;
        _g->second = 0x3B78E42A;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3001201;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xFC17FE2F;
        _g->second = 0x77FCF87C;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3001700;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE200001C;
        _g->second = 0x0F0A4000;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE2001E01;
        _g->second = 0;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xE3001801;
        _g->second = 0xC0;
    }
    img = BG_STATE->img;
    for (i = 0; i < BG_STATE->height / 16; i++) {
        for (j = 0; j < BG_STATE->width / 16; j++) {
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xFD30000F;
                _g->second = (u32)img;
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xF5300400;
                _g->second = 0x07080200;
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xE6000000;
                _g->second = 0;
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xF4000000;
                _g->second = 0x0703C03C;
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xDC070002;
                _g->second = (u32)&BG_STATE->tiles[i * (BG_STATE->width / 16) + j];
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xDA000000;
                _g->second = (u32)D_8019A370;
            }
            img += 0x300;
        }
    }
    *gp = g;
}

void func_000687bc(struct NUScTask_s *task)
{
    (void)task;
    if (BG_STATE->step == 1) {
        BG_STATE->step++;
    }
    if (BG_STATE->step == 4) {
        BG_STATE->step++;
    }
}

static void func_00068808(u8 last) {
    NUScTask *t;
    CombatDrawCommand *gp;
    CombatDrawCommand *start;
    CombatDrawCommand *end;
    u32 mask;
    if (!last) {
        gp = BG_STATE->start;
        func_000683b0(&gp);
        {
            CombatDrawCommand *_g = gp++;
            _g->first = 0xE9000000;
            _g->second = 0;
        }
        {
            CombatDrawCommand *_g = gp++;
            _g->first = 0xDF000000;
            _g->second = 0;
        }
        BG_STATE->step++;
        BG_STATE->end = gp;
        return;
    }
    BG_STATE->step++;
    t = (NUScTask *)D_8019A660;
    end = ((BgSeq680 *)t)->end;
    start = ((BgSeq680 *)t)->start;
    t->framebuffer = ((BgSeq680 *)t)->framebuffer;
    t->state = 1;
    t->next = D_800E7D90;
    t->msgQ = &D_800E9BA8;
    t->msg = D_8019A388;
    t->flags = 0;
    t->list.type = 1;
    t->list.ucode_boot = D_8009ECB0;
    t->list.ucode_boot_size = (s32)D_8009ED80 - (s32)D_8009ECB0;
    t->list.ucode = D_800A5110;
    t->list.ucode_size = (s32)D_800A69D0 - (s32)D_800A5110;
    t->list.flags = 0;
    t->list.ucode_data = D_800AD590;
    t->list.ucode_data_size = (s32)D_800AD920 - (s32)D_800AD590;
    t->list.dram_stack = D_800E8710;
    t->list.dram_stack_size = 0x400;
    t->list.output_buff = D_800C7970;
    t->list.output_buff_size = (u64 *)(D_800A9E70 + (u32)D_800C7970);
    t->list.data_ptr = (u64 *)start;
    t->list.data_size = (end - start) * sizeof(CombatDrawCommand);
    t->list.yield_data_ptr = D_800C6D70;
    t->list.yield_data_size = 0xC00;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_8019A660, 1);
}

static void func_000689ec(void) {
    u8 *src;
    s32 row;
    s16 y;
    func_00019e10();
    if (BG_STATE->step == 0) {
        if (BG_STATE->mode == 0) {
            BG_STATE->cursor = BG_STATE->out + 8;
        } else {
            BG_STATE->cursor = BG_STATE->out;
        }
        func_000680f0((s8)BG_STATE->type, (s32)BG_STATE->img,
                                 BG_STATE->width, BG_STATE->height);
        while (BG_STATE->step != 2) {
            func_00019e10();
        }
        func_00019e10();
        func_00068808(0);
    } else if (BG_STATE->step == 3) {
        func_00068808(1);
        while (BG_STATE->step != 5) {
            func_00019e10();
        }
        src = BG_STATE->framebuffer;
        row = BG_STATE->width * 2;
        for (y = 0; y < BG_STATE->height; y++) {
            memcpy_aligned(BG_STATE->cursor, src,
                          BG_STATE->width * 2);
            BG_STATE->cursor += row;
            src += 0x280;
        }
        if (BG_STATE->mode == 0) {
            BG_STATE->out[0] = '6';
            BG_STATE->out[1] = '4';
            BG_STATE->out[2] = 0;
            BG_STATE->out[3] = 2;
            ((ImageHeader *)BG_STATE->out)->width = BG_STATE->width;
            ((ImageHeader *)BG_STATE->out)->height = BG_STATE->height;
        }
        BG_STATE->step++;
    }
}

inline void func_00068bec(u8 *buffers) {
    func_00019e10();
    buffers[0] = 0;
    buffers[1] = 1;
    if (D_800E7A0C == 1) {
        if (D_800C4BB8 == D_800A8204[0]) {
            buffers[0] = 1;
            buffers[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[1]) {
            buffers[0] = 0;
            buffers[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[2]) {
            buffers[0] = 0;
            buffers[1] = 1;
        }
    }
}

static s32 func_00068c88(s32 type, u16 w, u16 h, u8 *data, u8 release_source, u8 mode) {
    u8 buffers[2];
    s16 tile_count;
    s16 tile_index;
    s16 i;
    s16 j;
    if (D_8019A660 == 0) {
        D_8019A660 = resource_alloc(0x190);
        bzero(D_8019A660, 0x190);
        BG_STATE->part_index = 0;
    } else if (BG_STATE->part_index == 0) {
        return -1;
    }
    tile_count = (w >> 4) * (h >> 4);
    if (mode == 0) {
        BG_STATE->out = resource_alloc_mode1_wrapper(w * h * 2 + 8);
    } else {
        BG_STATE->out = resource_alloc(w * h * 2);
    }
    func_00068bec(buffers);
    BG_STATE->framebuffer = D_800A8204[buffers[0]];
    BG_STATE->tiles = resource_alloc(tile_count * 8);
    BG_STATE->start = D_800A8204[buffers[1]];
    BG_STATE->mode = mode;
    BG_STATE->img = resource_alloc(tile_count * 0x300);
    BG_STATE->width = w;
    BG_STATE->height = h;
    BG_STATE->step = 0;
    BG_STATE->type = type;
    BG_STATE->source = data;
    BG_STATE->release_source = release_source;
    tile_index = 0;
    for (i = 0; i < (h >> 4); i++) {
        for (j = 0; j < (w >> 4); j++) {
            BG_STATE->tiles[tile_index].x = j * 64;
            BG_STATE->tiles[tile_index].y = i * 64;
            BG_STATE->tiles[tile_index].w = 0x400;
            BG_STATE->tiles[tile_index].h = 0x400;
            tile_index++;
        }
    }
    func_0001b650(BG_STATE->source, BG_STATE->img);
    if (BG_STATE->release_source == 1) {
        resource_free(BG_STATE->source - 8);
    }
    func_0001b3a0(func_000687bc);
    return 0;
}

s32 func_00068fb0(void) {
    ImageHeader hdr;
    BgPart680 parts[64];
    BgSeq680 *s;
    ImageHeader *file;
    u8 count;
    u8 i;
    s32 bytes;
    s32 sz;
    BgPart680 *blk;
    BgPart680 *last;
    u8 *ret;
    last = 0;
    ret = 0;
    while (BG_STATE->step != 6) {
        func_00019e10();
        func_000689ec();
    }
    func_0001b3a0(0);
    func_00019e10();
    resource_free(BG_STATE->img);
    resource_free(BG_STATE->tiles);
    file = (ImageHeader *)BG_STATE->out;
    if (BG_STATE->part_index == 0) {
        s = BG_STATE;
        D_8019A660 = 0;
        resource_free(s);
        return (s32)file;
    }
    *(u8 **)((s32)BG_STATE + (BG_STATE->part_index << 2) + 0x84) = (u8 *)file;
    BG_STATE->part_index++;
    BG_STATE->step++;
    file = (ImageHeader *)BG_STATE->data[0];
    count = file->count;
    if (count < BG_STATE->part_index) {
        u8 *q;
        memcpy_aligned(&hdr, file, 8);
        q = (u8 *)(file + 1);
        for (i = 0; i < count; i++) {
            last = (BgPart680 *)q;
            memcpy_aligned(&parts[i], q, 16);
            q = (u8 *)last + (last->size + 16);
        }
        if (BG_STATE->own == 1) {
            resource_free(BG_STATE->data[0]);
        }
        sz = 8;
        hdr.format = 1;
        for (i = 0; i < count; i++) {
            bytes = parts[i].w * parts[i].h * 2;
            blk = resource_alloc_mode1_wrapper((sz += 0x10) + bytes);
            if (i == 0) {
                memcpy_aligned(blk, &hdr, 8);
                ret = (u8 *)blk;
                blk = (BgPart680 *)(ret + 8);
                last = blk;
            } else {
                last->next = blk;
                last = blk;
            }
            parts[i].size = bytes;
            memcpy_aligned(blk, &parts[i], 16);
            memcpy_aligned(blk + 1, *(u8 **)(i * 4 + (s32)&BG_STATE->data[1]), bytes);
            resource_free(*(u8 **)(i * 4 + (s32)&BG_STATE->data[1]));
            sz = 0;
        }
        last->next = 0;
        resource_free(D_8019A660);
        D_8019A660 = 0;
        return (s32)ret;
    }
    BG_STATE->size = 8;
    ret = (u8 *)(file + 1);
    count = file->count;
    for (i = 0; i < count; i++) {
        s32 type;
        s32 w;
        s32 h;
        last = (BgPart680 *)ret;
        ret += 0x10;
        type = ((ImageHeader *)ret)->format;
        w = ((ImageHeader *)ret)->width;
        h = ((ImageHeader *)ret)->height;
        BG_STATE->size += last->w * last->h * 2 + 0x10;
        ret += 8;
        if (BG_STATE->part_index == i + 1) {
            func_00068c88((s8)type, w, h, ret, 0, 1);
            return 0;
        }
        ret += last->size - 8;
    }
    return 0;
}

s32 func_00069328(u8 *data, u8 owned, u8 mode) {
    u8 *p = data;
    s8 type = p[2];
    u16 w = *(u16 *)(p + 4);
    u16 h = *(u16 *)(p + 6);
    u8 *q;
    u8 *r;
    func_00019e10();
    p += 8;
    if (*(u16 *)data == 0x4855) {
        func_00068c88(type, w, h, p, owned, mode);
        return 0;
    } else {
        D_8019A660 = resource_alloc(0x190);
        bzero(D_8019A660, 0x190);
        BG_STATE->step = 0;
        BG_STATE->data[0] = data;
        BG_STATE->part_index = 1;
        BG_STATE->size = 0;
        BG_STATE->own = owned;
        BG_STATE->size = 8;
        r = p;
        p += 0x10;
        BG_STATE->size = *(u16 *)(r + 4) * *(u16 *)(r + 6) * 2 + 0x18;
        q = p;
        p += 8;
        func_00068c88((s8)q[2], *(u16 *)(q + 4), *(u16 *)(q + 6), p, 0, 1);
        return 1;
    }
}

void *func_0006947c(void)
{
    int result;
    do {
        func_00019e10();
        result = func_00068fb0();
    } while (result == 0);
    return (void *)result;
}
