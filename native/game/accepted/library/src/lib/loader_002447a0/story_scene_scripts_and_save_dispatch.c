/*
 * Run scripted story scenes with image, pose and spline slots.
 * Advance links and fades, draw the scene and resume story dispatch.
 * The same entry points route mode 3 to the save prompts.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/class_field_lookups.h"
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

static s16 D_801D74B0[18] = {
    1, 2, 3, 2, 2, 2, 1, 4, 3, 2, 2, 9,
    1, 3, 4, 3, 3, 1,
};
static s32 D_801D74D4 = 0;
static CombatDrawCommand D_801D74D8[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x0F0A7008 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801D7540[9] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xE200001C, 0x005041C8 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xDF000000, 0x00000000 },
};
static u8 s_pad_801D7588[8] = { 0 };

/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * Keep the \0204 sequence between parts of a location name. */
static char s_label_castro_canyon[16] = "\016Castro Canyon\017";
static char s_label_zenobian_border[20] = "\016Zenobian Border\017";
static char s_label_crenel_canyon[16] = "\016Crenel Canyon\017";
static char s_label_volmus_mine[16] = "\016Volmus Mine\017";
static char s_label_volmus_mine_2[16] = "\016Volmus Mine\017";
static char s_label_tenne_plains[16] = "\016Tenne Plains\017";
static char s_label_alba[8] = "\016Alba\017";
static char s_label_dardunnelles_the_crossroads[32] = "\016Dardunnelles,\0204the Crossroads\017";
static char s_label_gunther_piedmont[20] = "\016Gunther Piedmont\017";
static char s_label_mylesia[12] = "\016Mylesia\017";
static char s_label_gules_hills[16] = "\016Gules Hills\017";
static char s_label_tremos_mountains[20] = "\016Tremos Mountains\017";
static char s_label_fair_heights[16] = "\016Fair Heights\017";
static char s_label_temple_of_berthe[20] = "\016Temple of Berthe\017";
static char s_label_capitrium_the_land_of_advent[36] = "\016Capitrium,\0204the Land of Advent\017";
static char s_label_celesis_the_eastern_church[32] = "\016Celesis,\0204the Eastern Church\017";
static char s_label_tremos_mountains_2[20] = "\016Tremos Mountains\017";
static char s_label_sable_lowlands[20] = "\016Sable Lowlands\017";
static char s_label_audvera_heights[20] = "\016Audvera Heights\017";
static char s_label_the_highland_of_soathon[28] = "\016The Highland\0204of Soathon\017";
static char s_label_mount_ithaca[16] = "\016Mount Ithaca\017";
static char s_label_azure_plains[16] = "\016Azure Plains\017";
static char s_label_wentinus[12] = "\016Wentinus\017";
static char s_label_mount_keryoleth[20] = "\016Mount Keryoleth\017";
static char s_label_tybell_the_wicked_land[28] = "\016Tybell,\0204the Wicked Land\017";
static char s_label_the_tundra_of_argent[24] = "\016The Tundra\0204of Argent\017";
static char s_label_vert_plateau[16] = "\016Vert Plateau\017";
static char s_label_aurua_plains[16] = "\016Aurua Plains\017";
static char s_label_barpheth[12] = "\016Barpheth\017";
static char s_label_latium[12] = "\016Latium\017";
static char s_label_the_blue_basilica[20] = "\016The Blue Basilica\017";
static char s_label_ptia_the_secluded_land[28] = "\016Ptia,\0204the Secluded Land\017";
static char s_label_romulus[12] = "\016Romulus\017";
static char s_label_wentinus_2[12] = "\016Wentinus\017";
static char s_label_dardunnelles_the_crossroads_2[32] = "\016Dardunnelles,\0204the Crossroads\017";
static char s_label_mount_keryoleth_2[20] = "\016Mount Keryoleth\017";
static char s_label_winnea_capital_of_palatinus[32] = "\016Winnea,\0204Capital of Palatinus\017";
static char s_label_castle_talpaea[20] = "\016Castle Talpaea\017";
static char s_label_fort_romulus[16] = "\016Fort Romulus\017";
static char s_label_alba_2[8] = "\016Alba\017";
static char s_label_prologue[12] = "Prologue";
static char s_label_chapter_one[12] = "Chapter:One";
static char s_label_chapter_two[12] = "Chapter:Two";
static char s_label_chapter_three[16] = "Chapter:Three";
static char s_label_chapter_four[16] = "Chapter:Four";
char D_801D78D8[4] = "%s";
char D_801D78DC[8] = "No Data";

