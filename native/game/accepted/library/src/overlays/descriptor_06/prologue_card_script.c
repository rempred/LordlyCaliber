/*
 * Run the prologue card script in D_801B3394 and handle skip input.
 * Advance four cards toward their width and alpha targets while
 * coordinating captions, scripted effects, fades and music.
 */
#include "game/ovl06_scene_calls.h"
#include "game/stage_map_options.h"
#include "common/types.h"
#include "game/sound_channel_table.h"
#include "game/ovl04_window_records.h"

typedef struct {
    float target_width, target_alpha, width, alpha;
    s32 image, x, y;
} Card;
typedef struct {
    s32 reserved00, pc, delay, slot;
    u8 blank, reserved11[3];
    Card cards[4];
    u8 reserved84[0x108];
    u8 skipping, skip_slot, reserved18E[2];
    s32 finished;
} CardScene;

extern CardScene *D_801B3390;
extern u16 D_801B3394[], D_800E8100;
extern u8 D_800E7A32;
extern SoundChannel g_bgm_sound_channel;
s32 func_000f7e5c(s32 slot, u8 frames);
void func_0003fd74(SoundChannel *channel, s32 frames);
void func_000F7F74(u8 slot, s16 parent, u8 mode, u8 red, u8 green, u8 blue, u8 rate, u8 from, u8 to);
void func_000fb7dc(s32 script);
void func_000fb82c(void);
s32 func_000fb83c(void);
void func_000fbdac(u8 *scene);
void func_000fbf00(u8 *scene);
void func_000fb854(void);

#define NEXT() D_801B3394[D_801B3390->pc++]
#define APPROACH(current, target) {                    \
    if ((current) < (target)) {                        \
        (current) += 0.02f;                            \
        if ((current) >= (target)) (current) = (target); \
    } else if ((current) > (target)) {                 \
        (current) -= 0.02f;                            \
        if ((current) <= (target)) (current) = (target); \
    }                                                  \
}

void func_000fa788(int slot)
{
    s32 paused;
    s32 red;
    u8 green, blue, rate;
    s32 index;

    if (D_801B3390->skipping) {
        if (g_state_slot_records[D_801B3390->skip_slot].unk97 & 1) {
            u8 *flags = &D_800E7A32;
            *flags |= 2;
            return;
        }
    } else if (D_800E8100 & 0xD000) {
        D_801B3390->skipping = 1;
        D_801B3390->skip_slot = func_000f7e5c(slot, 20);
        g_state_slot_records[D_801B3390->skip_slot].unk89 = 9;
        func_0003fd74(&g_bgm_sound_channel, 40);
    }
    paused = 0;
    do {
        if (D_801B3390->delay) {
            D_801B3390->delay--;
            goto update_cards;
        }
        switch (D_801B3394[D_801B3390->pc]) {
        case 0:
            D_801B3390->pc++;
            D_801B3390->delay = NEXT();
            break;
        case 1:
            D_801B3390->pc++;
            D_801B3390->pc = D_801B3394[D_801B3390->pc];
            break;
        case 2: {
            D_801B3390->pc++;
            index = NEXT();
            D_801B3390->cards[index].width = NEXT();
            D_801B3390->cards[index].target_alpha = D_801B3390->cards[index].alpha = NEXT();
            D_801B3390->cards[index].image = NEXT();
            D_801B3390->cards[index].x = NEXT();
            D_801B3390->cards[index].y = NEXT();
            break;
        }
        case 3:
            D_801B3390->pc++;
            index = NEXT();
            D_801B3390->cards[index].width = 0;
            break;
        case 4:
            D_801B3390->pc++;
            index = NEXT();
            D_801B3390->cards[index].target_alpha = NEXT();
            break;
        case 5:
            D_801B3390->pc++;
            index = NEXT();
            D_801B3390->cards[index].target_width = NEXT();
            break;
        case 6:
            index = D_801B3394[D_801B3390->pc+1];
            if (D_801B3390->cards[index].alpha == D_801B3390->cards[index].target_alpha) D_801B3390->pc += 2;
            else paused = 1;
            break;
        case 7:
            if (g_state_slot_records[D_801B3390->slot].unk97 & 1) D_801B3390->pc++;
            else paused = 1;
            break;
        case 8:
            D_8018F560 = 0xA29;
            D_8018F564 = 1;
            D_801B3390->pc++;
            break;
        case 9:
            if ((u32)D_8018F560 >= D_801B3394[D_801B3390->pc+1]) D_801B3390->pc += 2;
            else paused = 1;
            break;
        case 10: {
            D_801B3390->pc++;
            red = NEXT();
            green = NEXT();
            blue = NEXT();
            rate = NEXT();
            func_000F7F74(D_801B3390->slot, slot, 9, red, green, blue, rate, 0, 255);
            g_state_slot_records[D_801B3390->slot].unk97 = 0;
            break;
        }
        case 11: {
            D_801B3390->pc++;
            red = NEXT();
            green = NEXT();
            blue = NEXT();
            rate = NEXT();
            func_000F7F74(D_801B3390->slot, slot, 9, red, green, blue, rate, 255, 0);
            g_state_slot_records[D_801B3390->slot].unk97 = 0;
            break;
        }
        case 12: D_801B3390->pc++; D_801B3390->blank = 1; break;
        case 13: {
            u8 *flags = &D_800E7A32;
            *flags |= 2;
            return;
        }
        case 14: D_801B3390->pc++; func_000fb7dc(NEXT()); break;
        case 15: D_801B3390->pc++; func_000fb82c(); break;
        case 16:
            if (func_000fb83c()) D_801B3390->pc++;
            else paused = 1;
            break;
        case 17: func_000fbd88((u8 *)D_801B3390); D_801B3390->pc++; break;
        case 18:
            if (D_801B3390->finished) { func_000fbdac((u8 *)D_801B3390); D_801B3390->pc++; }
            else paused = 1;
            break;
        case 19: D_801B3390->pc++; func_0003fd74(&g_bgm_sound_channel, NEXT() * 2); break;
        case 20: D_801B3390->pc++; func_0003FC40(&g_bgm_sound_channel, 0x35, 40); break;
        }
    } while (!paused);
update_cards:
    {
        s32 i;
        for (i = 0; i < 4; i++) {
            APPROACH(D_801B3390->cards[i].alpha, D_801B3390->cards[i].target_alpha);
            APPROACH(D_801B3390->cards[i].width, D_801B3390->cards[i].target_width);
        }
    }
    func_000fbf00((u8 *)D_801B3390);
    func_000fb854();
    if ((u32)D_8018F568 >= 0xA2A && D_8018F564 == 0)
        D_8018F568 = 0x908;
}
