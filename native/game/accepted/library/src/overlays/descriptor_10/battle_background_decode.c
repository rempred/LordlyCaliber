/*
 * Decode single HU images or multipart backgrounds in 16 by 16 tiles.
 * Use BgSeq20F to schedule tasks, copy framebuffer rows and link
 * the decoded parts of an image bank.
 */
#include "common/task_framebuffer.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 x, y;
    s16 w, h;
} BgTile20F;

typedef struct {
    u8 magic[2];
    u8 type;
    u8 count;
    u16 w, h;
} BgHdr20F;

typedef struct BgPart20F {
    u8 unk0[2];
    u8 type;
    u8 unk3;
    u16 w, h;
    s32 size;
    struct BgPart20F *next;
} BgPart20F;

typedef struct {
    NUScTask task;
    CombatDrawCommand *end;
    CombatDrawCommand *start;
    BgTile20F *tiles;
    u8 *framebuffer;
    u8 *img;
    u8 *source;
    u8 *cursor;
    u8 *out;
    s16 width, height;
    s16 type;
    u8 step;
    u8 free_source;
    u8 omit_header;
    u8 part_index;
    u8 free_file;
    u8 unk83;
    u8 *data[65];
    s32 size;
    u8 unk18C[4];
} BgSeq20F;

static BgSeq20F *D_801D06E0;

extern NUScTask D_800E7D90[];
extern OSMesgQueue D_800E9BA8;
extern OSMesgQueue D_800E8B4C;
extern u64 D_8009ECB0[];
extern u64 D_8009ED80[];
/* The boot image ends where the task microcode begins. */
extern u64 rspbootTextEnd[];
extern u64 D_8009F540[];
extern u64 D_800AC050[];
extern u64 D_800AC140[];
extern volatile u32 D_800E79A4;
extern u8 D_801CFCE8[];
extern u64 D_800A5110[];
extern u64 D_800A69D0[];
extern u64 D_800AD590[];
extern u64 D_800AD920[];
extern u64 D_800E8710[];
extern u64 D_800C7970[];
extern u64 D_800C6D70[];
extern u32 D_800A9E70;
extern u8 D_801CFCD0[];
extern u8 D_800E7A0C;
extern void *D_800C4BB8;
extern u16 *D_800A8204[3];

unsigned int cpu_set_int_mask(unsigned int mask);
void os_writeback_dcache_all(void);
extern void osWritebackDCacheAll(void);
void func_00019e10(void);
void *resource_alloc(unsigned int);
void *resource_alloc_mode1_wrapper(u32 size);
void *resource_free(void *ptr);
void bzero(void *destination, int bytes);
void func_0001b650(void *src, void *dst);
void func_0001b3a0(void (*func)(NUScTask *));

static void func_00210970(s8 mode, void *data, signed short width, signed short height)
{
    int blocks = (width / 16) * (height / 16);
    NUScTask *task = &D_801D06E0->task;
    unsigned int mask;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801CFCE8;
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
    task->list.data_ptr = data;
    task->list.data_size = blocks;
    task->list.yield_data_ptr = 0;
    task->list.yield_data_size = mode;
    task->framebuffer = D_801D06E0->framebuffer;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    os_writeback_dcache_all();
    D_801D06E0->step++;
    osSendMesg(&D_800E8B4C, D_801D06E0, 1);
}

void func_00210AE8(void *data_ptr, u32 data_size, s32 unused, u32 flags) {
    NUScTask *task = &D_801D06E0->task;
    u32 mask;
    task->framebuffer = D_801D06E0->framebuffer;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801CFCE8;
    task->list.type = 1;
    task->list.ucode_boot = D_8009ECB0;
    task->list.ucode_boot_size = (s32)D_8009ED80 - (s32)D_8009ECB0;
    task->list.ucode = D_800A5110;
    task->list.ucode_size = (s32)D_800A69D0 - (s32)D_800A5110;
    task->list.data_ptr = data_ptr;
    task->flags = flags;
    task->list.flags = 0;
    task->list.ucode_data = D_800AD590;
    task->list.ucode_data_size = (s32)D_800AD920 - (s32)D_800AD590;
    task->list.dram_stack = D_800E8710;
    task->list.dram_stack_size = 0x400;
    task->list.output_buff = D_800C7970;
    task->list.data_size = data_size;
    task->list.output_buff_size = (u64 *)(D_800A9E70 + (u32)D_800C7970);
    task->list.yield_data_ptr = D_800C6D70;
    task->list.yield_data_size = 0xC00;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_801D06E0, 1);
}

