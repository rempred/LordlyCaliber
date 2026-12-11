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
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void func_000b8a94(void);
s32 func_000b94b0(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h);
void func_0009a8bc(s32 first, s32 window, u8 alternate);
void func_000b9234(s32 id);
s32 func_000bfeec(u8 squad, u16 checks, u8 mode);
void func_000b1f24(u8 first, u8 second);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000c8afc(s32 squad);
s32 func_000b246c(void);
void func_000c8438(u8 squad);
void func_000c4a40(void *buffer, s32 mode);
void func_000b4bb8(void);

u16 func_000c0a30(u8 list, u16 checks, u8 mode);
s32 army_org_find_squad_legion(s32 squad);
u16 func_000bacec(void);
struct ListMenu;
void func_000ba790(struct ListMenu *menu);

void func_000bc828(s32 clear, s32 set);
void func_000c8858(u16 squad);
void func_000b89ec(void);
void func_000d43d4(void);
void func_000a0560(s32 first, s32 window, u8 alternate);
u8 *func_000b8e70(s32 id);
void func_000b4700(s16 *x, s16 *y, s16 *right, s16 *bottom);
void func_000b90e4(u8 *slot, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 right, s32 bottom);
u8 func_000c27bc(u8 *message);
void func_000b7c7c(u16 squad, u16 slot, u16 replacement);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
s32 func_000b3448(u16 squad);
void func_000b851c(u16 squad);
void func_000b6eac(u8 *row);
void func_000badd4(void);

