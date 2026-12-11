#include "game/army_org.h"
#include "game/character_record.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

extern u8 D_801939D1, D_801939D4, D_801939D5, D_801939D6;
void *resource_load_decompressed(u32 offset);
void *resource_free(void *ptr);
void func_000b1f00(void);
void func_000b1f4c(s32 effect, u8 mode, u8 selection);
void func_000b3438(void);
void func_000b4a70(s32 message);
void func_000b4bb8(void);
void func_000b8a94(void);
void func_000b9234(s32 id);
void func_000BA2C0(s32 type, s32 mode);
void func_000bc7e4(s32 flags, s32 mode);
s32 func_000c01dc(u8 member, u16 checks, u8 mode);
u16 func_000c0a30(u8 list, u16 checks, u8 mode);
void func_000c4a40(void *buffer, s32 flag);
void army_org_load_class_sprite(s32 class_id, s32 gray);

#define HALF(base, off) (*(u16 *)((base) + (off)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define STEP(base) (*(s16 *)((base) + 0x124))
#define SCALE(base) (*(float *)((base) + 0x24F8))
#define IMAGE(base) (*(void **)((base) + 0x64))

void func_000d110c(void)
{
    u8 *state = g_army_org_workspace;
    s16 member = HALF(state, 0x18A);
    u8 index = member;
    s16 phase = PHASE(state);
    CharacterRecord *record;
    void *image;
    u8 *display;

    switch (phase) {
    case 0:
        PHASE(state)++;
        func_000b4a70(0x5001A);
        break;
    case 1:
        state[0x14D] = 1;
        display = g_army_org_workspace;
        HALF(state, 0x136) = 14;
        HALF(display, 0x130) = 14;
        func_000BA2C0(0, 2);
        func_000b3438();
        PHASE(g_army_org_workspace)++;
        /* fall through */
    case 2:
        func_000c0a30(0, 0x1E0, 2);
        func_000b8a94();
        PHASE(g_army_org_workspace)++;
        func_000ae30c(10, 0, 0);
        break;
    case 3:
        *(s32 *)(state + 0x10AC) = 777;
        HALF(state, 0x10C4) = 1;
        func_000b1f4c(0, 0, 2);
        PHASE(g_army_org_workspace)++;
        break;
    case 4:
        record = &g_player_character_records[index].record;
        if (D_800E8100 & 0x1000) {
            if (member != ARMY_ORG_EMPTY_SLOT) {
                D_801939D4 = member;
                func_000c4a40(state + 0x610, 0);
                func_000ae30c(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            func_000bc7e4(0x80, 2);
            PHASE(g_army_org_workspace) = 99;
        } else if (D_800E8100 & 0x8000) {
            switch (func_000c01dc(index, 0x1E0, 2)) {
            case -1:
                g_army_org_workspace[0xA0] |= 0x80;
                army_org_play_sound_effect(6);
                PHASE(g_army_org_workspace)++;
                break;
            case 6: case 7:
                func_000b4a70(0x40042);
                break;
            case 9:
                army_org_play_sound_effect(7);
                army_org_load_class_sprite(record->primary_class_id, 0);
                func_000b4a70((record->primary_class_id - 0x51) | 0x1D0000);
                break;
            default:
                army_org_play_sound_effect(7);
            }
        } else {
            func_000b1f00();
        }
        break;
    case 5:
        state[0x609] = 0;
        func_000b9234(0);
        {
            u8 *loaded, *display_state, *animation;
            u16 flags;
            image = resource_load_decompressed(0x01DCBFC2);
            loaded = g_army_org_workspace;
            loaded[0x10A9] = 0;
            display_state = g_army_org_workspace;
            IMAGE(loaded) = image;
            flags = HALF(display_state, 0x130);
            display_state[0x5E5] = 0;
            animation = g_army_org_workspace;
            HALF(display_state, 0x10C4) = 0;
            HALF(display_state, 0x130) = flags | 0x400;
            SCALE(animation) = 0.1f;
            STEP(animation) = 0;
            PHASE(animation)++;
        }
        break;
    case 6:
        switch (STEP(state)) {
        case 0:
            SCALE(state) *= 1.19f;
            if (SCALE(state) > 5.0f) {
                resource_free(IMAGE(state));
                {
                    u8 *closing, *cleared;
                    closing = g_army_org_workspace;
                    closing[0x88] = 0;
                    cleared = g_army_org_workspace;
                    HALF(closing, 0x130) = 0;
                    STEP(cleared)++;
                }
            }
            break;
        case 1:
            if (((ArmyOrgWorkspace *)state)->members[member].flags & 0x20) {
                HALF(state, 0x18C) = ((ArmyOrgWorkspace *)state)->legions[HALF(state, 0x18E)].squads[HALF(state, 0x198)];
            }
            D_801939D4 = HALF(g_army_org_workspace, 0x18A);
            D_801939D5 = HALF(g_army_org_workspace, 0x18C);
            D_801939D6 = HALF(g_army_org_workspace, 0x18E);
            D_801939D1 = 3;
            HALF(g_army_org_workspace, 0x120) = 14;
            break;
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
