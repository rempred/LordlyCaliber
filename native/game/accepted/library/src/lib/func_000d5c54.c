#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

extern u8 D_801939D5;
void func_000b1f00(void);
void func_000b1f24(u8 first, u8 second);
s32 func_000b246c(void);
void func_000b4a50(s32 message, u8 mode);
void func_000b4a70(s32 message);
void func_000b4bb8(void);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b8a94(void);
void func_000b9234(s32 id);
void func_0009e580(s32 first, s32 window, u8 alternate);
s32 func_000b93d4(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h, s16 tx, s16 ty, s16 tw, s16 th);
void func_000BA2C0(s32 type, s32 mode);
s32 func_000bfeec(u8 squad, u16 checks, u8 mode);
void func_000c4a40(void *buffer, s32 mode);
u16 func_000c8d28(s16 *selection);

#define HALF(base, off) (*(u16 *)((base) + (off)))
#define SIGNED_HALF(base, off) (*(s16 *)((base) + (off)))
#define PHASE(base) SIGNED_HALF(base, 0x122)

void func_000d5c54(void)
{
    u8 *menu = g_army_org_workspace;
    s16 phase = PHASE(menu);
    u8 *active;
    ArmyOrgSquad *squad;
    ArmyOrgListCursor *cursor;
    s16 position;
    u16 buttons;

    switch (phase) {
    case 0:
        PHASE(menu)++;
        func_000b4a70(0x50010);
        break;
    case 1: {
            u8 *window_state;
            menu[0x14D] = 2;
            window_state = g_army_org_workspace;
            HALF(menu, 0x136) = 12;
            HALF(window_state, 0x130) = 12;
            func_000BA2C0(0, 3);

            {
                u8 *cursor_state;
                cursor_state = g_army_org_workspace;
                position = SIGNED_HALF(cursor_state, 0x186);
                if (position > 0 && (s16)(position % 2) == 1) {
                    SIGNED_HALF(cursor_state, 0x186) = position - 1;
                }

            }
            PHASE(g_army_org_workspace)++;
        }
        /* fall through */
    case 2:
        func_000b8a94();
        PHASE(g_army_org_workspace)++;
        func_000ae30c(10, 0, 0);
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (HALF(menu, 0x18C) < 0x80) {
                D_801939D5 = HALF(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                func_000ae30c(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(g_army_org_workspace) = 99;
        } else if (buttons & 0x8000) {
            switch (func_000bfeec((u8)HALF(menu, 0x18C), 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                active = g_army_org_workspace;
                squad = &((ArmyOrgWorkspace *)active)->squads[HALF(active, 0x18C)];
                active[0x97] = 1;
                func_000b876c(282, 180, 1);
                cursor = (ArmyOrgListCursor *)(g_army_org_workspace + 0x1BDA);
                cursor->position = squad->field_1E;
                cursor->visible_count = 4;
                cursor->first_visible = 0;
                cursor->last_index = 3;
                func_000b93d4(0x400, 10, func_0009e580, 24, 64, 32, 72, 24, 64, 116, 138);
                {
                    u8 *notice;
                    notice = g_army_org_workspace;
                    PHASE(notice)++;
                    if (notice[0x9E]) {
                        notice[0x9E] = 0;
                        func_000b4a50(0x50029, 1);
                    } else {
                        func_000ae30c(10, 0, 0);
                    }

                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            func_000b1f00();
        }
        break;
    case 4:
        squad = &((ArmyOrgWorkspace *)menu)->squads[HALF(menu, 0x18C)];
        switch (func_000c8d28((s16 *)(menu + 0x1BDA))) {
        case 1:
            if (HALF(g_army_org_workspace, 0x18C) < 0x80) {
                army_org_play_sound_effect(0);
                g_army_org_workspace[0x60B] = 9;
                squad->field_1E = HALF(menu, 0x1BDA);
            } else {
                army_org_play_sound_effect(7);
            }
            break;
        case 2:
            army_org_play_sound_effect(1);
            func_000b9234(0x400);
            g_army_org_workspace[0x97] = 0;
            func_000b876c(0, 0, 0);
            PHASE(g_army_org_workspace)--;
            func_000ae30c(10, 0, 0);
            break;
        case 3:
            if (HALF(g_army_org_workspace, 0x18C) >= 0x80) {
                army_org_play_sound_effect(7);
            } else {
                army_org_play_sound_effect(16);
                func_000b4a70(SIGNED_HALF(menu, 0x1BDA) | 0x180000);
            }
            break;
        default:
            if (func_000b246c() < 0) {
                func_000b1f24(0, 1);
            }
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
