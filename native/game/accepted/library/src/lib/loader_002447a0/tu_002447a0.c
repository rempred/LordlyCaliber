#include "common/types.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_pose_record.h"
#include "game/image_pixel_write.h"
#include "game/loader_2447a0.h"
#include "game/loader_2447a0_cache.h"
#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_frame.h"
#include "game/loader_2447a0_path.h"
#include "game/loader_2447a0_pose.h"
#include "game/loader_2447a0_slots.h"
#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_texture.h"
#include "game/sound_channel.h"

typedef float f32;

typedef struct {
    u16 field00;
    u8 format, size;
    u16 width, height;
    u8 pixels[1];
} Loader244Image;

typedef struct { s32 x, y; } Loader244Point;

Loader244Cache D_801D7D60;

extern u8 g_func_0015DF10_match[];
extern u8 g_func_0015DF10_default[];
extern u16 D_801CF3F0[];
extern s16 D_801D74B0[];
extern s16 D_801D87BC[];
extern float D_801D7EF4[2];
extern u8 D_801D74D8[];
extern s32 D_801D74D4;
extern u16 D_800E8100;
extern u16 D_800C4C26;
extern u16 D_8018F1A2;
extern SoundChannel g_bgm_sound_channel;
extern SoundChannel D_800EB100;
extern SoundChannel D_800EB150;
extern SoundChannel D_800EB1A0;
extern SoundChannel D_800EB1F0;
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;
extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern u8 (*D_801969B0)[64];
extern Loader244Counter *D_801D87D0;
extern void *D_801D7EE8;
extern u8 D_8018FAE0;

void * func_00001330(unsigned int);
void *func_000016C4(void *ptr);
void bzero(void *p, s32 n);
void *resource_alloc(u32 size);
u32 func_002050AC(u32 handle, u32 sequence, u32 step, u8 *, u8 *, u8 *);
void func_00208DC8(void *channel, int value);
void *func_0002CD70(void *destination, int value, unsigned size);
void *resource_free(void *pointer);
void func_002073CC(int key, int value);
u32 func_00202A2C(u8 *image, u8 *palette, u32 format, u32 size, u32 width, u32 height, u32 x, u32 y);
s32 D_801C2178(s32 handle, s32 directoryIndex, u32 selected, CombatPoseRecord *record);
void *D_801C33F8(s32 handle, CombatPoseIndexedRecord *request, u32 selected, u8 *valueOut);
u32 D_801BE9A8(s32 siz, u32 w);
void *D_8009DBB8(void *dst, u32 handle);
void D_801C1D90(void);
void D_801C1A94(void);
void D_801C2310(void);
void func_002071F4(void);
void story_event_reload_programs(void);
s32 story_event_resume_dispatch(void);
void story_event_free_programs(void);
s32 event_flag_test(s16 flag);
void event_flag_set(s32 flag, s32 value);
void func_0003fd74(SoundChannel *channel, s32 value);
void func_000225d0(void *matrix, float left, float right, float bottom, float top, float near, float far, float scale);
void guTranslate(void *matrix, float x, float y, float z);
void D_801C234C(void);
void D_801C1A9C(void);
void D_801C1D98(void);
void func_0024AE88(void);
void func_0024B3BC(void);
void func_0024B3C4(void);

void func_002447A0(s32 n, f32 *x, f32 *y, f32 *z) {
    f32 *buf;
    f32 *h;
    f32 *d;
    f32 t;
    s32 i;
    if (n < 3) {
        for (;;) {
        }
    }
    buf = func_00001330(n * 8);
    if (buf == ((void *)0)) {
        for (;;) {
        }
    }
    h = buf;
    d = buf + n;
    z[0] = 0.0f;
    z[n - 1] = 0.0f;
    for (i = 0; i < n - 1; i++) {
        h[i] = x[i + 1] - x[i];
        d[i + 1] = (y[i + 1] - y[i]) / h[i];
    }
    z[1] = d[2] - d[1] - h[0] * z[0];
    d[1] = 2 * (x[2] - x[0]);
    for (i = 1; i < n - 2; i++) {
        t = h[i] / d[i];
        z[i + 1] = d[i + 2] - d[i + 1] - z[i] * t;
        d[i + 1] = 2 * (x[i + 2] - x[i]) - h[i] * t;
    }
    z[n - 2] -= h[n - 2] * z[n - 1];
    for (i = n - 2; i > 0; i--) {
        z[i] = (z[i] - h[i] * z[i + 1]) / d[i];
    }
    func_000016C4(buf);
}

