#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/character_record.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define SQUAD_ID(base) H(base, 0x18C)
#define LEGION_ID(base) H(base, 0x18E)
#define SLOT(base) H(base, 0x198)
#define SQUAD(base) (((ArmyOrgWorkspace *)(base))->squads[SQUAD_ID(base)])
#define LEGION(base) (((ArmyOrgWorkspace *)(base))->legions[LEGION_ID(base)])
#define PREVIEW(base) (((ArmyOrgWorkspace *)(base))->legions[10])

extern u8 D_801939D5, D_801939D6;
void func_000da730(void);
void func_000b4a70(s32 message);
void func_000BA2C0(s32 type, s32 mode);
void func_000b8a94(void);
u16 func_000c4380(void);
void func_000b1f00(void);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b8bf0(void);
u16 func_000c415c(void);
void func_000c4a40(void *buffer, s32 mode);
u8 func_000bea90(u8 squad);
int func_000bba9c(void *member);
void func_000da964(u16 legion);
void func_000bc828(s32 clear, s32 set);
void func_000b1f24(u8 x, u8 y);
s32 func_000b246c(void);
void func_000b1f4c(s32 kind, u8 mode, u8 selection);
s32 func_000be820(u8 squad);
void army_org_assign_squad_to_legion_slot(u16 legion, u16 squad, u16 slot);
void func_000c8c60(u16 legion);
void func_000b6eac(u8 *row);
void func_000b4bb8(void);

static inline void copy_legion(u8 *menu)
{
    memcpy(&LEGION(menu), &PREVIEW(menu), sizeof(ArmyOrgLegion));
}

static inline void inspect_squad(u8 *menu)
{
    if (SQUAD_ID(menu) >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        D_801939D5 = SQUAD_ID(menu);
        func_000c4a40(menu + 0x610, 2);
        func_000ae30c(13, 1, 0);
    }
}

static inline void resume_squad_list(void)
{
    func_000b876c(32, 180, 1);
    WORK[0x9A] = 0;
    WORK[0x14D] = 2;
    PHASE(WORK)--;
}