#define BG_DRAW_PAIR(cursor, word0, word1) { \
    CombatDrawCommand *command = (cursor)++; \
    command->first = (word0); \
    command->second = (word1); \
}

static void func_00210C30(CombatDrawCommand **gp) {
    CombatDrawCommand *g = *gp;
    u8 *img;
    u8 i;
    u8 j;
    BG_DRAW_PAIR(g, 0xDB060000, 0);
    BG_DRAW_PAIR(g, 0xE7000000, 0);
    BG_DRAW_PAIR(g, 0xE3000A01, 0);
    BG_DRAW_PAIR(g, 0xE3000800, 0);
    BG_DRAW_PAIR(g, 0xFF10013F, (u32)D_801D06E0->framebuffer);
    BG_DRAW_PAIR(g, 0xED000000, 0x005003C0);
    BG_DRAW_PAIR(g, 0xE3000C00, 0);
    BG_DRAW_PAIR(g, 0xE3000F00, 0);
    BG_DRAW_PAIR(g, 0xE3001001, 0);
    BG_DRAW_PAIR(g, 0xE3000D01, 0);
    BG_DRAW_PAIR(g, 0xE3001402, 0);
    BG_DRAW_PAIR(g, 0xEC15FD5D, 0x3B78E42A);
    BG_DRAW_PAIR(g, 0xE3001201, 0);
    BG_DRAW_PAIR(g, 0xFC17FE2F, 0x77FCF87C);
    BG_DRAW_PAIR(g, 0xE3001700, 0);
    BG_DRAW_PAIR(g, 0xE200001C, 0x0F0A4000);
    BG_DRAW_PAIR(g, 0xE2001E01, 0);
    BG_DRAW_PAIR(g, 0xE3001801, 0xC0);
    img = D_801D06E0->img;
    for (i = 0; i < D_801D06E0->height / 16; i++) {
        for (j = 0; j < D_801D06E0->width / 16; j++) {
            BG_DRAW_PAIR(g, 0xFD30000F, (u32)img);
            BG_DRAW_PAIR(g, 0xF5300400, 0x07080200);
            BG_DRAW_PAIR(g, 0xE6000000, 0);
            BG_DRAW_PAIR(g, 0xF4000000, 0x0703C03C);
            BG_DRAW_PAIR(g, 0xDC070002, (u32)&D_801D06E0->tiles[i * (D_801D06E0->width / 16) + j]);
            BG_DRAW_PAIR(g, 0xDA000000, (u32)D_801CFCD0);
            img += 0x300;
        }
    }
    *gp = g;
}

void func_00211028(NUScTask *task) {
    if (D_801D06E0->step == 1) {
        D_801D06E0->step++;
    }
    if (D_801D06E0->step == 4) {
        D_801D06E0->step++;
    }
}

static void func_00211074(u8 last) {
    NUScTask *task;
    CombatDrawCommand *gp;
    CombatDrawCommand *start;
    CombatDrawCommand *end;
    u32 mask;
    if (!last) {
        gp = D_801D06E0->start;
        func_00210C30(&gp);
        BG_DRAW_PAIR(gp, 0xE9000000, 0);
        BG_DRAW_PAIR(gp, 0xDF000000, 0);
        D_801D06E0->step++;
        D_801D06E0->end = gp;
        return;
    }
    D_801D06E0->step++;
    task = &D_801D06E0->task;
    end = D_801D06E0->end;
    start = D_801D06E0->start;
    task->framebuffer = D_801D06E0->framebuffer;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801CFCE8;
    task->flags = 0;
    task->list.type = 1;
    task->list.ucode_boot = D_8009ECB0;
    task->list.ucode_boot_size = (s32)D_8009ED80 - (s32)D_8009ECB0;
    task->list.ucode = D_800A5110;
    task->list.ucode_size = (s32)D_800A69D0 - (s32)D_800A5110;
    task->list.flags = 0;
    task->list.ucode_data = D_800AD590;
    task->list.ucode_data_size = (s32)D_800AD920 - (s32)D_800AD590;
    task->list.dram_stack = D_800E8710;
    task->list.dram_stack_size = 0x400;
    task->list.output_buff = D_800C7970;
    task->list.output_buff_size = (u64 *)(D_800A9E70 + (u32)D_800C7970);
    task->list.data_ptr = (u64 *)start;
    task->list.data_size = (end - start) * sizeof(CombatDrawCommand);
    task->list.yield_data_ptr = D_800C6D70;
    task->list.yield_data_size = 0xC00;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_801D06E0, 1);
}

