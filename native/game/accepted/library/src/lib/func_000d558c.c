#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define SQUAD(base) (((ArmyOrgWorkspace *)(base))->squads[H(base, 0x18C)])
#define MEMBER(base) (SQUAD(base).members[H(base, 0x19A)])

extern u8 D_801939D5;
void func_000b4a70(s32 message);
void func_000BA2C0(s32 type, s32 mode);
void func_000b8a94(void);
s32 func_000b94b0(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h);
void func_0009a8bc(s32 first, s32 window, u8 alternate);
void func_000a0560(s32 first, s32 window, u8 alternate);
void func_000b9234(s32 id);
s32 func_000bfeec(u8 squad, u16 checks, u8 mode);
void func_000b1f24(u8 first, u8 second);
void func_000bc828(s32 clear, s32 set);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b89ec(void);
u8 *func_000b8e70(s32 id);
void func_000b4700(s16 *x, s16 *y, s16 *right, s16 *bottom);
void func_000b90e4(u8 *slot, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 right, s32 bottom);
void func_000c8afc(s32 squad);
s32 func_000b246c(void);
void func_000c8438(u8 squad);
void func_000c4a40(void *buffer, s32 mode);
u8 func_000c27bc(u8 *message);
void func_000b7b5c(s32 squad, s32 from, s32 to);
void func_000b4bb8(void);

static inline void inspect_member(u8 *menu)
{
    if (H(menu, 0x18C) >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        func_000c4a40(menu + 0x610, 10);
        func_000ae30c(13, 1, 0);
    }
}

void func_000d558c(void)
{
    u8 *menu = WORK;
    s16 phase = PHASE(menu);
    s16 x, y, right, bottom;
    u8 message;
    u16 buttons;
    switch (phase) {
    case 0:
        PHASE(menu)++;
        func_000b4a70(0x5000E);
        break;
    case 1: {
        u8 *active;
        s16 position;
        menu[0x14D] = 2;
        active = WORK;
        H(menu, 0x136) = 12;
        H(active, 0x130) = 12;
        H(active, 0xA4) |= 0x1000;
        func_000BA2C0(0, 3);
        {
            u8 *cursor;
            cursor = WORK;
            position = H(cursor, 0x186);
            if (position > 0 && (s16)(position % 2) == 1) {
                H(cursor, 0x186) = position - 1;
            }
        }
        WORK[0x97] = 1;
        PHASE(WORK)++;
    }
        /* fall through */
    case 2:
        func_000b8a94();
        func_000b94b0(0x12, 10, func_0009a8bc, 24, 169, 180, 224);
        PHASE(WORK)++;
        /* fall through */
    case 3:
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        func_000ae30c(10, 0, 0);
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (H(menu, 0x18C) < 0x80) {
                D_801939D5 = H(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                func_000ae30c(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            H(WORK, 0xA4) &= ~0x1000;
            func_000b9234(0x12);
            PHASE(WORK) = 99;
            func_000ae30c(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (func_000bfeec((u8)H(menu, 0x18C), 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
                    func_000b4a70(0x50003);
                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            func_000b1f24(0, 0);
        }
        break;
    case 5:
        func_000bc828(0x80, 2);
        WORK[0x9A] = 0;
        H(WORK, 0x19A) = 4;
        H(WORK, 0x18A) = MEMBER(WORK);
        func_000b876c(282, 180, 1);
        {
            u8 *effect = WORK;
            u8 *display;
            u8 enabled = 1;
            effect[0x10B9] = enabled;
            display = WORK;
            *(s32 *)(effect + 0x10BC) = 777;
            H(effect, 0x10C6) = 1;
            display[0x10B8] = 0;
            WORK[0xA2] = enabled;
        }
        func_000b89ec();
        PHASE(WORK)++;
        func_000ae30c(10, 0, 3);
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_member(menu);
        } else if (buttons & 0x4000) {
            u8 *slot;
            army_org_play_sound_effect(1);
            slot = func_000b8e70(0);
            WORK[0x14D] = 2;
            func_000b876c(0, 0, 0);
            func_000b4700(&x, &y, &right, &bottom);
            func_000b9234(2);
            func_000b90e4(slot, func_000a0560, x, y, right, bottom);
            H(WORK, 0x10C6) = 0;
            PHASE(WORK) = 3;
            func_000ae30c(10, 0, 1);
        } else if (buttons & 0x8000) {
            switch (func_000bfeec((u8)H(menu, 0x18C), 8, 0)) {
            case -1:
                if (MEMBER(WORK) == ARMY_ORG_EMPTY_SLOT) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(6);
                    {
                        u8 *current = WORK;
                        H(current, 0x18A) = MEMBER(current);
                        H(current, 0x19C) = H(current, 0x19A);
                        current[0x9A] = 1;
                    }
                    func_000b876c(0, 0, 0);
                    PHASE(WORK)++;
                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            func_000c8afc(H(menu, 0x18C));
            if (func_000b246c() < 0) {
                func_000b1f24(0, 1);
                func_000c8438((u8)H(WORK, 0x18C));
                if (H(WORK, 0x18C) >= 0x80) {
                    H(WORK, 0x18A) = ARMY_ORG_EMPTY_SLOT;
                } else {
                    H(WORK, 0x18A) = MEMBER(WORK);
                }
            }
        }
        break;
    case 7:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_member(menu);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK[0x9A] = 0;
            func_000b876c(282, 180, 1);
            PHASE(WORK)--;
        } else if (buttons & 0x8000) {
            message = 0;
            if (!func_000c27bc(&message)) {
                if (!message) {
                    army_org_play_sound_effect(7);
                } else {
                    func_000b4a70(0x40000 | message);
                }
            } else {
                army_org_play_sound_effect(0);
                func_000b7b5c(H(WORK, 0x18C), H(WORK, 0x19C), H(WORK, 0x19A));
                WORK[0x9A] = 0;
                func_000b876c(282, 180, 1);
                PHASE(WORK)--;
            }
        } else {
            func_000c8afc(H(menu, 0x18C));
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