void func_000d830c(void)
{
    u8 *menu;
    u16 buttons, saved_legion;
    ArmyOrgSquad *squad;
    ArmyOrgLegion *legion;
    u8 allowed;

    switch (PHASE(WORK)) {
    case 0:
        func_000da730();
        if (!ARMY_ORG_WORKSPACE->legion_count) {
            PHASE(WORK) = 99;
            func_000b4a70(0x4000A);
        } else if (!ARMY_ORG_WORKSPACE->independent_squads) {
            PHASE(WORK) = 99;
            func_000b4a70(0x4004C);
        } else {
            PHASE(WORK)++;
            func_000b4a70(0x50012);
        }
        break;
    case 1: {
        u8 *view, *flags;

        H(WORK, 0x136) = 8;
        H(WORK, 0x156) = 0;
        func_000BA2C0(0, 4);
        WORK[0x14D] = 0;
        view = WORK;
        view[0x609] = 3;
        flags = WORK;
        H(view, 0x130) = 8;
        flags[0x9C] = 1;
        PHASE(WORK)++;
        break;
    }
    case 2:
        WORK[0x14D] = 0;
        func_000b8a94();
        PHASE(WORK)++;
        /* fall through */
    case 3:
        func_000c4380();
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u8 *view = WORK;
            D_801939D6 = LEGION_ID(view);
            func_000c4a40(view + 0x610, 4);
            func_000ae30c(13, 1, 0);
        } else if (buttons & 0x8000) {
            if (!(LEGION(WORK).flags & 0x80)) {
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                func_000b4a70(0x50006);
            } else {
                func_000b4a70(0x4005B);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000b4bb8();
        } else {
            func_000b1f00();
        }
        break;
    case 5: {
        u8 *footer;
        u8 *saved, *list, *display, *input;
        u16 previous_top;
        u8 prior_mode;

        saved = WORK;
        saved[0x16D] = saved[0x14D];
        list = WORK;
        H(saved, 0x156) = H(saved, 0x136);
        H(list, 0x15A) = H(saved, 0x13A);
        H(list, 0x154) = H(list, 0x158) = H(saved, 0x134);
        memcpy(&LEGION(list), &PREVIEW(list), sizeof(ArmyOrgLegion));
        H(WORK, 0x136) = 36;
        func_000BA2C0(0, 3);
        display = WORK;
        previous_top = H(saved, 0x13A);
        display[0x609] = 3;
        input = WORK;
        H(display, 0x184) = previous_top;
        H(display, 0x130) = 36;
        H(saved, 0x13E) = H(input, 0x154);
        prior_mode = input[0x16D];
        saved[0x14D] = 2;
        footer = WORK;
        H(saved, 0x140) = prior_mode;
        H(saved, 0x13C) = H(footer, 0x15A);
        H(footer, 0x19A) = 0xFE;
        SLOT(footer) = 0;
        footer[0x97] = 1;
        func_000b876c(32, 180, 1);
        func_000b8bf0();
        PHASE(WORK)++;
    }
        /* fall through */
    case 6:
        func_000c415c();
        PHASE(WORK)++;
        func_000ae30c(10, 0, 0);
        break;
    case 7:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_squad(WORK);
        } else if (buttons & 0x8000) {
            if (LEGION(WORK).flags & 0x10) {
                func_000b4a70(0x4005B);
            } else if (SQUAD(WORK).flags & 2) {
                army_org_play_sound_effect(7);
            } else if (func_000bea90(SQUAD_ID(WORK))) {
                func_000b4a70(0x40049);
            } else {
                u8 *view = WORK;
                u16 squad_id = SQUAD_ID(view);
                s32 offset = squad_id * sizeof(ArmyOrgSquad);
                ArmyOrgSquad *selected;

                if (((ArmyOrgWorkspace *)(view + offset))->squads[0].flags & 0x10) {
                    func_000b4a70(0x4005F);
                } else {
                    selected = &((ArmyOrgWorkspace *)view)->squads[squad_id];
                    if (!(u8)func_000bba9c(&g_player_character_records[selected->members[selected->leader]])) {
                        func_000b4a70(0x4007A);
                    } else {
                        army_org_play_sound_effect(6);
                        func_000b876c(282, 180, 1);
                        WORK[0x14D] = 0;
                        WORK[0x9A] = 1;
                        PHASE(WORK)++;
                    }
                }
            }
        } else if (buttons & 0x4000) {
            u8 *view, *cursor;
            u8 previous_mode;
            u16 previous_position;
            u16 previous_top;
            u16 restored_top;

            memcpy(&PREVIEW(WORK), &LEGION(WORK), sizeof(ArmyOrgLegion));
            func_000da964(LEGION_ID(WORK));
            func_000bc828(0x80, 0);
            func_000da730();
            army_org_play_sound_effect(1);
            view = WORK;
            previous_mode = view[0x14D];
            previous_position = H(view, 0x134);
            previous_top = H(view, 0x13A);
            view[0x609] = 3;
            view[0x14D] = 0;
            cursor = WORK;
            H(view, 0x136) = 8;
            H(view, 0x130) = 8;
            H(view, 0x13E) = previous_position;
            H(view, 0x140) = previous_mode;
            H(view, 0x13C) = previous_top;
            H(cursor, 0x138) = 4;
            H(cursor, 0x134) = 4;
            H(cursor, 0x182) = 4;
            H(cursor, 0x1A2) = H(cursor, 0x19A);
            H(cursor, 0x13A) = H(cursor, 0x15A);
            restored_top = H(view, 0x13A);
            H(cursor, 0x156) = 0;
            cursor[0x97] = 0;
            H(cursor, 0x184) = restored_top;
            func_000b876c(0, 0, 0);
            func_000b8bf0();
            if (!ARMY_ORG_WORKSPACE->independent_squads) {
                PHASE(WORK) = 99;
            } else {
                PHASE(WORK) = 3;
            }
        } else {
            func_000b1f24(0, 0);
            if (func_000b246c() < 0) {
                saved_legion = LEGION_ID(WORK);
                func_000b1f4c(1, 0, 1);
                if (saved_legion != LEGION_ID(WORK)) {
                    copy_legion(WORK);
                    func_000da964(saved_legion);
                    func_000bc828(0x80, 0);
                    func_000c4380();
                    func_000c415c();
                }
            }
        }
        break;
    case 8:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_squad(WORK);
        } else if (buttons & 0x8000) {
            menu = WORK;
            legion = &PREVIEW(menu);
            squad = &SQUAD(menu);
            allowed = 0;
            if (SQUAD(menu).flags & 2) {
                func_000b4a70(0x40065);
            } else if (func_000bea90(SQUAD_ID(menu))) {
                func_000b4a70(0x40049);
            } else if (SQUAD(WORK).flags & 0x10) {
                func_000b4a70(0x4005F);
            } else if (!(u8)func_000bba9c(&g_player_character_records[squad->members[squad->leader]])) {
                func_000b4a70(0x4007A);
            } else if (SLOT(WORK) && legion->squads[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT && legion->capacity <= legion->count) {
                func_000b4a70(0x40007);
            } else if (SLOT(WORK) >= 3 && ((u8 *)legion)[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT) {
                func_000b4a70(0x40008);
            } else if (!SLOT(WORK)) {
                if (!(u8)func_000be820(SQUAD_ID(WORK))) {
                    func_000b4a70(0x4004B);
                } else if (func_000bea90(legion->squads[0])) {
                    func_000b4a70(0x40049);
                } else if (army_org_count_squad_soldier_slots(SQUAD_ID(WORK)) + 1 < legion->count) {
                    PHASE(WORK) = 9;
                    func_000b4a70(0x6001B);
                } else {
                    allowed++;
                }
            } else {
                allowed++;
            }
            if (allowed) {
                army_org_play_sound_effect(0);
                army_org_assign_squad_to_legion_slot(LEGION_ID(WORK), SQUAD_ID(WORK), SLOT(WORK));
                copy_legion(WORK);
                resume_squad_list();
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            resume_squad_list();
        } else {
            func_000c8c60(10);
            if (func_000b246c() < 0) {
                func_000b1f24(0, 1);
            }
        }
        break;
    case 9:
        if (!WORK[0x9B]) {
            legion = &LEGION(WORK);
            army_org_assign_squad_to_legion_slot(LEGION_ID(WORK), SQUAD_ID(WORK), SLOT(WORK));
            func_000b6eac((u8 *)legion);
            copy_legion(WORK);
            PHASE(WORK) = 6;
            WORK[0x9A] = 0;
        } else {
            PHASE(WORK) = 8;
        }
        break;
    case 99:
        if (PREVIEW(WORK).squads[0] != ARMY_ORG_EMPTY_SLOT) {
            func_000da964(LEGION_ID(WORK));
            func_000bc828(0x80, 0);
            func_000da730();
        }
        func_000b4bb8();
        break;
    }
}