void func_002449B0(Loader244Path *p, Loader244Knot *pts) {
    s32 i;
    bzero(p, 0x1C);
    for (p->count = 0; pts[p->count].duration >= 0; p->count++) {
    }
    p->distance = func_00001330(p->count * 5 * 4);
    p->x = p->distance + p->count;
    p->y = p->distance + p->count * 2;
    p->cx = p->distance + p->count * 3;
    p->cy = p->distance + p->count * 4;
    bzero(p->distance, p->count * 5 * 4);
    p->distance[0] = pts[0].duration;
    for (i = 1; i < p->count; i++) {
        p->distance[i] = p->distance[i - 1] + pts[i].duration;
    }
    p->duration = p->distance[p->count - 1];
    for (i = 0; i < p->count; i++) {
        p->x[i] = pts[i].x;
        p->y[i] = pts[i].y;
    }
    func_002447A0(p->count, p->distance, p->x, p->cx);
    func_002447A0(p->count, p->distance, p->y, p->cy);
}

void func_00244BB0(s16 sourceIndex, s16 targetIndex)
{
    Loader244Link *link = allocate_link();
    Loader244Slot *source = lookup_slot(sourceIndex);
    link->type = 1;
    link->target = lookup_slot(targetIndex);
    link->values = &source->field14;
}

void func_00244CE8(s16 sourceIndex, s16 targetIndex, s16 count)
{
    Loader244Link *link = allocate_link();
    Loader244Slot *source = lookup_slot(sourceIndex);
    Loader244Slot *target = lookup_slot(targetIndex);
    s32 size;
    link->type = 2;
    link->target = target;
    link->values = &source->field14;
    link->count = count;
    size = ((source->field18 + 1) << 3) * (u32)(s32)count;
    target->positions = resource_alloc(size);
    memset_00023780(target->positions, size);
    target->count = 0;
}