void func_000d4400(void)
{
    u16 buttons;
    s16 left, top, right, bottom;
    u8 message;
    s16 saved_left, saved_top, saved_right, saved_bottom;
    u8 *window;
    u16 legion_id;
    u8 warned;
    ArmyOrgLegion *legion;

    switch (PHASE(WORK)) {
    case 0:
        PHASE(WORK)++;
        func_000b4a70(0x5000C);
        break;
    case 1: {
        u8 *menu = WORK;
        u8 *active;
        s16 position;

        menu[0x14D] = 2;
        active = WORK;
        H(menu, 0x136) = 12;
        H(active, 0x130) = 12;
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
        func_000ae30c(10, 0, 0);
        break;
    case 3:
        func_000c0a30(1, 9, 0);
        PHASE(WORK)++;
        break;
    case 4: {
        u8 *menu;
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            menu = WORK;
            if (H(menu, 0x18C) < 0x80) {
                D_801939D5 = H(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                func_000ae30c(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000bc828(0x80, 2);
            func_000b9234(0x12);
            PHASE(WORK) = 99;
            func_000ae30c(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (func_000bfeec((u8)H(WORK, 0x18C), 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
                    func_000b4a70(0x50002);
                }
                break;
            case 1:
                func_000b4a70(0x40056);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            func_000b1f24(0, 0);
        }
        break;
    }
    case 5: {
        u8 *active = WORK, *input, *effect;

        active[0x9C] = 1;
        input = WORK;
        H(active, 0x19A) = 4;
        input[0x9A] = 1;
        H(WORK, 0xA4) |= 0x200;
        func_000b876c(282, 180, 1);
        effect = WORK;
        effect[0x10B9] = 2;
        effect = WORK;
        *(s32 *)(effect + 0x10BC) = 777;
        H(effect, 0x10C6) = 1;
        func_000c8858(H(effect, 0x18C));
        WORK[0xA2] = 1;
        func_000b89ec();
        *(void (**)(void))(WORK + 0x128) = func_000d43d4;
        PHASE(WORK)++;
        func_000ae30c(10, 0, 2);
        break;
    }
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            func_000c4a40(WORK + 0x610, 10);
            func_000ae30c(13, 1, 0);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK[0x9A] = 0;
            func_000b876c(0, 0, 0);
            H(WORK, 0x10C6) = 0;
            WORK[0x14D] = 2;
            window = func_000b8e70(0);
            func_000b4700(&left, &top, &right, &bottom);
            func_000b9234(2);
            func_000b90e4(window, func_000a0560, left, top, right, bottom);
            H(WORK, 0x182) = 3;
            PHASE(WORK) = 3;
            func_000ae30c(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (func_000bfeec(H(WORK, 0x18C), 9, 0)) {
            case -1:
                message = 0;
                if (!func_000c27bc(&message)) {
                    if (message) {
                        func_000b4a70(message | 0x40000);
                    } else {
                        army_org_play_sound_effect(7);
                    }
                } else {
                    PHASE(WORK)++;
                }
                break;
            case 1:
                func_000b4a70(0x40056);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            func_000c8afc(H(WORK, 0x18C));
            if (func_000b246c() < 0) {
                func_000b1f24(0, 1);
                func_000c8438(H(WORK, 0x18C));
                if (H(WORK, 0x18C) >= 0x80) {
                    H(WORK, 0x18A) = ARMY_ORG_EMPTY_SLOT;
                } else {
                    H(WORK, 0x18A) = MEMBER(WORK);
                }
            }
        }
        break;

    case 7: {
        u8 *menu = WORK;
        u16 squad = H(menu, 0x18C);
        ArmyOrgSquad *row = &((ArmyOrgWorkspace *)menu)->squads[squad];
        u8 leader = row->members[row->leader];
        u8 member = row->members[H(menu, 0x19A)];

        warned = 0;
        if (leader == member) {
            if (row->flags & 8) {
                u8 assigned_legion = (u8)army_org_find_squad_legion((u8)squad);
                if (ARMY_ORG_WORKSPACE->legions[assigned_legion].squads[0] == H(WORK, 0x18C)) {
                    PHASE(WORK)++;
                    func_000b4a70(0x4002B);
                    warned++;
                }
            }
            if (!warned) {
                PHASE(WORK)++;
                func_000b4a70(0x4002C);
            }
        } else {
            if (member >= 100 && (u8)army_org_is_legion_commander_squad((u8)squad)) {
                u8 *current = WORK;
                u8 count = ((ArmyOrgWorkspace *)current)->legions[(u8)army_org_find_squad_legion((u8)H(current, 0x18C))].count;
                if (count == army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1) {
                    PHASE(WORK)++;
                    func_000b4a70(0x40054);
                    break;
                }
            }
            army_org_play_sound_effect(0);
            legion_id = 0;
            warned = 0;
            if (SQUAD(WORK).flags & 8) {
                warned++;
                legion_id = (u8)army_org_find_squad_legion((u8)H(WORK, 0x18C));
            }
            func_000b7c7c(H(WORK, 0x18C), H(WORK, 0x19A), 0);
            if (warned) {
                ArmyOrgLegion *legion;
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                legion->field_0A = func_000bd26c(legion_id);
                legion->field_0B = func_000bd318(legion_id);
                legion->capacity = army_org_count_squad_soldier_slots(legion->squads[0]) + 1;
            }
            if (!func_000b3448(H(WORK, 0x18C))) {
                func_000b851c(H(WORK, 0x18C));
                func_000bacec();
                func_000ba790((struct ListMenu *)(WORK + 0x134));
                WORK[0x9A] = 0;
                H(WORK, 0x10C6) = 0;
                PHASE(WORK) = 3;
            } else {
                PHASE(WORK)--;
            }
        }
        break;
    }
    case 8:
        if (!WORK[0x9B]) {
            u8 *menu;
            func_000b7c7c(H(WORK, 0x18C), H(WORK, 0x19A), 0);
            if (func_000b3448(H(WORK, 0x18C)) && (u8)army_org_is_legion_commander_squad((u8)H(WORK, 0x18C))) {
                legion_id = (u8)army_org_find_squad_legion((u8)H(WORK, 0x18C));
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                if (army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1 < legion->count) {
                    legion->capacity = army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1;
                    func_000b6eac((u8 *)legion);
                    legion->field_0A = func_000bd26c(legion_id);
                    legion->field_0B = func_000bd318(legion_id);
                    func_000bacec();
                }
            }
            army_org_compact_squad_order();
            army_org_compact_legion_order();
            func_000badd4();
            func_000bacec();
            func_000ba790((struct ListMenu *)(WORK + 0x134));
            {
                u8 *display, *current;
                u16 top;

                menu = WORK;
                top = H(menu, 0x13A);
                menu[0x9A] = 0;
                display = WORK;
                H(menu, 0x184) = top;
                display[0x14D] = 2;
                current = WORK;
                H(display, 0x10C6) = 0;
                H(current, 0x130) = 12;
                current[0x97] = 1;
            }
            window = func_000b8e70(0);
            func_000b4700(&saved_left, &saved_top, &saved_right, &saved_bottom);
            func_000b9234(2);
            func_000b90e4(window, func_000a0560, saved_left, saved_top, saved_right, saved_bottom);
            func_000b876c(0, 0, 0);
            PHASE(WORK) = 3;
            func_000ae30c(10, 0, 0);
        } else {
            PHASE(WORK) = 6;
        }
        break;
    case 99:
        H(WORK, 0xA4) &= ~0x200;
        func_000b4bb8();
        break;
    }
}

