#include "game/army_org.h"
#include "game/character_record.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, off) (*(u16 *)((base) + (off)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define SQUAD(base) (H(base, 0x18C))
#define SLOT(base) (H(base, 0x198))

extern u8 D_801939D4, D_801939D5;
void func_000da730(void);
void func_000b4a70(s32 message);
u16 func_000bcc28(void);
void func_000b8a94(void);
u16 func_000c4058(void);
void func_000b1f4c(s32 type, u8 mode, u8 selection);
void func_000bc828(s32 clear, s32 set);
int func_000bba9c(void *record);
void army_org_assign_squad_to_legion_slot(u16 legion, u16 squad, u16 slot);
u16 func_000c0a30(u8 list, u16 checks, u8 mode);
s32 func_000bfeec(u8 squad, u16 checks, u8 mode);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b1f00(void);
void func_000c4a40(void *buffer, s32 mode);
s32 func_000be820(u8 squad);
u8 func_000bea90(u8 legion);
u16 func_000c415c(void);
void func_000c8c60(u16 legion);
s32 func_000b246c(void);
void func_000b1f24(u8 x, u8 y);
void func_000b6eac(u8 *row);
u8 func_000da66c(void);
void army_org_commit_legion(u16 legion);
u16 func_000bacec(void);
void func_000badd4(void);
void func_000b745c(void);
void func_000da77c(void);
void func_000b4bb8(void);

static inline void inspect_squad(u8 *menu)
{
    if (SQUAD(menu) >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        D_801939D5 = SQUAD(menu);
        func_000c4a40(menu + 0x610, 2);
        func_000ae30c(13, 1, 0);
    }
}