static inline void update_pose(Loader244Pose *state)
{
    u8 byte0, byte1, byte2;
    u32 code, i;
    int sum;
    u8 *cursor;
    if (state->delay <= 0) {
        do {
            u16 next = (u16)state->step + 1;
            state->step = next;
            code = func_002050AC(state->handle, state->sequence, (s16)next, &byte0, &byte1, &byte2);
            switch (code & 0xFF) {
            case 1: {
                int first = byte0;
                int second = byte1;
                state->frame = first;
                state->delay = second;
                break;
            }
            case 21: {
                int first = byte0 + (byte1 << 8);
                int second = byte2;
                state->frame = first;
                state->delay = second;
                break;
            }
            case 3:
                state->delay = byte0;
                break;
            case 0:
                if (state->depth) {
                    --state->depth;
                    state->sequence = state->savedSequence[state->depth];
                    state->step = state->savedStep[state->depth];
                } else {
                    state->sequence = 0;
                    state->step = -1;
                }
                break;
            case 17:
            case 18:
                func_00208DC8(g_func_0015DF10_match, D_801CF3F0[(byte0 << 8) + byte1]);
                break;
            case 19:
            case 20:
                func_00208DC8(g_func_0015DF10_default, D_801CF3F0[(byte0 << 8) + byte1]);
                break;
            case 2: {
                u8 first = byte0;
                u8 second = byte1;
                state->x -= (s8)first;
                state->y -= (s8)second;
                break;
            }
            case 12: {
                u8 first = byte0;
                u8 second = byte1;
                u8 third = byte2;
                state->x += (s8)first;
                state->y += (s8)second;
                state->z += (s8)third;
                break;
            }
            case 13:
                if (byte0 == 255) func_0002CD70(state->levels, byte1, 16);
                else state->levels[byte0] = byte1;
                break;
            case 16:
                if (byte0 == 255) func_0002CD70(state->increments, byte1, 16);
                else state->increments[byte0] = byte1;
                break;
            case 15: {
                int first;
                state->savedSequence[state->depth] = state->sequence;
                state->savedStep[state->depth] = state->step;
                ++state->depth;
                first = byte0;
                state->step = -1;
                state->sequence = first;
                break;
            }
            case 5: {
                int first = byte0;
                state->step = -1;
                state->sequence = first;
                break;
            }
            case 14:
                if (state->loops && state->loopSequence[state->loops - 1] == state->sequence &&
                    state->loopStep[state->loops - 1] == state->step) {
                    if (--state->remaining[state->loops - 1] == 0) {
                        --state->loops;
                        break;
                    }
                } else {
                    if (!byte1) break;
                    state->loopSequence[state->loops] = state->sequence;
                    state->loopStep[state->loops] = state->step;
                    state->remaining[state->loops] = byte1;
                    ++state->loops;
                }
            case 4:
                state->step = byte0 - 1;
                break;
            }
        } while (state->delay <= 0);
    }
    i = 0;
    do {
        cursor = (u8 *)state + i;
        sum = cursor[0x16] + (s8)cursor[0x26];
        if (sum < 0) cursor[0x16] = 0;
        else if (sum >= 256) cursor[0x16] = 255;
        else cursor[0x16] = sum;
        ++i;
    } while (i < 16);
    state->delay -= 2;
}

void func_00244E70(Loader244Pose *state)
{
    update_pose(state);
}

static inline Loader244Slot *new_slot(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        if (!D_801D7EE0.slots[i].type) {
            Loader244Slot *slot = &D_801D7EE0.slots[i];
            memset_00023780(slot, sizeof(*slot));
            return slot;
        }
    }
    return 0;
}

static inline Loader244Slot *get_slot(int index)
{
    if ((index >= 0) & ((u32)index < 20)) {
        if (D_801D7EE0.slots[index].type) return &D_801D7EE0.slots[index];
    }
    return 0;
}