#undef BG_DRAW_PAIR

static void func_00211258(void) {
    u8 *src;
    s32 row;
    s16 y;
    func_00019e10();
    if (D_801D06E0->step == 0) {
        if (D_801D06E0->omit_header == 0) {
            D_801D06E0->cursor = D_801D06E0->out + 8;
        } else {
            D_801D06E0->cursor = D_801D06E0->out;
        }
        func_00210970((s8)D_801D06E0->type, D_801D06E0->img, D_801D06E0->width, D_801D06E0->height);
        while (D_801D06E0->step != 2) {
            func_00019e10();
        }
        func_00019e10();
        func_00211074(0);
    } else if (D_801D06E0->step == 3) {
        func_00211074(1);
        while (D_801D06E0->step != 5) {
            func_00019e10();
        }
        src = D_801D06E0->framebuffer;
        row = D_801D06E0->width * 2;
        for (y = 0; y < D_801D06E0->height; y++) {
            memcpy_aligned(D_801D06E0->cursor, src, D_801D06E0->width * 2);
            D_801D06E0->cursor += row;
            src += 0x280;
        }
        if (D_801D06E0->omit_header == 0) {
            D_801D06E0->out[0] = '6';
            D_801D06E0->out[1] = '4';
            D_801D06E0->out[2] = 0;
            D_801D06E0->out[3] = 2;
            ((BgHdr20F *)D_801D06E0->out)->w = D_801D06E0->width;
            ((BgHdr20F *)D_801D06E0->out)->h = D_801D06E0->height;
        }
        D_801D06E0->step++;
    }
}

