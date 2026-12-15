/*
 * Background conversion for the cutscene slide renderer. HU supplies a single image.
 * The B5 path decodes its parts in sequence and returns a linked image bank. Both paths
 * share one active BgSeq1ED at D_801BA6D0.
 *
 * Start one job at a time and collect it with cutscene_background_finish_decode. The
 * working grid covers complete 16 by 16 tiles. For replacement art, keep each decoded
 * image within the 320 by 240 draw region and use dimensions divisible by 16. The copy
 * reads a fixed 320 pixel pitch.
 *
 * For B5, keep the inner image dimensions consistent with the part dimensions. The
 * former size the temporary output and the latter determine the final copy length. The
 * first part is required and the staging arrays fit 64 parts.
 */

#include "common/os_message_queue.h"
#include "common/task_framebuffer.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"

/* === Decode state and scheduler inputs === */

typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} BgTile1ED;

typedef struct {
    u8 unk0[2];
    u8 type;
    u8 count;
    u16 w;
    u16 h;
} BgHdr1ED;

typedef struct BgPart1ED {
    u8 unk0[2];
    u8 type;
    u8 unk3;
    u16 w;
    u16 h;
    s32 size;
    struct BgPart1ED *next;
} BgPart1ED;

/*
 * The scheduler task comes first so a task pointer also addresses the job. Steps 1 and
 * 4 wait for callbacks. Step 6 has a complete output buffer.
 */
typedef struct {
    NUScTask task;
    CombatDrawCommand *end, *start;
    BgTile1ED *tiles;
    u8 *framebuffer;
    void *img;
    u8 *source, *cursor, *out;
    s16 w, h, type;
    u8 step, field_7F, field_80;
    /* Zero identifies a single image. A multipart job numbers its outputs from 1. */
    u8 n;
    u8 own;
    u8 unk83;
    /* data[0] retains the original bank while data[1] through data[64] hold pixels. */
    u8 *data[65];
    s32 size;
} BgSeq1ED;

static BgSeq1ED *D_801BA6D0;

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
extern u8 D_801B9998[];
extern u64 D_800A5110[];
extern u64 D_800A69D0[];
extern u64 D_800AD590[];
extern u64 D_800AD920[];
extern u64 D_800E8710[];
extern u64 D_800C7970[];
extern u64 D_800C6D70[];
extern u32 D_800A9E70;
extern u8 D_801B9980[];
extern u8 D_800E7A0C;
extern void *D_800C4BB8;
extern void *D_800A8204[3];

unsigned int cpu_set_int_mask(unsigned int mask);
void os_writeback_dcache_all(void);
extern void osWritebackDCacheAll(void);
void func_00019e10(void);
void *resource_alloc(u32 size);
void *resource_alloc_mode1_wrapper(u32 size);
void *resource_free(void *allocation);
void bzero(void *destination, s32 bytes);
void func_0001b650(void *src, void *dst);
void func_0001b3a0(NUScTaskCallback callback);

/* === Block and draw submissions === */

/*
 * Queue the type 4 task for a prepared block buffer. The task receives a block count in
 * data_size and the input mode in yield_data_size.
 */
static void func_001ED1D0(s8 mode, void *data, signed short width, signed short height)
{
    int blocks = (width / 16) * (height / 16);
    NUScTask *task = &D_801BA6D0->task;
    unsigned int mask;
    task->state = 1;
    task->next = D_800E7D90;
    task->msgQ = &D_800E9BA8;
    task->msg = D_801B9998;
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
    task->framebuffer = ((BgSeq1ED *)task)->framebuffer;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    os_writeback_dcache_all();
    /* Publish step 1 before the scheduler can report completion. */
    D_801BA6D0->step++;
    osSendMesg(&D_800E8B4C, D_801BA6D0, 1);
}

/*
 * Submit a caller supplied type 1 list with its byte count and flags. The conversion
 * driver below builds its own submission and advances the step there.
 */