s32 func_00245208(void)
{
    s32 wait = 0;
    do {
        u8 *script = D_801D7EE0.script;
        s16 *cmd = (s16 *)(script + ((s32 *)D_801D7EE0.script)[D_801D7EE0.sequence]);
        Loader244Slot *slot;
        Loader244Pose *pose;
        cmd += D_801D7EE0.pc;
        switch (cmd[0]) {
        case 0: return 1;
        case 1:
            slot = new_slot();
            slot->type = 1;
            slot->field14 = cmd[1];
            break;
        case 2:
            slot = new_slot();
            slot->type = 2;
            pose = (Loader244Pose *)&slot->field14;
            {
                u16 value = cmd[2];
                s16 handle = cmd[1];
                pose->handle = handle;
                pose->field04 = (s16)value;
                func_002073CC(handle, (s16)value);
            }
            pose->step = -1;
            pose->delay = pose->x = pose->y = pose->z = 0;
            pose->depth = 0;
            pose->loops = 0;
            func_0002CD70(pose->levels, 255, 16);
            memset_00023780(pose->increments, 16);
            break;
        case 3:
            slot = new_slot();
            slot->type = 3;
            func_002449B0((Loader244Path *)&slot->field14, (Loader244Knot *)(D_801D7EE0.script + cmd[1]));
            break;
        case 4: {
            u16 ticks = cmd[1];
            D_801D7EE0.fade[FADE_REMAINING] = D_801D7EE0.fade[FADE_DURATION] = ticks;
            D_801D7EE0.fade[FADE_REVERSE] = 1;
            break;
        }
        case 5: {
            u16 ticks = cmd[1];
            D_801D7EE0.fade[FADE_REMAINING] = D_801D7EE0.fade[FADE_DURATION] = ticks;
            D_801D7EE0.fade[FADE_REVERSE] = 0;
            break;
        }
        case 6:
            if (D_801D7EE0.fade[FADE_REMAINING] != 0) wait = 1;
            break;
        case 7:
            func_00244CE8(cmd[1], cmd[2], cmd[3]);
            break;
        case 8:
            func_00244BB0(cmd[1], cmd[2]);
            break;
        case 9:
            if (D_801D7EE0.elapsed++ < cmd[1]) wait = 1;
            break;
        case 10:
            D_801D7EE0.playback.path = (Loader244Path *)&get_slot(cmd[1])->field14;
            break;
        case 11:
            if (D_801D7EE0.counter) {
                resource_free(D_801D7EE0.counter);
                D_801D7EE0.counter = 0;
            }
            D_801D7EE0.counter = resource_alloc(sizeof(*D_801D7EE0.counter));
            memset_00023780(D_801D7EE0.counter, sizeof(*D_801D7EE0.counter));
            func_00248708(D_801D7EE0.counter, (u16)cmd[1], (u16)cmd[2], (u16)cmd[3],
                          (u16)cmd[4], (u16)cmd[5], (u16)cmd[6], cmd[7], cmd[8]);
            break;
        case 12:
            if (func_0024879C(D_801D7EE0.counter) != 0) wait = 1;
            break;
        case 13:
            D_801D7EE0.x = cmd[1];
            D_801D7EE0.y = cmd[2];
            break;
        case 14:
            if (get_slot(cmd[1])) {
                Loader244Slot *target = get_slot(cmd[1]);
                target->x = cmd[2];
                target->y = cmd[3];
            }
            break;
        case 15:
            if (get_slot(cmd[1])) {
                Loader244Slot *target = get_slot(cmd[1]);
                if (target->type == 2) {
                    Loader244Pose *pose = (Loader244Pose *)&target->field14;
                    u16 sequence = cmd[2];
                    pose->step = -1;
                    pose->sequence = sequence;
                }
            }
            break;
        case 16:
            D_801D7EE0.top = cmd[1];
            D_801D7EE0.bottom = cmd[2];
            break;
        case 17:
            if (D_801D7EE0.playback.path != 0) wait = 1;
            break;
        }
        if (!wait) {
            D_801D7EE0.pc += D_801D74B0[cmd[0]];
            D_801D7EE0.elapsed = 0;
        }
    } while (!wait);
    return 0;
}

void func_0024576C(void)
{
    Loader244Path *path;
    if (D_801D7EE0.playback.path) {
        path = D_801D7EE0.playback.path;
        D_801D7EE0.x = sample(D_801D7EE0.playback.step, path->distance, path->x, path->cx, path->count);
        D_801D7EE0.y = sample(D_801D7EE0.playback.step, path->distance, path->y, path->cy, path->count);
        if (++D_801D7EE0.playback.step >= path->duration) {
            memset_00023780(&D_801D7EE0.playback, sizeof(D_801D7EE0.playback));
        }
    }
}

static inline Loader244Image *cached_image(s32 index)
{
    D_801D7D60.timers[index] = 15;
    return (Loader244Image *)D_801D7D60.images[index];
}

static inline Loader244Image *load_image(s32 index, s32 key)
{
    D_801D7D60.keys[index] = key;
    D_801D7D60.timers[index] = 15;
    D_801D7D60.images[index] = battle_load_indexed_resource(0x377870, key);
    return (Loader244Image *)D_801D7D60.images[index];
}

static inline float sample_x(Loader244Path *path, float time)
{
    return sample(time, path->distance, path->x, path->cx, path->count);
}

