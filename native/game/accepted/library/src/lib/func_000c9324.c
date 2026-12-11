#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

void func_000c6fe8(u16 member);
void func_000b8aec(void);
void func_000b8b60(void);
u8 *func_000b8e70(s32 id);
void func_000b9234(s32 id);

typedef struct ArmyOrgPanelSelection {
    u16 mode;
    u8 reserved_02[4];
    u16 position;
    u16 saved_position;
    u16 saved_mode;
    u8 reserved_0C[13];
    u8 submode;
} ArmyOrgPanelSelection;

#define FIELD(base, offset) (*(u16 *)((base) + (offset)))
#define SELECTED_MEMBER FIELD(g_army_org_workspace, 0x18A)
#define SELECTED_SQUAD FIELD(g_army_org_workspace, 0x18C)
#define SELECTED_LEGION FIELD(g_army_org_workspace, 0x18E)
#define SELECTED_SLOT FIELD(g_army_org_workspace, 0x19A)
#define LEGION_SLOT FIELD(g_army_org_workspace, 0x198)
#define PREVIEW_OPEN FIELD(g_army_org_workspace, 0x10C4)

static inline void close_member_preview(void)
{
    func_000b8b60();
    PREVIEW_OPEN = 0;
}

u8 func_000c9324(void)
{
    u8 selection_changed = 0;
    u8 *panel = func_000b8e70(0);

    if (panel != 0 && FIELD(panel, 0xEA) == 0) {
        if (D_800E8100 & 0x8000) {
            u8 *state, *active_state;
            ArmyOrgPanelSelection *selection;
            u8 previous_preview;

            army_org_play_sound_effect(6);
            state = g_army_org_workspace;
            selection = (ArmyOrgPanelSelection *)(state + 0x134);
            state[0x609] = 0;
            active_state = g_army_org_workspace;
            FIELD(state, 0xA4) |= 0x800;
            previous_preview = active_state[0x99];
            selection->saved_mode = selection->mode;
            selection->saved_position = selection->position;

            switch (selection->mode) {
            case 2:
                active_state[0x99] ^= 1;
                selection->submode = g_army_org_workspace[0x99] != 0;
                break;
            case 3:
                active_state[0x99] ^= 1;
                selection->submode = g_army_org_workspace[0x99] != 0;
                if (g_army_org_workspace[0x99]) {
                    u16 squad = (g_army_org_workspace + selection->position)[0x1A92];
                    SELECTED_SQUAD = squad;
                    SELECTED_SLOT = ARMY_ORG_WORKSPACE->squads[SELECTED_SQUAD].leader;
                    SELECTED_MEMBER = ARMY_ORG_WORKSPACE->squads[SELECTED_SQUAD].members[SELECTED_SLOT];
                }
                break;
            case 4:
                switch (selection->submode) {
                case 0:
                    selection->submode = 2;
                    selection_changed++;
                    break;
                case 2:
                    active_state[0x99] ^= 1;
                    selection->submode = 1;
                    if (g_army_org_workspace[0x99]) {
                        u8 squad;
                        SELECTED_LEGION = (g_army_org_workspace + selection->position)[0x1AB0];
                        squad = ARMY_ORG_WORKSPACE->legions[SELECTED_LEGION].squads[LEGION_SLOT];
                        if (squad == ARMY_ORG_EMPTY_SLOT) {
                            SELECTED_SLOT = 4;
                            SELECTED_MEMBER = 0;
                        } else {

                            SELECTED_SQUAD = squad;
                            SELECTED_SLOT = ARMY_ORG_WORKSPACE->squads[squad].leader;
                            SELECTED_MEMBER = ARMY_ORG_WORKSPACE->squads[squad].members[SELECTED_SLOT];
                        }
                    }
                    break;
                case 1:
                    selection->submode = 2;
                    g_army_org_workspace[0x99] ^= 1;
                    close_member_preview();
                    break;
                }
                break;
            }
            if (previous_preview != g_army_org_workspace[0x99]) {
                if (g_army_org_workspace[0x99] == 1) {
                    func_000c6fe8(SELECTED_MEMBER);
                    func_000b8aec();
                    PREVIEW_OPEN = 1;
                } else {
                    close_member_preview();
                }
            }
        } else if (D_800E8100 & 0x4000) {
            u8 *state = g_army_org_workspace;
            u8 previous_preview = g_army_org_workspace[0x99];
            ArmyOrgPanelSelection *selection = (ArmyOrgPanelSelection *)(state + 0x134);

            army_org_play_sound_effect(1);
            g_army_org_workspace[0x609] = 0;
            if (!g_army_org_workspace[0x99]) {
                if (!selection->submode) {
                    FIELD(g_army_org_workspace, 0x120) = 2;
                    FIELD(g_army_org_workspace, 0x122) = 2;
                    func_000b9234(0);
                    func_000ae30c(10, 0, 0);
                    goto finished;
                }
            } else if (!selection->submode) {
                goto finished;
            }
            if (g_army_org_workspace[0x99]) {
                g_army_org_workspace[0x99] ^= 1;
            }
            switch (selection->mode) {
            case 2: case 3:
                selection->submode = 0;
                break;
            case 4:
                selection->submode = selection->submode == 1 ? 2 : 0;
                break;
            }
            if (previous_preview != g_army_org_workspace[0x99]) {
                close_member_preview();
            } else {
                selection_changed++;
            }
        }
    }

finished:
    return selection_changed;
}