EquipmentSelector table_0024b844[] = {
    class_get_default_equipment_slot_0,
    class_get_default_equipment_slot_1,
    class_get_default_equipment_slot_2,
    class_get_default_equipment_slot_3,
};

typedef struct { s32 cms, cmt, masks, maskt; } TexMode151;
typedef struct { u16 w, h; s16 s, t; } Icon151;

TexMode151 D_801D78F4[] = {
    { 0, 0, 0, 0 },
    { 2, 0, 4, 0 },
    { 0, 0, 4, 4 },
};
/* The location lookup also reads the final s,t pair as its null entry. */
Icon151 D_801D7924[] = {
    { 27, 8, 0, 0 }, { 18, 22, 0, 0 }, { 64, 13, 0, 0 },
    { 25, 8, 0, 0 }, { 35, 8, 0, 8 }, { 6, 6, 0, 0 },
    { 16, 16, 0, 0 }, { 24, 23, 0, 0 }, { 24, 23, 32, 0 },
    { 1, 23, 63, 0 }, { 32, 32, 0, 0 }, { 16, 11, 0, 0 },
    { 144, 23, 0, 0 }, { 16, 24, 0, 0 }, { 16, 24, 16, 0 },
    { 16, 24, 0, 0 }, { 16, 24, 16, 0 }, { 23, 8, 25, 0 },
    { 22, 8, 0, 0 }, { 33, 8, 0, 8 }, { 16, 20, 0, 0 },
    { 16, 20, 16, 0 }, { 88, 13, 0, 0 },
};
/* The final halfwords of D_801D7924 supply location zero.
 * Locations 1 through 53 precede the five chapter labels. */
extern char D_801D7C88[];
static char *s_locationLabels[53] = {
    s_label_castro_canyon, s_label_zenobian_border, s_label_crenel_canyon, s_label_volmus_mine,
    s_label_volmus_mine_2, s_label_tenne_plains, s_label_alba, s_label_dardunnelles_the_crossroads,
    s_label_gunther_piedmont, D_801D7C88, s_label_mylesia, s_label_gules_hills,
    D_801D7C88, s_label_tremos_mountains, D_801D7C88, s_label_fair_heights,
    s_label_temple_of_berthe, s_label_capitrium_the_land_of_advent, D_801D7C88, s_label_celesis_the_eastern_church,
    s_label_tremos_mountains_2, s_label_sable_lowlands, s_label_audvera_heights, s_label_the_highland_of_soathon,
    s_label_mount_ithaca, s_label_azure_plains, s_label_wentinus, s_label_mount_keryoleth,
    D_801D7C88, s_label_tybell_the_wicked_land, s_label_the_tundra_of_argent, D_801D7C88,
    s_label_vert_plateau, s_label_aurua_plains, s_label_barpheth, s_label_latium,
    s_label_the_blue_basilica, s_label_ptia_the_secluded_land, s_label_romulus, D_801D7C88,
    D_801D7C88, D_801D7C88, s_label_wentinus_2, s_label_dardunnelles_the_crossroads_2,
    s_label_mount_keryoleth_2, s_label_winnea_capital_of_palatinus, s_label_castle_talpaea, s_label_fort_romulus,
    D_801D7C88, D_801D7C88, D_801D7C88, D_801D7C88,
    s_label_alba_2,
};
char *D_801D7AB0[5] = {
    s_label_prologue, s_label_chapter_one, s_label_chapter_two,
    s_label_chapter_three, s_label_chapter_four,
};
static const u8 s_pad_801D7AC4[12] = { 0 };

Loader244Cache D_801D7D60;

extern const u16 D_801CF3F0;
extern s16 D_801D87BC[];
extern float D_801D7EF4[2];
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