static inline float sample_y(Loader244Path *path, float time)
{
    return sample(time, path->distance, path->y, path->cy, path->count);
}

static inline u32 read_pixel(Loader244Image *image, int x, int y)
{
    return func_00202A2C(image->pixels, 0, image->format, image->size, image->width, image->height, x, y);
}

static inline void update_links(void)
{
    u32 index;
    func_00248754(D_801D7EE0.counter);
    for (index = 0; index < 20; index++) {
        Loader244Link *link = &D_801D7EE0.links[index];
        if (link->type == 1) {
            Loader244Path *path = (Loader244Path *)link->values;
            Loader244Slot *slot = link->target;
            slot->x = sample_x(path, link->field0C + 0.875f);
            slot->y = sample_y(path, link->field0C + 0.875f);
            if (++link->field0C > path->duration) {
                memset_00023780(link, sizeof(*link));
            }
        } else if (link->type == 2) {
            Loader244Slot *slot = link->target;
            Loader244Path *path = (Loader244Path *)link->values;
            int start = link->field0C, count = link->count, step;
            for (step = 0; step < count; step++) {
                Loader244Slot *first = lookup_slot(0);
                int x = sample_x(path, (float)start / count + (float)step / count);
                int y = sample_y(path, (float)start / count + (float)step / count);
                Loader244Image *destination, *source;
                u32 color, rgb, sampledColor;
                u16 *palette;
                int row, col;
                int key, cacheIndex;

                key = first->field14;
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == key) goto found_destination;
                }
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == 0) goto allocate_destination;
                }
                destination = 0;
destination_ready:
                key = slot->field14;
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == key) goto found_source;
                }
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == 0) goto allocate_source;
                }
                source = 0;
source_ready:
                sampledColor = read_pixel(source, 0, 0);
                palette = (u16 *)((u8 *)destination + (func_00201E08(1, destination->width, destination->height) + 8));
                color = sampledColor;
                rgb = ((color >> 16) & 0xF800) | ((color >> 13) & 0x07C0) | ((color >> 10) & 0x003E);
                goto palette_ready;
allocate_source:
                source = load_image(cacheIndex, key);
                goto source_ready;
found_source:
                source = cached_image(cacheIndex);
                goto source_ready;
allocate_destination:
                destination = load_image(cacheIndex, key);
                goto destination_ready;
found_destination:
                destination = cached_image(cacheIndex);
                goto destination_ready;
palette_ready:
                /* Set the alpha byte for the opaque RGBA5551 palette entry. */
                color |= 0xFF;
                palette[1] = rgb | ((color & 255) != 0);
                for (row = 0; row < source->height; row++) {
                    for (col = 0; col < source->width; col++) {
                        u32 texel = read_pixel(source, col, row);
                        if (texel & 255) {
                            func_002023A4(destination->pixels, palette, 2, 1, destination->width, destination->height,
                                          x + col, y + row, texel);
                        }
                    }
                }
                link->field0C++;
                slot->count++;
            }
            if (link->field0C > path->duration * link->count) {
                memset_00023780(link, sizeof(*link));
            }
        }
    }
    func_0024576C();
    if (D_801D7EE0.fade[FADE_REMAINING]) {
        s16 ticks = --D_801D7EE0.fade[FADE_REMAINING];
        int alpha = ticks * 255 / D_801D7EE0.fade[FADE_DURATION];
        D_801D7EE0.alpha = alpha;
        if (D_801D7EE0.fade[FADE_REVERSE]) D_801D7EE0.alpha = 255 - alpha;
    } else {
        D_801D7EE0.alpha = D_801D7EE0.fade[FADE_REVERSE] ? 255 : 0;
    }
}

void func_002459B0(void)
{
    update_links();
}