void cutscene_background_submit_draw_task(void *data_ptr, u32 data_size, s32 unused, u32 flags) {
    NUScTask *t = &D_801BA6D0->task;
    u32 mask;
    t->framebuffer = ((BgSeq1ED *)t)->framebuffer;
    t->state = 1;
    t->next = D_800E7D90;
    t->msgQ = &D_800E9BA8;
    t->msg = D_801B9998;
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
    osSendMesg(&D_800E8B4C, D_801BA6D0, 1);
}

/* Append one draw per complete tile in row order and return the updated list cursor. */
static void func_001ED490(CombatDrawCommand **gp) {
    CombatDrawCommand *g = *gp;
    u8 *img;
    u8 i;
    u8 j;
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
        /* The low 12 bits encode a target width of 320 minus one. */
        _g->first = 0xFF10013F;
        _g->second = (u32)D_801BA6D0->framebuffer;
    }
    {
        CombatDrawCommand *_g = g++;
        _g->first = 0xED000000;
        /* Quarter pixel bounds 0x500 by 0x3C0 cover 320 by 240 pixels. */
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
    img = D_801BA6D0->img;
    for (i = 0; i < D_801BA6D0->h / 16; i++) {
        for (j = 0; j < D_801BA6D0->w / 16; j++) {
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
                /* Each tile descriptor occupies one eight byte command slot. */
                _g->second = (u32)&((CombatDrawCommand *)D_801BA6D0->tiles)[i * (D_801BA6D0->w / 16) + j];
            }
            {
                CombatDrawCommand *_g = g++;
                _g->first = 0xDA000000;
                _g->second = (u32)D_801B9980;
            }
            /*
             * Each prepared block occupies 0x300 bytes regardless of its screen
             * position.
             */
            img += 0x300;
        }
    }
    *gp = g;
}

/* === Conversion steps === */

/*
 * Advance the active job from 1 to 2 or from 4 to 5. The callback ignores its task
 * argument and reads the global job.
 */
void cutscene_background_task_complete(NUScTask *task) {
    if (D_801BA6D0->step == 1) {
        D_801BA6D0->step++;
    }
    if (D_801BA6D0->step == 4) {
        D_801BA6D0->step++;
    }
}

/*
 * With last zero, build and terminate the draw list at step 2. With last nonzero,
 * submit that list at step 3 and wait for the callback in the caller.
 */
static void func_001ED8D4(u8 last) {
    NUScTask *t;
    CombatDrawCommand *gp;
    CombatDrawCommand *start;
    CombatDrawCommand *end;
    u32 mask;
    if (!last) {
        gp = D_801BA6D0->start;
        func_001ED490(&gp);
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
        D_801BA6D0->step++;
        D_801BA6D0->end = gp;
        return;
    }
    D_801BA6D0->step++;
    t = &D_801BA6D0->task;
    end = ((BgSeq1ED *)t)->end;
    start = ((BgSeq1ED *)t)->start;
    t->framebuffer = ((BgSeq1ED *)t)->framebuffer;
    t->state = 1;
    t->next = D_800E7D90;
    t->msgQ = &D_800E9BA8;
    t->msg = D_801B9998;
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
    /* The draw task takes the list length in bytes, unlike the block count in type 4. */
    t->list.data_size = (end - start) * sizeof(CombatDrawCommand);
    t->list.yield_data_ptr = D_800C6D70;
    t->list.yield_data_size = 0xC00;
    mask = cpu_set_int_mask(1);
    D_800E79A4++;
    cpu_set_int_mask(mask);
    osWritebackDCacheAll();
    osSendMesg(&D_800E8B4C, D_801BA6D0, 1);
}

/*
 * Drive one half of the conversion. Step 0 runs the block task and leaves a prepared
 * list at step 3. Step 3 submits it, copies the pixels and advances to 6.
 */
