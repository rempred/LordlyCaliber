#include "game/rdp_setup_displaylist.h"
#include "game/ovl04_window_records.h"

typedef struct {
    s32 unknown00;
    Fade channel;
    u8 progress;
    u8 finished;
} MapFade;
typedef struct {
    u8 slot;
    u8 flags;
} MapFadeControl;
extern u8 *D_801AD100;
extern MapFadeControl D_800E7AB8;
extern u8 D_800E7A32, D_800E7AC7;
extern u8 D_800E7ABA, D_800E7ABB, D_800E7ABC, D_800E7ABD, D_800E7ABE, D_800E7ABF;
extern struct { u16 left, top, right, bottom; } D_800E7A36;
extern u16 D_800E7A3E;
extern void fade_channel_init_3ch(Fade *channel, s32 r, s32 g, s32 b,
                                  u32 start, u32 end, u32 duration);
extern s32 fade_channel_step_clamp(Fade *channel);

void func_000f809c(int slot)
{
    MapFade *fade = (MapFade *)D_801AD100;
    if (fade->finished) {
        u8 *dirty = &D_800E7A32;
        *dirty |= 2;
        return;
    }
    if (D_800E7AB8.flags & 1) {
        if (!(g_state_slot_records[D_800E7AB8.slot].flags & 0x8000)) {
            u8 *dirty = &D_800E7A32;
            *dirty |= 2;
            return;
        }
        if (D_800E7AB8.flags & 8) {
            fade_channel_init_3ch(&fade->channel, D_800E7ABA, D_800E7ABB, D_800E7ABC,
                                  D_800E7ABD, D_800E7ABE, D_800E7ABF);
            D_800E7A3E = 0xF100;
            D_800E7AB8.flags &= ~8;
            D_800E7AC7 &= ~1;
        } else if (fade->progress == 255) {
            D_800E7AC7 |= 1;
            if (D_800E7AB8.flags & 2) fade->finished = 1;
            if (D_800E7AB8.flags & 4) g_state_slot_records[D_800E7AB8.slot].flags2 |= 2;
        } else {
            D_800E7AC7 &= ~1;
        }
        D_800E7A36.left = g_state_slot_records[D_800E7AB8.slot].x;
        D_800E7A36.top = g_state_slot_records[D_800E7AB8.slot].y;
        D_800E7A36.right = g_state_slot_records[D_800E7AB8.slot].x2;
        D_800E7A36.bottom = g_state_slot_records[D_800E7AB8.slot].y2;
        ((MapFade *)D_801AD100)->progress = fade_channel_step_clamp(&((MapFade *)D_801AD100)->channel);
    }
}
