#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_animation_calls.h"
#include "game/cutscene_panels.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

extern SoundChannel g_bgm_sound_channel, g_func_0015DF10_default, D_800EB1F0;
extern u16 D_800E8100;
extern u8 D_801BA6E1, D_80187031;
extern s32 D_801B8BD0[], D_801B8BEC, D_801BA6EC, D_801BA6F0;

void func_0003fd74(SoundChannel *channel, s32 duration);
void func_001DEB10(s32 index);
void func_001DECCC(void);
void func_001DF3AC(u32 palette, s32 index);
s32 func_001DF2C0(void);
void func_001DC4D8(void);
void func_00054d64(s32 key, u16 id, s16 left, s16 top, s16 right, s16 bottom);

static inline s32 selection_color(u8 *record)
{
    s32 color = 11;
    if (record != 0) {
        u8 kind = record[0];
        if (record[2] == 0x35) kind++;
        switch (kind) {
        case 0: case 1: case 2: color = 11; break;
        case 3: color = 12; break;
        case 4: color = 13; break;
        default: color = 11; break;
        }
    }
    return color;
}

static inline s32 scan_records(s32 previous)
{
    s32 found = 0;
    s32 slot = 0;
    Descriptor15ImageScene *owner = D_801B8BDC;


    do {
        u8 *record;
        s32 byte_offset;

        /* Keep the entry offset separate from the scene base across the loop. */
        do {
            byte_offset = slot * sizeof(Descriptor15ImageEntry) + ((u8 *)owner->entries - (u8 *)owner);
        } while (0);
        record = ((Descriptor15ImageEntry *)((u8 *)owner + byte_offset))->source;
        if (record != 0) {
            u8 kind = record[0];
            if (record[2] == 0x35) kind++;
            switch (previous - 3) {
            case 0:
                if (kind < 3) found = 1;
                break;
            case 1:
                if (kind == 3) found = 1;
                break;
            case 2:
                if (kind == 4) found = 1;
                break;
            }
        }
        if (found) break;
        ++slot;
    } while (slot < 3);
    return found;
}

s32 func_001DF888(void)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    s32 complete = 0;
    Curve **curves;
    Descriptor15CameraView *camera;
    float time;
    s32 i;

    if (D_801B8BEC != 1) {
        func_001CFE68(scene->animation.resources.frame, (CurveInput *)scene->animation.resources.set,
                     scene->animation.resources.transforms);
        func_001D013C(scene, scene->animation.resources.set,
                      (MtxCE *)scene->animation.resources.transforms);
    }
    camera = &D_801B8BDC->camera;
    time = (float)scene->animation.resources.frame / 30.0f;
    curves = (Curve **)camera->data->groups[0];
    if (D_801B8BEC != 1) {
        for (i = 0; i < 3; i++) camera->eye[i] = func_001CFA60(curves[i], time);
        for (i = 0; i < 3; i++) camera->at[i] = func_001CFA60(curves[i + 3], time);
        if (D_801B8BEC != 1) scene->animation.resources.frame++;
    }
    switch (D_801BA6EC) {
    case 0:
        func_800EA6B0(&g_bgm_sound_channel, 4, 10);
        D_801BA6EC = 1;
        break;
    case 1: {
        s32 previous = D_801BA6F0;
        s32 next = previous + 1;
        D_801BA6F0 = next;
        if (next < 4) {
            func_001DEB10(previous);
        } else if (next < 7) {
            s32 found = scan_records(previous);
            if (found) func_001DEB10(D_801BA6F0 - 1);
        } else {
            D_801BA6F0 = 0;
            D_801BA6EC = 2;
        }
        break;
    }
    case 2:
        if (++D_801BA6F0 == 21) {
            D_801BA6F0 = 0;
            D_801BA6EC = 3;
        }
        break;
    case 3:
        if (scene->animation.resources.frame == 95) func_001DECCC();
        else if (scene->animation.resources.frame == 96) {
            s32 active;
            if (D_80187031 >= 2) D_80187031 = 0;
            if (!(*(u8 **)((u32)D_80187031 * sizeof(Descriptor15ImageEntry) + (u32)D_801B8BDC + 0xDC))) D_80187031 ^= 1;
            active = D_801B8BDC->entries[2].source ? 2 : D_80187031;
            D_801B8BDC->selection = active;
            D_801B8BDC->previous = active == 2 ? D_80187031 : active;
            D_801BA6EC = 4;
        }
        break;
    case 4:
        D_801B8BEC = 1;
    case 5:
        if (func_001DF2C0()) {
            func_0003fb94(&D_800EB1F0, 2);
            D_801B8BDC->color = selection_color((*(u8 **)((u32)D_801B8BDC->selection * sizeof(Descriptor15ImageEntry) + (u32)D_801B8BDC + 0xDC)));
        }
        if (D_800E8100 & 0x9000) {
            D_801BA6F0 = 0;
            if (D_801B8BD0[D_801B8BDC->selection] != 15) {
                D_801BA6EC = 10;
                func_0003fb94(&g_func_0015DF10_default, 0);
            } else if (D_801B8BDC->entries[2].source != 0) {
                D_801BA6EC = 6;
                func_0003fb94(&g_func_0015DF10_default, 9);
            }
        }
        break;
    case 6:
        func_00054d64(0x46079, 15, 56, 110, 270, 150);
        D_801BA6EC = 7;
        break;
    case 7:
        if (g_panel_list->fieldD4 == 0) D_801BA6EC = 8;
        else if (g_panel_list->fieldD4 == 1) D_801BA6EC = 9;
        break;
    case 8:
        if (!panel_find_by_id(0x10F)) D_801BA6EC = 10;
        break;
    case 9:
        if (!panel_find_by_id(0x10F)) D_801BA6EC = 4;
        break;
    case 10:
        if (++D_801BA6F0 != 0) {
            func_001DF3AC(D_801BA6F0, D_801B8BDC->selection);
            if (D_801BA6F0 == 3) {
                D_801BA6F0 = 3;
                D_801BA6EC = 11;
            }
        }
        break;
    case 11:
        if (--D_801BA6F0 != -1) {
            func_001DF3AC(D_801BA6F0, D_801B8BDC->selection);
            if (D_801BA6F0 == 0) {
                D_801BA6EC = 12;
                D_801B8BEC = 0;
                scene->animation.resources.frame = 142;
            }
        }
        break;
    case 12: D_801BA6EC = 13; break;
    case 13:
        if (scene->animation.resources.frame >= *(s32 *)D_801B8BDC->animation.resources.set - 50) {
            D_801BA6F0 = 0;
            D_801BA6EC = 14;
        }
        break;
    case 14:
        if (D_801BA6F0 >= 6) {
            func_0003fd74(&g_bgm_sound_channel, 20 - D_801BA6F0);
            D_801BA6EC = 15;
        }
    case 15:
        if (++D_801BA6F0 == 21) D_801BA6EC = 16;
        break;
    case 16:
        if (D_801BA6F0 == 0) {
            D_801BA6EC = 17;
            complete = 1;
        } else D_801BA6F0--;
        break;
    case 17: return 0;
    }
    func_001DC4D8();
    if ((D_800E8100 & 0x4000) && (u32)(D_801BA6EC - 2) < 4) {
        if (D_801BA6EC < 3) D_801BA6F0 = 20 - D_801BA6F0;
        else if (D_801BA6EC >= 4) func_0003fb94(&g_func_0015DF10_default, 1);
        D_801BA6EC = 14;
        D_801BA6E1 = 1;
        D_801B8BEC = 1;
    }
    return complete;
}
