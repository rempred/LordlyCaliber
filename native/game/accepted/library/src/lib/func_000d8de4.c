#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define LEGION(base) (((ArmyOrgWorkspace *)(base))->legions[H(base, 0x18E)])

extern u8 D_801939D5, D_801939D6;
void func_000b1f00(void);
void func_000b1f4c(s32 type, u8 mode, u8 selection);
s32 func_000b246c(void);
void func_000b4a70(s32 message);
void func_000b4bb8(void);
void func_000b7164(u16 legion);
void func_000b726c(u16 legion, u16 slot);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b8a94(void);
void func_000b8bf0(void);
u8 *func_000b8e70(s32 id);
void func_000BA2C0(s32 type, s32 mode);
struct ListMenu;
void func_000ba790(struct ListMenu *menu);
u16 func_000bacec(void);
void func_000badd4(void);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
u8 func_000bea90(u8 legion);
u16 func_000c4380(void);
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void func_000c4a40(void *buffer, s32 mode);
void func_000c8c60(u16 legion);

static inline void open_legion_list(u8 *menu)
{
    u8 *active;

    menu[0x14D] = 0;
    active = WORK;
    H(menu, 0x136) = 8;
    H(active, 0x130) = 8;
    func_000BA2C0(0, 4);
    WORK[0x609] = 3;
}

void func_000d8de4(void)
{
    u8 *menu = WORK;
    ArmyOrgLegion *legion;
    u16 buttons;
    u16 squad;

    switch (PHASE(menu)) {
    case 0:
        if (((ArmyOrgWorkspace *)menu)->legion_count == 0) {
            PHASE(menu) = 99;
            func_000b4a70(0x4000A);
        } else {
            PHASE(menu)++;
            func_000b4a70(0x50013);
        }
        break;
    case 1:
        open_legion_list(menu);
        PHASE(WORK) = 3;
        goto show_legions;
    case 2:
        open_legion_list(menu);
        func_000c4380();
        func_000b8bf0();
        PHASE(WORK) = 4;
        func_000ae30c(10, 0, 0);
        break;
    case 3:
show_legions:
        func_000c4380();
        if (!func_000b8e70(0)) {
            func_000b8a94();
        }
        PHASE(WORK)++;
        func_000ae30c(10, 0, 0);
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            D_801939D6 = H(menu, 0x18E);
            func_000c4a40(menu + 0x610, 4);
            func_000ae30c(13, 1, 0);
        } else if (buttons & 0x8000) {
            if (LEGION(menu).flags & 0x10) {
                func_000b4a70(0x4005C);
            } else {
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
                    func_000b4a70(0x50007);
                }
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000b4bb8();
        } else {
            func_000b1f00();
        }
        break;
    case 5:
        {
            u8 *active;
            u16 old_mode, position;
            old_mode = menu[0x14D];
            menu[0x14D] = 2;
            position = H(menu, 0x13A);
            active = WORK;
            H(menu, 0x140) = old_mode;
            H(menu, 0x13C) = position;
            H(active, 0x198) = 0;
        }
        func_000b8bf0();
        func_000b876c(32, 180, 1);
        PHASE(WORK)++;
        func_000ae30c(10, 0, 0);
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            squad = LEGION(menu).squads[H(menu, 0x198)];
            if (squad >= 0x80) {
                army_org_play_sound_effect(7);
            } else {
                H(menu, 0x18C) = squad;
                D_801939D5 = squad;
                func_000c4a40(menu + 0x610, 2);
                func_000ae30c(13, 1, 0);
            }
        } else if (buttons & 0x8000) {
            if (LEGION(menu).flags & 0x10) {
                func_000b4a70(0x4005C);
            } else {
                if (!H(menu, 0x198)) {
                    if (func_000bea90(LEGION(menu).squads[0])) {
                        func_000b4a70(0x4004A);
                        break;
                    }
                    if (!H(WORK, 0x198)) {
                        PHASE(WORK)++;
                        func_000b4a70(0x6001C);
                        break;
                    }
                }
                legion = &LEGION(WORK);
                if (legion->squads[H(WORK, 0x198)] == ARMY_ORG_EMPTY_SLOT) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(0);
                }
                func_000b726c(H(WORK, 0x18E), H(WORK, 0x198));
                legion->field_0A = func_000bd26c(H(WORK, 0x18E));
                legion->field_0B = func_000bd318(H(WORK, 0x18E));
                func_000bacec();
                WORK[0x609] = 3;
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000b876c(0, 0, 0);
            {
                u8 *changed = WORK;
                u8 old_mode;
                old_mode = changed[0x14D];
                H(changed, 0x156) = 0;
                changed[0x14D] = 0;
                H(changed, 0x140) = old_mode;
            }
            func_000b8bf0();
            PHASE(WORK) = 3;
            func_000ae30c(10, 0, 0);
        } else {
            func_000c8c60(H(menu, 0x18E));
            if (func_000b246c() < 0) {
                WORK[0x14D] = 0;
                func_000b1f4c(0, 0, 1);
                WORK[0x14D] = 2;
            }
        }
        break;
    case 7:
        if (!menu[0x9B]) {
            func_000b7164(H(menu, 0x18E));
            func_000bacec();
            WORK[0x609] = 3;
            func_000b876c(0, 0, 0);
            if (ARMY_ORG_WORKSPACE->legion_count) {
                if (!LEGION(WORK).count) {
                    func_000ba790((struct ListMenu *)(WORK + 0x134));
                    H(WORK, 0x184) = H(WORK, 0x13A);
                }
                army_org_compact_squad_order();
                army_org_compact_legion_order();
                func_000badd4();
                func_000bacec();
                func_000ba790((struct ListMenu *)(WORK + 0x134));
                PHASE(WORK) = 2;
            } else {
                PHASE(WORK) = 99;
            }
        } else {
            PHASE(menu)--;
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