static void func_001EDAB8(void) {
    u8 *src;
    s32 row;
    s16 y;
    func_00019e10();
    if (D_801BA6D0->step == 0) {
        /*
         * Mode zero reserves an eight byte image header. Raw output starts at byte
         * zero.
         */
        if (D_801BA6D0->field_80 == 0) {
            D_801BA6D0->cursor = D_801BA6D0->out + 8;
        } else {
            D_801BA6D0->cursor = D_801BA6D0->out;
        }
        func_001ED1D0((s8)D_801BA6D0->type, D_801BA6D0->img,
                                 D_801BA6D0->w, D_801BA6D0->h);
        while (D_801BA6D0->step != 2) {
            func_00019e10();
        }
        func_00019e10();
        func_001ED8D4(0);
    } else if (D_801BA6D0->step == 3) {
        func_001ED8D4(1);
        while (D_801BA6D0->step != 5) {
            func_00019e10();
        }
        /*
         * Pack only the requested width into the output. The next source row always
         * starts 0x280 bytes after this one.
         */
        src = D_801BA6D0->framebuffer;
        row = D_801BA6D0->w * 2;
        for (y = 0; y < D_801BA6D0->h; y++) {
            memcpy_aligned(D_801BA6D0->cursor, src,
                          D_801BA6D0->w * 2);
            D_801BA6D0->cursor += row;
            src += 0x280;
        }
        if (D_801BA6D0->field_80 == 0) {
            /* A single image carries magic 0x3634, type 0 and pixel size code 2. */
            D_801BA6D0->out[0] = '6';
            D_801BA6D0->out[1] = '4';
            D_801BA6D0->out[2] = 0;
            D_801BA6D0->out[3] = 2;
            ((BgHdr1ED *)D_801BA6D0->out)->w = D_801BA6D0->w;
            ((BgHdr1ED *)D_801BA6D0->out)->h = D_801BA6D0->h;
        }
        D_801BA6D0->step++;
    }
}

/* === Work buffers and tile geometry === */

/*
 * Write the framebuffer index followed by the command buffer index to o. In mode 1,
 * exclude the buffer matching D_800C4BB8. The default pair is 0 and 1.
 */