void * resource_alloc(unsigned int);
void *resource_free(void *ptr);
u32 func_002050AC(u32 handle, u32 sequence, u32 step, u8 *, u8 *, u8 *);
void func_00208DC8(void *channel, int value);
void *func_0002CD70(void *destination, int value, unsigned size);
void func_002073CC(int key, int value);
u32 func_00202A2C(u8 *image, u8 *palette, u32 format, u32 size, u32 width, u32 height, u32 x, u32 y);
void *func_00206888(s32 handle, CombatPoseIndexedRecord *request, u32 selected, u8 *valueOut);
void *resource_dma_read(void *dst, u32 handle);
void func_00205220(void);
void func_00204F24(void);
void func_002057A0(void);
void func_002071F4(void);
void story_event_reload_programs(void);
s32 story_event_resume_dispatch(void);
void story_event_free_programs(void);
s32 event_flag_test(s16 flag);
void event_flag_set(s32 flag, s32 value);
void func_0003fd74(SoundChannel *channel, s32 value);
void func_000225d0(void *matrix, float left, float right, float bottom, float top, float near, float far, float scale);
void guTranslate(void *matrix, float x, float y, float z);
void func_002057DC(void);
void func_00204F2C(void);
void func_00205228(void);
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
    buf = resource_alloc(n * 8);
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
    for (i = n - 2; i > 0; i -= 1) {
        z[i] = (z[i] - h[i] * z[i + 1]) / d[i];
    }
    resource_free(buf);
}

void func_002449B0(Loader244Path *p, Loader244Knot *pts) {
    s32 i;
    bzero(p, 0x1C);
    for (p->count = 0; pts[p->count].duration >= 0; p->count++) {
    }
    p->distance = resource_alloc(p->count * 5 * 4);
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
    bzero(target->positions, size);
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
                    state->depth -= 1;
                    state->sequence = state->savedSequence[state->depth];
                    state->step = state->savedStep[state->depth];
                } else {
                    state->sequence = 0;
                    state->step = -1;
                }
                break;
            case 17:
            case 18:
                func_00208DC8(&D_800EB240, ((const u16 *)(u32)&D_801CF3F0)[(byte0 << 8) + byte1]);
                break;
            case 19:
            case 20:
                func_00208DC8(&D_800EB290, ((const u16 *)(u32)&D_801CF3F0)[(byte0 << 8) + byte1]);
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
                    if ((state->remaining[state->loops - 1] -= 1) == 0) {
                        state->loops -= 1;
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
            bzero(slot, sizeof(*slot));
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
            bzero(pose->increments, 16);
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
            bzero(D_801D7EE0.counter, sizeof(*D_801D7EE0.counter));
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
            bzero(&D_801D7EE0.playback, sizeof(D_801D7EE0.playback));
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
                bzero(link, sizeof(*link));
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
                bzero(link, sizeof(*link));
            }
        }
    }
    func_0024576C();
    if (D_801D7EE0.fade[FADE_REMAINING]) {
        s16 ticks = (D_801D7EE0.fade[FADE_REMAINING] -= 1);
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
            COMBAT_DRAW_PAIR(0xFD100000, (u32)(img + (func_00201E08(img[3], IMG_WIDTH(img), IMG_HEIGHT(img)) + 8)));
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        } else if (img[3] == 1) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)(img + (func_00201E08(img[3], IMG_WIDTH(img), IMG_HEIGHT(img)) + 8)));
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
        if (!func_00205608(state->handle, state->frame, index, &pose.indexed.record)) {
            return;
        }
        image = func_00206888(state->handle, &pose.indexed, (u32)state->field04, 0);
        image_base = image;
        stride = func_00201E38(image[3], IMG_WIDTH(image));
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
    func_00205220();
    func_00204F24();
    func_002057A0();
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    bzero(&D_801D7EE0, 0x8F4);
    D_801D7EE0.top = 0;
    D_801D7EE0.bottom = 0xF0;
    D_801D7EE0.sequence = arg;
    idx = resource_dma_read(((void *)0), 0x377870);
    D_801D7EE0.script = resource_dma_read(((void *)0), idx[0]);
    resource_free(idx);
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
        if (D_801D7D60.keys[i] && (D_801D7D60.timers[i] -= 1) == 0) {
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
            resource_free(*(void **)s->data1C);
        }
        resource_free(s->positions);
        bzero(s, 0x60);
    }
    for (i = 0; i < 20; i++) {
        bzero(&D_801D867C[i], 0x10);
    }
    resource_free(D_801D87D0);
    resource_free(D_801D7EE8);
    for (j = 0; j < 32; j++) {
        resource_free(D_801D7D60.images[j]);
    }
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    func_002057DC();
    func_00204F2C();
    func_00205228();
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