void func_00246270(u8 *image, s32 s, s32 t, s32 width, s32 height, float x, float y)
{
    s32 bytesPerRow = func_00201E38(image[3], width);
    s32 rows = 4096 / bytesPerRow;
    s32 left, top, row;
    if (image[2] == 2) {
        rows = 2048 / bytesPerRow;
    }
    left = x * 4.0f;
    top = y * 4.0f;
    for (row = 0; row < height; row += rows - 1) {
        s32 count = rows;
        s32 stride, tileTop;
        if (height - row < rows) {
            count = height - row;
        }
        stride = TILE_WIDTH(image);
        tileTop = t + row;
        func_001FD56C(image + 8, 0, 0, image[2], image[3], stride, IMG_HEIGHT(image), s, tileTop,
                      s + func_00201E9C(image[3], width) - 1, tileTop + count - 1, 0, 0, 0, 0, 0, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(left, top + row * 4, left + width * 4, top + (row + count) * 4, s, tileTop);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

#define TEX_LINE(bytes) ((((bytes) + 7) >> 3) & 0x1FF)
#define BOUNDS(x, y, scale) ((((u32)(x) * (scale) & 0xFFF) << 12) | ((u32)(y) * 4 & 0xFFF))
#define TILE_END(image, y, scale, tile) ((((TILE_WIDTH(image) - 1) * (scale) & 0xFFF) << 12) | ((u32)(tile) << 24) | ((u32)(y) * 4 & 0xFFF))
#define LOAD_ROWS(image, units, bytes, loadScale, imageCmd, loadCmd, renderCmd, memory, tile) { \
    COMBAT_DRAW_PAIR((imageCmd) | (((units) - 1) & 0xFFF), (u32)((image) + 8)); \
    COMBAT_DRAW_PAIR((loadCmd) | (TEX_LINE(bytes) << 9) | ((memory) & 0x1FF), 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF4000000 | BOUNDS(0, row, loadScale), \
                     TILE_END(image, row + count - 1, loadScale, 7)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((renderCmd) | (TEX_LINE(bytes) << 9) | ((memory) & 0x1FF), (tile) << 24); \
    COMBAT_DRAW_PAIR(0xF2000000 | BOUNDS(0, row, 4), \
                     TILE_END(image, row + count - 1, 4, tile)); \
}

void func_0024660C(u8 *image, u8 *palette, s32 s, s32 t, s32 width, s32 height, float x, float y)
{
    s32 bytesPerRow = func_00201E38(image[3], width);
    s32 rows = 4096 / (s32)(bytesPerRow + func_00201E38(image[3], width));
    s32 left = x * 4.0f, top = y * 4.0f;
    s32 row;
    for (row = 0; row < height; row += rows) {
        s32 count = rows;
        if (height - row < rows) count = height - row;
        if (palette[3] == 0) {
            LOAD_ROWS(palette, TILE_WIDTH(palette) >> 1, TILE_WIDTH(palette) >> 1, 2,
                      0xFD880000, 0xF5880000, 0xF5800000, rows * bytesPerRow / 8, 0);
        } else {
            LOAD_ROWS(palette, TILE_WIDTH(palette), TILE_WIDTH(palette), 4,
                      0xFD880000, 0xF5880000, 0xF5880000, rows * bytesPerRow / 8, 0);
        }
        LOAD_ROWS(image, TILE_WIDTH(image), TILE_WIDTH(image) * 2, 4,
                  0xFD100000, 0xF5100000, 0xF5100000, 0, 1);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(left, top + row * 4, left + width * 4, top + (row + count) * 4, s, t + row);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

static void func_00246E34(u8 *img, f32 x, f32 y) {
    if (img[2] == 2) {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        if (img[3] == 0) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)(img + (D_801BE978(img[3], IMG_WIDTH(img), IMG_HEIGHT(img)) + 8)));
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        } else if (img[3] == 1) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)(img + (D_801BE978(img[3], IMG_WIDTH(img), IMG_HEIGHT(img)) + 8)));
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
    func_00246270(img, 0, 0, IMG_WIDTH(img), IMG_HEIGHT(img), x, y);
}

static void func_00246FDC(void) {
    if (D_801D87BC[0] < 0xFF) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD9000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, ~D_801D87BC[0] & 0xFF);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

static void func_00247154(Loader244Pose *state, s16 origin_x, s16 origin_y) {
    s32 index = 0;
    for (;; index++) {
        CombatPoseScratch pose;
        u8 *image;
        u8 *image_base;
        s32 stride;
        if (state->levels[index] == 0) {
            continue;
        }
        if (!D_801C2178(state->handle, state->frame, index, &pose.indexed.record)) {
            return;
        }
        image = D_801C33F8(state->handle, &pose.indexed, (u32)state->field04, 0);
        image_base = image;
        stride = D_801BE9A8(image[3], IMG_WIDTH(image));
        if (*(u16 *)&image[2] == 2) {
            u8 *palette = image + (stride * IMG_HEIGHT(image) + 8);
            COMBAT_DRAW_PAIR(0xFC2197FF, 0xFFFFFE38);
            func_0024660C(image, palette, 0, 0, pose.indexed.record.field_0C, pose.indexed.record.field_10, origin_x + pose.indexed.record.field_04, origin_y + pose.indexed.record.field_08);
        } else {
            COMBAT_DRAW_PAIR(0xFC1197FF, 0xFFFFFE38);
            func_00246270(image_base, 0, 0, pose.indexed.record.field_0C, pose.indexed.record.field_10, origin_x + pose.indexed.record.field_04, origin_y + pose.indexed.record.field_08);
        }
    }
}

void func_00247320(void)
{
    u32 index;

    for (index = 0; index < 20; index++) {
        Loader244Slot *slot = lookup_slot(index);
        if (!slot) continue;
        switch (slot->type) {
        case 3:
            break;
        case 1:
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801D74D8);
            if (slot->count) {
                s32 i;
                for (i = 0; i < slot->count; i++) {
                    u8 *image = get_image(slot->field14);
                    Loader244Point *positions = slot->positions;
                    func_00246E34(image, D_801D7EF4[0] + positions[i].x, D_801D7EF4[1] + positions[i].y);
                }
            } else {
                func_00246E34(get_image(slot->field14), D_801D7EF4[0] + slot->x,
                                D_801D7EF4[1] + slot->y);
            }
            break;
        case 2:
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801D74D8);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3000A01, 0x00100000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            if (slot->count) {
                s32 i;
                for (i = 0; i < slot->count; i++) {
                    Loader244Point *positions = slot->positions;
                    func_00247154((Loader244Pose *)&slot->field14,
                                D_801D7EF4[0] + positions[i].x + ((Loader244Pose *)&slot->field14)->x,
                                D_801D7EF4[1] + positions[i].y + ((Loader244Pose *)&slot->field14)->y);
                }
            } else {
                func_00247154((Loader244Pose *)&slot->field14,
                                D_801D7EF4[0] + slot->x + ((Loader244Pose *)&slot->field14)->x,
                                D_801D7EF4[1] + slot->y + ((Loader244Pose *)&slot->field14)->y);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3000A01, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }
}

inline void func_0024782C(s32 arg) {
    u32 *idx;
    D_801C1D90();
    D_801C1A94();
    D_801C2310();
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    bzero(&D_801D7EE0, 0x8F4);
    D_801D7EE0.top = 0;
    D_801D7EE0.bottom = 0xF0;
    D_801D7EE0.sequence = arg;
    idx = D_8009DBB8(((void *)0), 0x377870);
    D_801D7EE0.script = D_8009DBB8(((void *)0), idx[0]);
    func_000016C4(idx);
}

static inline void finish(void)
{
    story_event_reload_programs();
    story_event_resume_dispatch();
    story_event_free_programs();
    *(volatile s32 *)&D_801D7EE0.finished = 1;
    D_800C4C26 = D_8018F1A2;
}

s32 func_002478D4(void)
{
    s32 i;
    u32 index;
    D_801D74D4++;
    for (i = 0; i < 32; i++) {
        if (D_801D7D60.keys[i] && --D_801D7D60.timers[i] == 0) {
            resource_free(D_801D7D60.images[i]);
            D_801D7D60.images[i] = 0;
            D_801D7D60.keys[i] = 0;
        }
    }
    func_002071F4();
    if (func_00245208()) {
        if (!D_801D7EE0.finished) finish();
        return 1;
    }
    if ((D_800E8100 & 0x1000) && event_flag_test(0xB3)) {
        if (!D_801D7EE0.finished) {
            event_flag_set(0xB4, 1);
            story_event_reload_programs();
            story_event_resume_dispatch();
            story_event_free_programs();
            D_801D7EE0.finished = 1;
            D_800C4C26 = D_8018F1A2;
            func_0003fd74(&g_bgm_sound_channel, 10);
            func_0003fd74(&D_800EB100, 10);
            func_0003fd74(&D_800EB150, 10);
            func_0003fd74(&D_800EB1A0, 10);
            func_0003fd74(&D_800EB1F0, 10);
            func_0003fd74(&D_800EB240, 10);
            func_0003fd74(&D_800EB290, 10);
        }
        return 2;
    }
    func_002459B0();
    for (index = 0; index < 20; index++) {
        Loader244Slot *slot = lookup_slot(index);
        if (slot && slot->type == 2) {
            func_00244E70((Loader244Pose *)&slot->field14);
        }
    }
    return 0;
}

void func_00247B40(Loader244Frame *frame)
{
    D_801969B0 = &frame->matrices[gCardMatrixCount];
    D_80197178 = &frame->vertices[D_800E79E0];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000 | (D_801D7EE0.top < 0 ? 0 : (s32)(D_801D7EE0.top * 4.0f) & 0xFFF),
                     0x004FC000 | (D_801D7EE0.bottom - 1 == 240 ? 956 : (s32)((D_801D7EE0.bottom - 1) * 4.0f) & 0xFFF));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00247320();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 100.0f, 1.0f);
    guTranslate(D_801969B0 + 1, D_801D7EF4[0] - 160.0f, 120.0f - D_801D7EF4[1], -10.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    func_00248410(D_801D7EE0.counter);
    func_00246FDC();
    gCardMatrixCount += D_801969B0 - &frame->matrices[gCardMatrixCount];
    D_800E79E0 += D_80197178 - &frame->vertices[D_800E79E0];
}