/* GNU89 emits this entry and inlines the same logic in func_001EDD54. */
inline void cutscene_background_select_buffers(u8 *o) {
    func_00019e10();
    o[0] = 0;
    o[1] = 1;
    if (D_800E7A0C == 1) {
        if (D_800C4BB8 == D_800A8204[0]) {
            o[0] = 1;
            o[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[1]) {
            o[0] = 0;
            o[1] = 2;
        } else if (D_800C4BB8 == D_800A8204[2]) {
            o[0] = 0;
            o[1] = 1;
        }
    }
}

/*
 * Prepare one payload of width w and height h. Flag a equal to 1 releases the source
 * header after preparation. Flag b selects header or raw output. Return -1 if a job
 * with n equal to zero already exists, otherwise register the callback and return zero.
 */
static s32 func_001EDD54(s32 type, u16 w, u16 h, u8 *data, u8 a, u8 b) {
    u8 o[2];
    s16 n;
    s16 k;
    s16 i;
    s16 j;
    if (D_801BA6D0 == 0) {
        D_801BA6D0 = resource_alloc(0x190);
        bzero(D_801BA6D0, 0x190);
        D_801BA6D0->n = 0;
    } else if (D_801BA6D0->n == 0) {
        return -1;
    }
    /* Discard partial tile rows and columns when sizing the work arrays. */
    n = (w >> 4) * (h >> 4);
    if (b == 0) {
        D_801BA6D0->out = resource_alloc_mode1_wrapper(w * h * 2 + 8);
    } else {
        D_801BA6D0->out = resource_alloc(w * h * 2);
    }
    cutscene_background_select_buffers(o);
    D_801BA6D0->framebuffer = D_800A8204[o[0]];
    /* Reserve eight bytes per position and 0x300 bytes per corresponding block. */
    D_801BA6D0->tiles = resource_alloc(n * 8);
    D_801BA6D0->start = D_800A8204[o[1]];
    D_801BA6D0->field_80 = b;
    D_801BA6D0->img = resource_alloc(n * 0x300);
    D_801BA6D0->w = w;
    D_801BA6D0->h = h;
    D_801BA6D0->step = 0;
    D_801BA6D0->type = type;
    D_801BA6D0->source = data;
    D_801BA6D0->field_7F = a;
    k = 0;
    for (i = 0; i < (h >> 4); i++) {
        for (j = 0; j < (w >> 4); j++) {
            /*
             * A 16 pixel step spans 64 quarter pixels. Both remaining fields stay at
             * 0x400.
             */
            D_801BA6D0->tiles[k].x = j * 64;
            D_801BA6D0->tiles[k].y = i * 64;
            D_801BA6D0->tiles[k].w = 0x400;
            D_801BA6D0->tiles[k].h = 0x400;
            k++;
        }
    }
    func_0001b650(D_801BA6D0->source, D_801BA6D0->img);
    if (D_801BA6D0->field_7F == 1) {
        /*
         * data points past the input header. Multipart calls keep the outer allocation.
         */
        resource_free(D_801BA6D0->source - 8);
    }
    func_0001b3a0(cutscene_background_task_complete);
    return 0;
}

/* === Single image completion and bank assembly === */

/*
 * Finish the current payload and release its work buffers. Return the result address as
 * an s32 when complete, or zero after starting another bank part.
 */
static s32 func_001EE07C(void) {
    BgHdr1ED hdr;
    BgPart1ED parts[64];
    BgSeq1ED *s;
    BgHdr1ED *file;
    u8 count;
    u8 i;
    s32 bytes;
    s32 sz;
    BgPart1ED *blk;
    BgPart1ED *last;
    u8 *ret;
    last = 0;
    ret = 0;
    while (D_801BA6D0->step != 6) {
        func_00019e10();
        func_001EDAB8();
    }
    func_0001b3a0(0);
    func_00019e10();
    resource_free(D_801BA6D0->img);
    resource_free(D_801BA6D0->tiles);
    file = (BgHdr1ED *)D_801BA6D0->out;
    /* For a single image the output survives the job allocation. */
    if (D_801BA6D0->n == 0) {
        s = D_801BA6D0;
        D_801BA6D0 = 0;
        resource_free(s);
        return (s32)file;
    }
    /*
     * Store data[n] at offset 0x84 plus four bytes per index, then advance n at 0x81
     * and step at 0x7E.
     */
    *(u8 **)((s32)D_801BA6D0 + (D_801BA6D0->n << 2) + 0x84) = (u8 *)file;
    ((u8 *)D_801BA6D0)[0x81]++;
    ((u8 *)D_801BA6D0)[0x7E]++;
    file = (BgHdr1ED *)D_801BA6D0->data[0];
    count = file->count;
    if (count < D_801BA6D0->n) {
        u8 *q;
        /*
         * Save the outer header and each 16 byte record before releasing an owned
         * source. The original size field skips the embedded image, including its
         * header.
         */
        memcpy_aligned(&hdr, file, 8);
        q = (u8 *)(file + 1);
        for (i = 0; i < count; i++) {
            last = (BgPart1ED *)q;
            memcpy_aligned(&parts[i], q, 16);
            q = (u8 *)last + (last->size + 16);
        }
        if (D_801BA6D0->own == 1) {
            resource_free(D_801BA6D0->data[0]);
        }
        /*
         * Type 1 stores two bytes per pixel. Only the first allocation also includes
         * the eight byte bank header.
         */
        sz = 8;
        hdr.type = 1;
        for (i = 0; i < count; i++) {
            bytes = parts[i].w * parts[i].h * 2;
            blk = resource_alloc_mode1_wrapper((sz += 0x10) + bytes);
            if (i == 0) {
                memcpy_aligned(blk, &hdr, 8);
                ret = (u8 *)blk;
                blk = (BgPart1ED *)(ret + 8);
                last = blk;
            } else {
                last->next = blk;
                last = blk;
            }
            parts[i].size = bytes;
            memcpy_aligned(blk, &parts[i], 16);
            /*
             * Offset 0x88 selects data[1]. Copy and free each raw result in part order.
             */
            memcpy_aligned(blk + 1, *(u8 **)((i * 4) + (s32)D_801BA6D0 + 0x88), bytes);
            resource_free(*(u8 **)((i * 4) + (s32)D_801BA6D0 + 0x88));
            sz = 0;
        }
        last->next = 0;
        resource_free(D_801BA6D0);
        D_801BA6D0 = 0;
        return (s32)ret;
    }
    /* Walk the packed records again from the start to find part n, counting from 1. */
    D_801BA6D0->size = 8;
    ret = (u8 *)(file + 1);
    count = file->count;
    for (i = 0; i < count; i++) {
        s32 type;
        s32 w;
        s32 h;
        last = (BgPart1ED *)ret;
        ret += 0x10;
        type = ((BgHdr1ED *)ret)->type;
        w = ((BgHdr1ED *)ret)->w;
        h = ((BgHdr1ED *)ret)->h;
        /*
         * Use the outer part dimensions for the size tally and the inner header for
         * decoding.
         */
        D_801BA6D0->size += last->w * last->h * 2 + 0x10;
        ret += 8;
        if (D_801BA6D0->n == i + 1) {
            func_001EDD54((s8)type, w, h, ret, 0, 1);
            return 0;
        }
        /* Eight bytes of this embedded image have already been consumed. */
        ret += last->size - 8;
    }
    return 0;
}

/*
 * Begin a job and return the selected path, zero for HU and one for the multipart
 * branch. This return does not report completion or propagate a preparation error. Set
 * a to 1 to transfer ownership. For HU, b equal to zero requests an image header.
 */
s32 cutscene_background_begin_decode(u8 *data, u8 a, u8 b) {
    u8 *p = data;
    s8 type = p[2];
    u16 w = *(u16 *)(p + 4);
    u16 h = *(u16 *)(p + 6);
    u8 *q;
    u8 *r;
    func_00019e10();
    p += 8;
    if (*(u16 *)data == 0x4855) {
        func_001EDD54(type, w, h, p, a, b);
        return 0;
    } else {
        /* The slide loader sends B5 here. Any input other than HU takes this branch. */
        D_801BA6D0 = resource_alloc(0x190);
        bzero(D_801BA6D0, 0x190);
        D_801BA6D0->step = 0;
        D_801BA6D0->data[0] = data;
        D_801BA6D0->n = 1;
        D_801BA6D0->size = 0;
        D_801BA6D0->own = a;
        D_801BA6D0->size = 8;
        r = p;
        /*
         * Skip the 16 byte part record and the inner eight byte image header. The first
         * payload starts at offset 0x20.
         */
        p += 0x10;
        D_801BA6D0->size = *(u16 *)(r + 4) * *(u16 *)(r + 6) * 2 + 0x18;
        q = p;
        p += 8;
        /*
         * Each part requests raw pixels and keeps the bank alive until final assembly.
         */
        func_001EDD54((s8)q[2], *(u16 *)(q + 4), *(u16 *)(q + 6), p, 0, 1);
        return 1;
    }
}

/* Wait for the active job and return its single output or linked bank. */
void *cutscene_background_finish_decode(void) {
    void *result;
    do {
        func_00019e10();
        result = (void *)func_001EE07C();
    } while (result == 0);
    return result;
}

static const u8 s_pad_801BA52C[4] = { 0 };
