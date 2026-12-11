#include "game/army_org_selection_list.h"
#include "game/character_record.h"

extern u16 D_800E8100;
struct ListMenu;
void func_000BA2C0(s32 slot, s32 selection);
void func_000b48f0(s32 key, s32 side, s32 mode);
void func_000b8a94(void);
void army_org_play_sound_effect(s32 sound);
u16 func_000c3f50(u16 squad);
void func_000b1f00(void);
s32 func_000bea34(u8 member);
s32 army_org_find_squad_legion(s32 squad);
u8 class_get_leadership(s32 primary, s32 secondary);
void func_000b7910(u16 squad, u16 slot);
void func_000bc7e4(s32 clear, s32 set);
void func_000b8bf0(void);
void func_000c8afc(s32 squad);
void func_000b7164(u16 legion);
u16 func_000bacec(void);
void func_000ba790(struct ListMenu *list);
void func_000b4bb8(void);

#define SELECTION ((ArmyOrgListWorkspace *)g_army_org_workspace)
#define FIELD(type, offset) (*(type *)(g_army_org_workspace + (offset)))
#define PHASE FIELD(s16, 0x122)

static inline void show_org_message(s32 key)
{
    u8 *state = g_army_org_workspace;
    s32 flag;

    if (!state[0x98] || state[0x99] == 1) {
        flag = 1;
    } else {
        flag = 0;
    }
    func_000b48f0(key, flag, 1);
}

void func_000b6288(void)
{
    ArmyOrgSquad *squad;
    u8 member;
    u8 leader;
    s32 squad_index;
    u8 *workspace = g_army_org_workspace;

    switch (*(s16 *)(workspace + 0x122)) {
    case 0:
        ((ArmyOrgListWorkspace *)workspace)->selection.lists[0].mode = 2;
        ((ArmyOrgListWorkspace *)workspace)->selection.lists[0].active = 12;
        FIELD(u16, 0x130) = 12;
        func_000BA2C0(0, 3);
        FIELD(u8, 0x609) = 0;
        PHASE++;
        show_org_message(0x5000D);
        break;
    case 1:
        func_000b8a94();
        PHASE++;
        /* fall through */
    case 2:
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE = 99;
        } else if (D_800E8100 & 0x8000) {
            if (SELECTION->selection.squad < 0x80) {
                army_org_play_sound_effect(6);
                {
                    u8 *selection = g_army_org_workspace;
                    u8 *cursor;
                    ArmyOrgListWorkspace *list;

                    selection[0x9A] = 1;
                    cursor = g_army_org_workspace;
                    *(u16 *)(selection + 0x182) = 6;
                    cursor[0x10B9] = 5;
                    list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                    *(s32 *)(cursor + 0x10BC) = 0x309;
                    *(s32 *)(cursor + 0x10B4) = 0;
                    *(u16 *)(cursor + 0x10C6) = 1;
                    list->selection.formation_slot = 0;
                    func_000c3f50(list->selection.squad);
                }
                SELECTION->selection.lists[0].mode = 1;
                PHASE++;
                if (FIELD(u8, 0x9E)) {
                    FIELD(u8, 0x9E) = 0;
                    show_org_message(0x50000);
                }
            }
        } else {
            func_000b1f00();
        }
        break;
    case 3:
        if (D_800E8100 & 0x8000) {
            squad_index = SELECTION->selection.squad;
            squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
            leader = squad->members[ARMY_ORG_WORKSPACE->squads[squad_index].leader];
            member = squad->members[SELECTION->selection.formation_slot];
            if (member != ARMY_ORG_EMPTY_SLOT) {
                if ((u8)func_000bea34(leader)) {
                    show_org_message(0x4001D);
                    break;
                }
            } else {
                army_org_play_sound_effect(7);
                break;
            }
            if (ARMY_ORG_WORKSPACE->members[member].flags & 0x80) {
                show_org_message(0x4000F);
            } else {
                if ((squad->flags & ARMY_ORG_FLAG_ASSIGNED) &&
                    ARMY_ORG_WORKSPACE->legions[(u8)army_org_find_squad_legion((u8)SELECTION->selection.squad)].squads[0] ==
                        SELECTION->selection.squad) {

                    if (class_get_leadership(g_player_character_records[member].record.primary_class_id,
                                             g_player_character_records[member].record.secondary_class_id) != 2) {
                        PHASE++;
                        show_org_message(0x6002A);
                        break;
                    }
                }
                army_org_play_sound_effect(0);
                func_000b7910(SELECTION->selection.squad, SELECTION->selection.formation_slot);
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            func_000bc7e4(0x80, 2);
            {
                u8 *selection = g_army_org_workspace;
                ArmyOrgListWorkspace *list;

                selection[0x9A] = 0;
                list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                *(u16 *)(selection + 0x182) = 3;
                list->selection.lists[0].mode = 2;
            }
            func_000b8bf0();
            FIELD(u16, 0x10C6) = 0;
            PHASE--;
        } else {
            func_000c8afc(SELECTION->selection.squad);
        }
        break;
    case 4:
        if (FIELD(u8, 0x9B) == 0) {
            func_000b7910(SELECTION->selection.squad, SELECTION->selection.formation_slot);
            func_000b7164(SELECTION->selection.legion);
            func_000bacec();
            func_000bc7e4(0x80, 2);
            {
                u8 *selection = g_army_org_workspace;
                ArmyOrgListWorkspace *list;

                selection[0x9A] = 0;
                list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                *(u16 *)(selection + 0x182) = 3;
                list->selection.lists[0].mode = 2;
            }
            func_000b8bf0();
            FIELD(u16, 0x10C6) = 0;
            func_000ba790((struct ListMenu *)&SELECTION->selection.lists[0]);
            FIELD(u8, 0x609) = 3;
            PHASE -= 2;
        } else {
            PHASE--;
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