static void func_00247E28(void) {
    u32 i;
    s32 j;
    for (i = 0; i < 20; i++) {
        Loader244Slot *s = &D_801D7EFC[i];
        if (s->type == 0) {
        } else if (s->type < 3) {
        } else if (s->type == 3) {
            func_000016C4(*(void **)s->data1C);
        }
        func_000016C4(s->positions);
        bzero(s, 0x60);
    }
    for (i = 0; i < 20; i++) {
        bzero(&D_801D867C[i], 0x10);
    }
    func_000016C4(D_801D87D0);
    func_000016C4(D_801D7EE8);
    for (j = 0; j < 32; j++) {
        func_000016C4(D_801D7D60.images[j]);
    }
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    D_801C234C();
    D_801C1A9C();
    D_801C1D98();
    bzero(&D_801D7EE0, 0x8F4);
}

void func_00247F4C(s32 arg) {
    if (D_8018FAE0 == 3) {
        func_0024AE88();
    } else {
        func_0024782C(arg);
    }
}

s32 func_00248010(void) {
    if (D_8018FAE0 == 3) {
        return func_0024AF04();
    }
    return func_002478D4();
}

void func_0024804C(Loader244Frame *frame) {
    if (D_8018FAE0 == 3) {
        func_0024B3BC();
    } else {
        func_00247B40(frame);
    }
}

void func_00248088(void)
{
    if (D_8018FAE0 == 3) {
        func_0024B3C4();
    } else {
        func_00247E28();
    }
}