void func_000d7a90(void)
{
    u8 *menu, *confirm;
    u8 allowed;
    u16 buttons, index;
    ArmyOrgSquad *squad;
    ArmyOrgLegion *legion;

    switch (PHASE(WORK)) {
    case 0:
        func_000da730();
        if (ARMY_ORG_WORKSPACE->legion_count >= 6) {
            PHASE(WORK) = 99;
            func_000b4a70(0x40006);
        } else if (!func_000bcc28()) {
            PHASE(WORK) = 99;
            func_000b4a70(0x40010);
        } else {
            PHASE(WORK)++;
            func_000b4a70(0x50005);
        }
        break;
    case 1:
        func_000da730();
        {
            u8 *cursor, *input, *phase_menu;
            u8 *menu, *current;

            menu = WORK;
            menu[0x609] = 3;
            cursor = WORK;
            H(menu, 0x136) = 36;
            H(menu, 0x150) = 0;
            H(menu, 0x142) = 0;
            H(menu, 0x13A) = 0;
            H(menu, 0x13C) = 0;
            H(menu, 0x138) = 3;
            H(menu, 0x134) = 3;
            H(menu, 0x13E) = 3;
            cursor[0x14D] = 0;
            current = WORK;
            current[0x9A] = 0;
            input = WORK;
            H(current, 0x130) = 36;
            SQUAD(current) = 0;
            H(current, 0x184) = 0;
            H(current, 0x182) = 3;
            input[0x97] = 1;
            phase_menu = WORK;
            H(input, 0x19A) = 0xFE;
            PHASE(phase_menu)++;
        }
        /* fall through */
    case 2:
        WORK[0x14D] = 2;
        func_000b8a94();
        PHASE(WORK)++;
        /* fall through */
    case 3:
        func_000c4058();
        func_000b1f4c(0, 0, 2);
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        /* fall through */
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000bc828(0x80, 2);
            H(WORK, 0x130) = 4;
            func_000da730();
            PHASE(WORK) = 99;
        } else if (buttons & 0x8000) {
            ArmyOrgSquad *squad;
            u8 leader;

            squad = &ARMY_ORG_WORKSPACE->squads[SQUAD(WORK)];
            leader = squad->members[squad->leader];
            if (squad->flags & 0x80) {
                if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                    func_000b4a70(0x4005F);
                } else if ((u8)func_000bba9c(&g_player_character_records[leader])) {
                    func_000b4a70(0x4004B);
                } else {
                    func_000b4a70(0x4007A);
                }
            } else {
                army_org_play_sound_effect(6);
                army_org_assign_squad_to_legion_slot(10, SQUAD(WORK), 0);
                func_000bc828(0x80, 2);
                func_000c0a30(1, 17, 1);
                SLOT(WORK) = 1;
                PHASE(WORK)++;
                func_000b4a70(0x50006);
            }
        } else {
            func_000b1f00();
        }
        break;
    case 5:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x8000) {
            switch (func_000bfeec(SQUAD(WORK), 25, 1)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK[0x14D] = 0;
                func_000b876c(282, 180, 1);
                WORK[0x9A] = 1;
                PHASE(WORK)++;
                break;
            case 1:
                func_000b4a70(0x4005F);
                break;
            case 5:
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 6:
                func_000b4a70(0x4007A);
                break;
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(WORK) = 98;
        } else {
            func_000b1f00();
        }
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x8000) {
            allowed = 0;
            switch (func_000bfeec(SQUAD(WORK), 25, 1)) {
            case -1:
                menu = WORK;
                legion = &((ArmyOrgWorkspace *)menu)->legions[10];
                if (!SLOT(menu)) {
                    if (!(u8)func_000be820(SQUAD(menu))) {
                        func_000b4a70(0x4003A);
                        break;
                    }
                    if (func_000bea90(legion->squads[0])) {
                        func_000b4a70(0x40049);
                        break;
                    }
                    if (army_org_count_squad_soldier_slots(SQUAD(WORK)) + 1 < legion->count) {
                        PHASE(WORK)++;
                        func_000b4a70(0x6001B);
                        break;
                    }
                    allowed++;
                } else {
                    if (func_000bea90(SQUAD(menu))) {
                        func_000b4a70(0x40049);
                        break;
                    }
                    if (legion->squads[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT && legion->capacity <= legion->count) {
                        func_000b4a70(0x40007);
                        break;
                    }
                    if (SLOT(WORK) >= 3 && ((u8 *)legion)[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT) {
                        func_000b4a70(0x40008);
                        break;
                    }
                    allowed++;
                }
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 1:
                func_000b4a70(0x4005F);
                break;
            case 5:
                func_000b4a70(0x40065);
                break;
            case 6:
                func_000b4a70(0x4007A);
                break;
            }
            if (allowed) {
                army_org_play_sound_effect(0);
                army_org_assign_squad_to_legion_slot(10, SQUAD(WORK), SLOT(WORK));
                WORK[0x9A] = 0;
                WORK[0x14D] = 2;
                func_000b876c(0, 0, 0);
                if (!func_000c415c()) {
                    PHASE(WORK) = 98;
                } else {
                    PHASE(WORK)--;
                }
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000b876c(0, 0, 0);
            WORK[0x9A] = 0;
            WORK[0x14D] = 2;
            PHASE(WORK)--;
        } else {
            func_000c8c60(10);
            if (func_000b246c() < 0) {
                func_000b1f24(0, 1);
            }
        }
        break;
    case 7:
        confirm = WORK;
        legion = &((ArmyOrgWorkspace *)confirm)->legions[10];
        if (!confirm[0x9B]) {
            army_org_assign_squad_to_legion_slot(10, SQUAD(confirm), SLOT(confirm));
            func_000b6eac((u8 *)legion);
            WORK[0x14D] = 2;
            PHASE(WORK) = 5;
            WORK[0x9A] = 0;
        } else {
            PHASE(confirm)--;
        }
        break;
    case 98:
        index = func_000da66c();
        army_org_commit_legion(index);
        func_000bacec();
        func_000badd4();
        H(WORK, 0x130) = 4;
        func_000da730();
        func_000bc828(0x80, 0);
        PHASE(WORK)++;
        {
            u8 selected_squad = ((ArmyOrgWorkspace *)(index * sizeof(ArmyOrgLegion) + (u32)WORK))->legions[0].squads[0];
            squad = &ARMY_ORG_WORKSPACE->squads[selected_squad];
        }
        D_801939D4 = squad->members[squad->leader];
        func_000b4a70(0x5001C);
        break;
    case 99:
        func_000b745c();
        func_000da77c();
        func_000b4bb8();
        break;
    }
}