static inline void BgFramePair(u8 *frame_pair) {
    func_00019e10();
    frame_pair[0] = 0;
    frame_pair[1] = 1;
    if (D_800E7A0C == 1) {
        if (D_800C4BB8 == D_800A8204[0]) {
            frame_pair[0] = 1;
            frame_pair[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[1]) {
            frame_pair[0] = 0;
            frame_pair[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[2]) {
            frame_pair[0] = 0;
            frame_pair[1] = 1;
        }
    }
}

void func_00211458(u8 *frame_pair) {
    BgFramePair(frame_pair);
}

static s32 func_002114F4(s32 type, u16 w, u16 h, u8 *data, u8 free_source, u8 omit_header) {
    u8 frame_pair[2];
    s16 tile_count;
    s16 k;
    s16 i;
    s16 j;
    if (D_801D06E0 == 0) {
        D_801D06E0 = resource_alloc(sizeof(BgSeq20F));
        bzero(D_801D06E0, sizeof(BgSeq20F));
        D_801D06E0->part_index = 0;
    } else if (D_801D06E0->part_index == 0) {
        return -1;
    }
    tile_count = (w >> 4) * (h >> 4);
    if (omit_header == 0) {
        D_801D06E0->out = resource_alloc_mode1_wrapper(w * h * 2 + 8);
    } else {
        D_801D06E0->out = resource_alloc(w * h * 2);
    }
    BgFramePair(frame_pair);
    D_801D06E0->framebuffer = (u8 *)D_800A8204[frame_pair[0]];
    D_801D06E0->tiles = resource_alloc(tile_count * sizeof(BgTile20F));
    D_801D06E0->start = (CombatDrawCommand *)D_800A8204[frame_pair[1]];
    D_801D06E0->omit_header = omit_header;
    D_801D06E0->img = resource_alloc(tile_count * 0x300);
    D_801D06E0->width = w;
    D_801D06E0->height = h;
    D_801D06E0->step = 0;
    D_801D06E0->type = type;
    D_801D06E0->source = data;
    D_801D06E0->free_source = free_source;
    k = 0;
    for (i = 0; i < (h >> 4); i++) {
        for (j = 0; j < (w >> 4); j++) {
            D_801D06E0->tiles[k].x = j * 64;
            D_801D06E0->tiles[k].y = i * 64;
            D_801D06E0->tiles[k].w = 0x400;
            D_801D06E0->tiles[k].h = 0x400;
            k++;
        }
    }
    func_0001b650(D_801D06E0->source, D_801D06E0->img);
    if (D_801D06E0->free_source == 1) {
        resource_free(D_801D06E0->source - 8);
    }
    func_0001b3a0(func_00211028);
    return 0;
}

static s32 func_0021181C(void) {
    BgHdr20F hdr;
    BgPart20F parts[64];
    BgSeq20F *s;
    BgHdr20F *file;
    u8 count;
    u8 i;
    s32 bytes;
    s32 sz;
    BgPart20F *blk;
    BgPart20F *last;
    u8 *ret;
    last = 0;
    ret = 0;
    while (D_801D06E0->step != 6) {
        func_00019e10();
        func_00211258();
    }
    func_0001b3a0(0);
    func_00019e10();
    resource_free(D_801D06E0->img);
    resource_free(D_801D06E0->tiles);
    file = (BgHdr20F *)D_801D06E0->out;
    if (D_801D06E0->part_index == 0) {
        s = D_801D06E0;
        D_801D06E0 = 0;
        resource_free(s);
        return (s32)file;
    }
    /* Keep the base first in the indexed store for KMC. */
    *(u8 **)((s32)D_801D06E0 + (D_801D06E0->part_index << 2) + 0x84) = (u8 *)file;
    D_801D06E0->part_index++;
    D_801D06E0->step++;
    file = (BgHdr20F *)D_801D06E0->data[0];
    count = file->count;
    if (count < D_801D06E0->part_index) {
        u8 *q;
        memcpy_aligned(&hdr, file, 8);
        q = (u8 *)(file + 1);
        for (i = 0; i < count; i++) {
            last = (BgPart20F *)q;
            memcpy_aligned(&parts[i], q, 16);
            q = (u8 *)last + (last->size + 16);
        }
        if (D_801D06E0->free_file == 1) {
            resource_free(D_801D06E0->data[0]);
        }
        sz = 8;
        hdr.type = 1;
        for (i = 0; i < count; i++) {
            bytes = parts[i].w * parts[i].h * 2;
            blk = resource_alloc_mode1_wrapper((sz += 0x10) + bytes);
            if (i == 0) {
                memcpy_aligned(blk, &hdr, 8);
                ret = (u8 *)blk;
                blk = (BgPart20F *)(ret + 8);
                last = blk;
            } else {
                last->next = blk;
                last = blk;
            }
            parts[i].size = bytes;
            memcpy_aligned(blk, &parts[i], 16);
            memcpy_aligned(blk + 1, *(u8 **)((i * 4) + (s32)D_801D06E0 + 0x88), bytes);
            resource_free(*(u8 **)((i * 4) + (s32)D_801D06E0 + 0x88));
            sz = 0;
        }
        last->next = 0;
        resource_free(D_801D06E0);
        D_801D06E0 = 0;
        return (s32)ret;
    }
    D_801D06E0->size = 8;
    ret = (u8 *)(file + 1);
    count = file->count;
    for (i = 0; i < count; i++) {
        s32 type;
        s32 w;
        s32 h;
        last = (BgPart20F *)ret;
        ret += 0x10;
        type = ((BgHdr20F *)ret)->type;
        w = ((BgHdr20F *)ret)->w;
        h = ((BgHdr20F *)ret)->h;
        D_801D06E0->size += last->w * last->h * 2 + 0x10;
        ret += 8;
        if (D_801D06E0->part_index == i + 1) {
            func_002114F4((s8)type, w, h, ret, 0, 1);
            return 0;
        }
        ret += last->size - 8;
    }
    return 0;
}

s32 func_00211B94(u8 *data, u8 free_source, u8 omit_header) {
    BgHdr20F *header = (BgHdr20F *)data;
    u8 *p = data;
    s8 type = (s8)header->type;
    u16 w = header->w;
    u16 h = header->h;
    BgHdr20F *image;
    BgPart20F *part;
    func_00019e10();
    p += 8;
    if (*(u16 *)data == 0x4855) {
        func_002114F4(type, w, h, p, free_source, omit_header);
        return 0;
    } else {
        D_801D06E0 = resource_alloc(sizeof(BgSeq20F));
        bzero(D_801D06E0, sizeof(BgSeq20F));
        D_801D06E0->step = 0;
        D_801D06E0->data[0] = data;
        D_801D06E0->part_index = 1;
        D_801D06E0->size = 0;
        D_801D06E0->free_file = free_source;
        D_801D06E0->size = 8;
        part = (BgPart20F *)p;
        p += 0x10;
        D_801D06E0->size = part->w * part->h * 2 + 0x18;
        image = (BgHdr20F *)p;
        p += 8;
        func_002114F4((s8)image->type, image->w, image->h, p, 0, 1);
        return 1;
    }
}

void func_00211CE8(void) {
    do {
        func_00019e10();
    } while (!func_0021181C());
}

const double D_801CFE00 = 1.1;
const double D_801CFE08 = 1.1;
const double D_801CFE10 = 1.1;
