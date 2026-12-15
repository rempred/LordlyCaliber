/*
 * Army organization checks proposed formation edits and updates the global
 * class unlock bits. The single squad check returns an action result and a
 * message. The paired editor returns a reason code. Neither moves members.
 *
 * ArmyOrgSelection supplies the active squad and cell at 0x18C and 0x19A.
 * MemberMoveMenu reads the source draft at 0x190 and source cell at 0x19C.
 * Keep spacing and the five point limit in sync with the cursor checks and
 * the five member pairs in SquadRecord when adjusting formation rules.
 *
 * The pointer at 0x80 supplies eight requirement bytes per target class.
 * For individual changes, also check army_org_can_change_class. Unlocking a
 * class here does not guarantee a particular member can select it.
 */
#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_formation_rows.h"
#include "game/army_org_menu_panel.h"
#include "game/combat_draw.h"
#include "game/army_org_selection_list.h"
#include "game/battle_clash.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"

typedef struct {
    u8 reserved[0x80];
    const u8 *requirements;
} ClassChangeMenu;

u8 class_get_front_row_attack_id(int primary_class, int secondary_class);
u8 class_get_middle_row_attack_id(int primary_class, int secondary_class);
u8 class_get_rear_row_attack_id(int primary_class, int secondary_class);

const ArmyOrgFormationRows data_000dbdd8 = {
    { class_get_front_row_attack_id, class_get_middle_row_attack_id, class_get_rear_row_attack_id },
    {
        { 2, 2, 2, 1, 1, 1, 0, 0, 0 },
        { 0, 0, 0, 1, 1, 1, 2, 2, 2 },
        { 2, 1, 0, 2, 1, 0, 2, 1, 0 },
        { 0, 1, 2, 0, 1, 2, 0, 1, 2 },
    },
    { 0 }
};
static const u8 D_801EF3B0[] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

const u8 D_801EF3B8[188] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 24, 32, 0, 0, 35, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 8, 6, 18, 13, 39, 31, 25, 21, 0, 0, 0,
};

/* Each set bit in a cell mask enables the corresponding signed cell offset. */
static const u8 D_801EF474[] = { 0x0B, 0x1F, 0x16, 0x6B, 0xFF, 0xD6, 0x68, 0xF8, 0xD0 };
/* Some loop reads use an unqualified view to keep KMC from hoisting the mask. */
static const s8 D_801EF480[] = { 4, 3, 2, 1, -1, -2, -3, -4 };
static const u8 s_move_messages[24] = { 0x22, 0x22, 0x21, 0x25, 0x69, 0x69, 0x59, 0x59, 0x23 };

typedef struct {
    s16 *list;
    s16 x, y;
    s32 unknown08;
} MenuEntry;

/* Each help point stores x, y and a message code. The list ends when x and y are both zero. */
static const s16 s_menu_member_help_points[][3] = {
    { 18, 2, 0x8000 }, { 48, 2, 0x8023 }, { 24, 2, 0x8024 },
    { 32, 2, 0x0017 }, { 50, 2, 0x0018 }, { 72, 2, 0x0001 },
    { 108, 2, 0x0002 }, { 182, 2, 0x0003 }, { -4, 22, 0xC008 },
    { 0, 22, 0x0006 }, { 18, 22, 0x0007 }, { 38, 22, 0x002B },
    { 132, 22, 0x4001 }, { 222, 22, 0x401C }, { 152, 2, 0x0022 },
    { 182, 2, 0x0025 }, { 38, 22, 0x003C }, { 0, 0, 0 },
};
static const s16 s_menu_squad_help_points[][3] = {
    { 7, 2, 0x0019 }, { 43, 2, 0x001A }, { 64, 4, 0x4006 },
    { 26, 22, 0x002C }, { 220, 22, 0x001B }, { 154, 4, 0x4009 },
    { 171, 4, 0x400A }, { 188, 4, 0x400B }, { 205, 4, 0x400C },
    { 222, 4, 0x400D }, { 135, 23, 0x400E }, { 152, 23, 0x400F },
    { 169, 23, 0x4010 }, { 186, 23, 0x4011 }, { 202, 23, 0x4012 },
    { 0, 0, 0 },
};
static const s16 s_menu_legion_help_points[][3] = {
    { 28, 2, 0x001D }, { 102, 2, 0x001F }, { 36, 18, 0x0020 },
    { 0, 32, 0x001E }, { 104, 32, 0x0021 }, { 0, 0, 0 },
};
static const s16 s_menu_member_detail_help_points[][3] = {
    { 18, 2, 0x8000 }, { 48, 2, 0x8023 }, { 24, 2, 0x8024 },
    { 32, 2, 0x0017 }, { 50, 2, 0x0018 }, { 72, 2, 0x0001 },
    { 108, 2, 0x0002 }, { 182, 2, 0x0003 }, { -4, 22, 0xC008 },
    { 0, 22, 0x0006 }, { 18, 22, 0x0007 }, { 40, 22, 0x002B },
    { 132, 22, 0x4001 }, { 222, 22, 0x401C }, { 152, 2, 0x0022 },
    { 182, 2, 0x0025 }, { 38, 22, 0x003C }, { 30, 33, 0x0009 },
    { 30, 41, 0x000A }, { 30, 49, 0x000B }, { 30, 57, 0x000C },
    { 30, 65, 0x000D }, { 30, 73, 0x000E }, { 82, 36, 0x000F },
    { 82, 53, 0x0010 }, { 82, 69, 0x0011 }, { 189, 36, 0x0012 },
    { 189, 53, 0x0013 }, { 189, 69, 0x0014 }, { 232, 43, 0x0015 },
    { 232, 64, 0x0016 }, { 92, 90, 0xC002 }, { 148, 90, 0x4003 },
    { 92, 114, 0xC004 }, { 148, 114, 0x4005 }, { 0, 0, 0 },
};
static const s16 s_menu_class_equipment_help_points[][3] = {
    { -8, 6, 0x4013 }, { 8, 30, 0x0027 }, { 34, 30, 0x0028 },
    { 58, 30, 0x0029 }, { 16, 54, 0x002A }, { 94, 8, 0x4014 },
    { 94, 24, 0x4015 }, { 94, 40, 0x4016 }, { 94, 56, 0x4017 },
    { 0, 0, 0 },
};
static const s16 s_menu_class_change_help_points[][3] = {
    { -10, 6, 0x4013 }, { 86, 6, 0x0027 }, { 122, 6, 0x8029 },
    { 82, 38, 0x4018 }, { 122, 38, 0xC019 }, { 82, 58, 0x401A },
    { 122, 58, 0xC01B }, { 66, 90, 0x0039 }, { 0, 0, 0 },
};
static const s16 s_menu_main_help_points[][3] = {
    { -4, 18, 0x003D }, { 64, 18, 0x003E }, { 130, 18, 0x003F },
    { 200, 18, 0x0040 }, { 0, 0, 0 },
};
static const s16 s_menu_formation_help_points[][3] = {
    { 8, 1, 0x0043 }, { 8, 10, 0x8044 }, { 8, 20, 0x8045 },
    { 6, 41, 0x801A }, { 16, 41, 0x0046 }, { 60, 41, 0x0047 },
    { 0, 0, 0 },
};
const MenuEntry D_801EF728[] = {
    { (s16 *)s_menu_member_help_points, 24, 20, 0 },
    { (s16 *)s_menu_member_help_points, 24, 192, 0 },
    { (s16 *)s_menu_squad_help_points, 24, 20, 1 },
    { (s16 *)s_menu_squad_help_points, 24, 188, 1 },
    { (s16 *)s_menu_legion_help_points, 144, 20, 2 },
    { (s16 *)s_menu_member_detail_help_points, 24, 20, 3 },
    { (s16 *)s_menu_member_detail_help_points, 24, 20, 3 },
    { (s16 *)s_menu_class_equipment_help_points, 24, 20, 2 },
    { (s16 *)s_menu_class_change_help_points, 152, 24, 4 },
    { (s16 *)s_menu_main_help_points, 24, 20, 0 },
    { (s16 *)s_menu_formation_help_points, 24, 170, 0 },
};
static const u8 s_menu_padding[4] = { 0 };
const u16 D_801EF7B0[] = { 0, 7, 18, 25, 0, 0, 0, 0 };
const s16 D_801EF7C0[][2] = {
    { 0, 0 }, { -19, 6 }, { -38, 12 },
    { 10, 15 }, { -9, 21 }, { -28, 27 },
    { 20, 30 }, { 1, 36 }, { -18, 42 },
};
static const u8 s_cell_padding[28] = { 0 };
const CombatDrawVertex D_801EF800[] = {
    { 100, 69, 0, 0, 0, 0, { 255, 255, 255, 250 } },
    { 100, 69, 0, 0, 0, 0, { 40, 88, 16, 192 } },
    { 100, 69, 0, 0, 0, 0, { 255, 230, 64, 255 } },
    { 100, 69, 0, 0, 0, 0, { 152, 48, 0, 255 } },
    { 100, 69, 0, 0, 0, 0, { 224, 72, 14, 255 } },
    { 100, 69, 0, 0, 0, 0, { 79, 138, 43, 255 } },
    { 100, 69, 0, 0, 0, 0, { 128, 128, 128, 128 } },
};
const u8 D_801EF870[32] = {
    0, 3, 0, 2, 0, 0, 4, 1,
    0, 1, 1, 0, 0, 4, 0, 2,
    0, 3, 0, 1,
};
const u8 D_801EF890[4] = "";
const u8 D_801EF894[20] = "\201|\201|\201|\201|\201|\201|\201|\201|";

typedef struct {
    u32 c[4][4];
} Pal87;

typedef struct {
    u8 v[8][5];
} Mark87;

typedef struct {
    u16 offsets[3];
} PanelBorderPalettes;

const Pal87 D_801EF8A8 = { {
    { 255, 255, 255, 255 },
    { 112, 112, 112, 255 },
    { 72, 126, 108, 255 },
    { 48, 84, 72, 255 },
} };
const ArmyOrgCursorOffsets D_801EF8E8 = { { 0, 1, 2, 3, 3, 3, 2, 1, 99, 4, 5, 6, 8, 8, 6, 5, 4, 3, 2, 1, 99 } };
const Mark87 D_801EF900 = { {
    { 38, 22, 54, 6, 70 }, { 38, 51, 25, 64, 12 },
    { 38, 19, 57, 0, 76 }, { 38, 35, 41, 32, 44 },
    { 35, 22, 54, 9, 73 }, { 40, 20, 52, 8, 72 },
    { 41, 22, 54, 3, 67 }, { 36, 24, 56, 4, 68 },
} };
const PanelBorderPalettes D_801EF928 = { { 0x0060, 0x00C0, 0x0040 } };
const double D_801EF930 = 3.141592;
const s8 D_801EF938[4] = "\020v";
const s8 D_801EF93C[4] = " ";

extern u8 g_unlocked_class_flags[];
extern u16 g_class_change_table[];

u8 class_get_unit_size(s32 primary, s32 secondary);
u8 class_get_leadership(s32 primary, s32 secondary);
u8 army_org_squad_contains_member(u8 squad, u8 member, u8 slot);
s32 army_org_is_protected_member(u8 member);
s32 army_org_is_character_available(void *record);
s32 army_org_find_member_squad(s32 member);
s32 army_org_find_squad_legion(s32 squad);
s32 army_org_is_soldier_in_commander_squad(u8 member);
u8 army_org_count_legion_squads(u8 legion);
u8 func_000c1578(u16, u16);
s32 army_org_get_class_change_family(s32 class_id);
s32 army_org_get_class_category_mask(s32 class_id);
s32 event_flag_test(s16 flag);

u8 army_org_validate_member_move(void);

/*
 * Drafts 30 and 31 refer back to original squad IDs at 0x193 and 0x195.
 * The byte at 0x197 holds the picked member while the cursor moves.
 */
typedef struct {
    u8 reserved_00[0x182];
    u16 list_mode;
    u8 reserved_184[0xC];
    u16 source_squad;
    u8 reserved_192;
    u8 field_193;
    u8 reserved_194;
    u8 field_195;
    u8 reserved_196;
    u8 moving_member;
    u8 reserved_198[4];
    u16 second_slot;
} MemberMoveMenu;

#define SELECTION ((ArmyOrgSelection *)g_army_org_workspace)
#define MOVE_MENU ((MemberMoveMenu *)g_army_org_workspace)
#define SELECTED_SQUAD (ARMY_ORG_WORKSPACE->squads[SELECTION->squad])

/* === Formation spacing === */
/*
 * Return 1 for any occupied neighbor of slot in squad_index except the
 * excluded member ID. Return 0 for a clear neighborhood or a slot above 8.
 */
u8 army_org_formation_slot_has_neighbor(u16 squad_index, u8 member, u8 slot)
{
    s32 found = 0;
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS) {
        s32 direction;
        u8 mask = D_801EF474[slot];
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
        for (direction = 0; direction < 8; direction++) {
            /* The mask determines which offsets are valid at this cell, including edges. */
            if ((mask >> direction) & 1) {
                u8 neighbor = squad->members[slot + D_801EF480[direction]];
                if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/* Apply the same exclusion to the selected grid cell. Slots outside the grid return 0. */
u8 army_org_selected_slot_has_neighbor(u8 member)
{
    u8 *workspace = g_army_org_workspace;
    s32 found = 0;
    u8 slot = (u8)((ArmyOrgSelection *)workspace)->formation_slot;
    u16 squad_index = ((ArmyOrgSelection *)workspace)->squad;
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS) {
        s32 direction;
        ArmyOrgSquad *squad = &((ArmyOrgWorkspace *)workspace)->squads[squad_index];
        u8 mask = D_801EF474[slot];
        for (direction = 0; direction < 8; direction++) {
            if ((mask >> direction) & 1) {
                u8 neighbor = squad->members[slot + D_801EF480[direction]];
                if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/*
 * Test the previous cell in the selected squad for any neighbor other
 * than member. The caller must supply a grid cell in second_slot.
 */
u8 army_org_previous_slot_has_neighbor(u8 member)
{
    u8 *workspace = g_army_org_workspace;
    s32 found = 0;
    s32 direction;
    ArmyOrgSquad *squad;
    s32 slot;
    u8 mask;
    u8 neighbor;
    squad = &((ArmyOrgWorkspace *)workspace)->squads[((ArmyOrgSelection *)workspace)->squad];
    slot = ((MemberMoveMenu *)workspace)->second_slot;
    mask = D_801EF474[slot];
    for (direction = 0; direction < 8; direction++) {
        if ((mask >> direction) & 1) {
            neighbor = squad->members[slot + D_801EF480[direction]];
            if (neighbor != ARMY_ORG_EMPTY_SLOT && neighbor != member) {
                found++;
                break;
            }
        }
    }
    return found;
}

/*
 * Return 1 if a different occupant next to this grid cell yields 2 from
 * class_get_unit_size. The caller supplies a valid squad and cell.
 */
u8 army_org_formation_slot_has_large_neighbor(u16 squad_index, u8 member, u8 slot)
{
    s32 found = 0;
    s32 direction;
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    for (direction = 0; direction < 8; direction++) {
        if ((((u8 *)D_801EF474)[slot] >> direction) & 1) {
            u8 neighbor = squad->members[slot + D_801EF480[direction]];
            if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                /* Soldier IDs use the class pair in character row zero. */
                CharacterRecord *character = &g_player_character_records[0].record;
                if (neighbor < 100) {
                    character = &g_player_character_records[neighbor].record;
                }
                if ((unsigned char)class_get_unit_size(character->primary_class_id, character->secondary_class_id) == 2) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/* Check the active grid cell for a large neighbor, excluding member. Return 1 on a hit. */
u8 army_org_selected_slot_has_large_neighbor(u8 member)
{
    s32 found = 0;
    s32 direction;
    u8 slot = (u8)SELECTION->formation_slot;
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[SELECTION->squad];
    for (direction = 0; direction < 8; direction++) {
        if ((((u8 *)D_801EF474)[slot] >> direction) & 1) {
            u8 neighbor = squad->members[slot + D_801EF480[direction]];
            if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                CharacterRecord *character = &g_player_character_records[0].record;
                if (neighbor < 100) {
                    character = &g_player_character_records[neighbor].record;
                }
                if ((unsigned char)class_get_unit_size(character->primary_class_id, character->secondary_class_id) == 2) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/* === Move results and messages === */
/*
 * Return 1 and clear *out for a valid paired move. On failure return 0
 * and translate its reason through the one-based move message list. The caller handles a zero
 * message on failure by playing effect 7.
 */
s32 army_org_check_member_move_message(u8 *out)
{
    u8 r;
    u8 none;
    *out = 0;
    r = army_org_validate_member_move();
    none = r == 0;
    if (!none) {
        *out = s_move_messages[r - 1];
    }
    return none;
}

/* Return 1 if a neighbor of the target cell remains after excluding member. */
static inline u8 has_formation_neighbor(u8 member)
{
    u8 *menu = g_army_org_workspace;
    s32 found = 0;
    s32 slot = (u8)((ArmyOrgSelection *)menu)->formation_slot;
    u16 squad_index = ((ArmyOrgSelection *)menu)->squad;

    if ((u8)slot < 9) {
        s32 direction;
        ArmyOrgSquad *squad = &((ArmyOrgWorkspace *)menu)->squads[squad_index];
        u8 mask = D_801EF474[slot];

        for (direction = 0; direction < 8; direction++) {
            if ((mask >> direction) & 1) {
                u8 neighbor = squad->members[slot + D_801EF480[direction]];

                if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/* Test the return leg of a swap. Ignore the ID leaving the previous cell. */
static inline s32 has_second_slot_neighbor(s32 member)
{
    u8 *menu = g_army_org_workspace;
    s32 found = 0;
    s32 direction;
    ArmyOrgSquad *squad;
    s32 slot;
    u8 mask;
    u8 neighbor;

    squad = &((ArmyOrgWorkspace *)menu)->squads[((ArmyOrgSelection *)menu)->squad];
    slot = ((MemberMoveMenu *)menu)->second_slot;
    mask = D_801EF474[slot];
    for (direction = 0; direction < 8; direction++) {
        if ((mask >> direction) & 1) {
            neighbor = squad->members[slot + D_801EF480[direction]];
            if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != (u8)member)) {
                found++;
                break;
            }
        }
    }
    return found;
}

/* === Single squad actions === */
/*
 * Check the target occupant against the entrant in SELECTION->member.
 * Clear *message and workspace byte 0xA2. Return 0 on rejection, 1 for an
 * allowed action, or 2 for a replacement with a legion warning. Removal
 * can return 1 with message 0x80, so callers also inspect the byte.
 */
u8 army_org_check_formation_action(u8 *message)
{
    u8 member;
    s32 other_member;
    s32 mode;
    u8 primary, secondary;
    u8 size;
    u8 result = 0;

    *message = 0;
    g_army_org_workspace[0xA2] = 0;
    /* member is the current target occupant. other_member is at the previous cell. */
    member = SELECTED_SQUAD.members[SELECTION->formation_slot];
    mode = MOVE_MENU->list_mode;
    other_member = SELECTED_SQUAD.members[MOVE_MENU->second_slot];

    /* Modes 1 and 2 share spacing checks. Mode 1 swaps cells and mode 2 places a member. */
    switch ((u32)mode - 1) {
    case 0:
    case 1: {
        s16 selected = (s16)SELECTION->member;
        /* Use player row zero for the class pair of an incoming soldier ID. */
        CharacterRecord *record = &g_player_character_records[0].record;
        if (selected < PLAYER_CHARACTER_TABLE_COUNT) {
            record = &g_player_character_records[selected].record;
        }
        primary = record->primary_class_id;
        secondary = record->secondary_class_id;
        size = class_get_unit_size(primary, secondary);
        result = 1;
        /* The duplicate check scans all nine cells, including the destination. */
        if (army_org_squad_contains_member((u8)SELECTION->squad, (u8)SELECTION->member, (u8)SELECTION->formation_slot)
            && MOVE_MENU->list_mode == 2) {
            *message = 0x52;
            result = 0;
            break;
        }
        /* Selecting ID zero requests soldiers from reserve. */
        if ((s16)SELECTION->member == 0 && !g_player_soldier_pool.reserve_count && MOVE_MENU->list_mode == 2) {
            *message = 0x73;
            result = 0;
            break;
        }
        /*
         * A size 2 entrant needs clear neighbors. Even a size 1 entrant must
         * stay clear of any other size 2 neighbor. Both tests ignore the entrant.
         */
        if (size == 2 && has_formation_neighbor((u8)SELECTION->member)) {
            *message = 0x22;
            result = 0;
            break;
        }
        if (army_org_selected_slot_has_large_neighbor((u8)SELECTION->member)) {
            *message = 0x21;
            result = 0;
            break;
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            /*
             * In swap phase 1 a displaced large character also needs room
             * at the source. Exclude the member that will leave that cell.
             */
            if (MOVE_MENU->list_mode == 1 && ((g_army_org_workspace[0x9A] == 1) & (member < PLAYER_CHARACTER_TABLE_COUNT))) {
                if (class_get_unit_size(g_player_character_records[(u8)member].record.primary_class_id,
                                        g_player_character_records[(u8)member].record.secondary_class_id) == 2
                    && (u8)has_second_slot_neighbor(other_member)) {
                    *message = 0x22;
                    result = 0;
                    break;
                }
            }
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (MOVE_MENU->list_mode == 2 && (u8)army_org_is_protected_member(member)) {
                *message = 0x25;
                result = 0;
                break;
            }
        }
        /*
         * Replacing a leader requires leadership. For a character occupant,
         * the entrant also needs a primary class, HP and no petrification.
         */
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (MOVE_MENU->list_mode == 2 && SELECTED_SQUAD.leader == SELECTION->formation_slot
                && !class_get_leadership(primary, secondary)) {
                *message = 0x24;
                result = 0;
                break;
            }
        }
        if (member < PLAYER_CHARACTER_TABLE_COUNT && MOVE_MENU->list_mode == 2
            && SELECTED_SQUAD.leader == SELECTION->formation_slot && !(u8)army_org_is_character_available(record)) {
            *message = 0x78;
            result = 0;
            break;
        }
        /*
         * Find the old leader through the occupant's squad. Only the squad
         * in legion slot zero triggers the extra leadership requirement.
         */
        if (member != ARMY_ORG_EMPTY_SLOT && MOVE_MENU->list_mode == 2) {
            u8 leads_legion = 0;
            u8 old_squad = army_org_find_member_squad(member);
            if (old_squad != ARMY_ORG_EMPTY_SLOT && (u8)army_org_find_squad_legion(old_squad) != ARMY_ORG_EMPTY_SLOT) {
                ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[old_squad];
                if (squad->members[squad->leader] == member) {
                    u8 legion = army_org_find_squad_legion(old_squad);
                    if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == old_squad) {
                        leads_legion++;
                    }
                }
            }
            /* Leadership other than 2 returns result 2 before the cost check. */
            if (leads_legion && class_get_leadership(primary, secondary) != 2) {
                *message = 0x81;
                result++;
                break;
            }
        }
        /*
         * A swap preserves total cost. For replacement, start with current
         * cost plus the entrant, then remove the old occupant's weight.
         */
        if (MOVE_MENU->list_mode != 1) {
            u8 cost = army_org_get_squad_slot_cost(SELECTION->squad) + (size == 2 ? 2 : 1);
            if (member != ARMY_ORG_EMPTY_SLOT) {
                /* This subtraction indexes the occupant record directly. */
                cost -= class_get_unit_size(g_player_character_records[(u8)member].record.primary_class_id,
                                        g_player_character_records[(u8)member].record.secondary_class_id) == 2 ? 2 : 1;
            }
            /* A size 2 unit spends two of five points. Every other size spends one. */
            if (cost >= 6) {
                *message = size == 2 ? 0x55 : 0x23;
                result = 0;
            }
            /*
             * Replacing a commander soldier with a nonzero ID can remove a
             * capacity slot. Warn only if the legion already fills its capacity.
             */
            if (((*message == 0) & (member != ARMY_ORG_EMPTY_SLOT)) && (s16)SELECTION->member != 0
                && (u8)army_org_is_soldier_in_commander_squad(member)) {
                u8 old_squad = army_org_find_member_squad(member);
                u8 legion_index = army_org_find_squad_legion(old_squad);
                ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[legion_index];
                if (legion->capacity == legion->count) {
                    *message = 0x80;
                    result++;
                }
            }
        }
        break;
    }
    default:
        if ((u16)mode == 0) {
            /* Removal rejects a vacancy silently and a protected member with 0x25. */
            if (member == ARMY_ORG_EMPTY_SLOT) {
                *message = 0;
            } else if ((u8)army_org_is_protected_member(member)) {
                *message = 0x25;
            } else {
                if (member >= PLAYER_CHARACTER_TABLE_COUNT && (u8)army_org_is_soldier_in_commander_squad(member)) {
                    u8 old_squad = army_org_find_member_squad(member);
                    u8 legion = army_org_find_squad_legion(old_squad);
                    /*
                     * Count the other squads directly. Equality means every
                     * soldier slot is needed, but removal still returns 1.
                     */
                    s32 slots = army_org_count_legion_squads(legion) - 1;
                    if (slots == army_org_count_squad_soldier_slots(SELECTION->squad)) {
                        *message = 0x80;
                    }
                    result = 1;
                } else {
                    result++;
                }
            }
        } else if ((u16)mode == 6) {
            /* Leader selection here checks only the unavailable bit on the member row. */
            if (!(ARMY_ORG_WORKSPACE->members[member].flags & 0x80)) {
                result++;
            }
        } else if ((u16)mode == 1) {
            if (member != ARMY_ORG_EMPTY_SLOT) {
                result++;
            }
        } else {
            result = 1;
        }
    }
    return (u8)result;
}

/* === Paired formation moves === */
/*
 * Get the size for a move. IDs from 100 up, including 0xFF, use class
 * pair (1, 1). The cost calculations handle vacancies separately.
 */
static inline int member_size(u8 id)
{
    u8 primary_class, secondary_class;
    if (id >= 100) {
        secondary_class = 1;
        primary_class = 1;
    } else {
        primary_class = g_player_character_records[id].record.primary_class_id;
        secondary_class = g_player_character_records[id].record.secondary_class_id;
    }
    return class_get_unit_size(primary_class, secondary_class);
}

/* Treat a zero size result as one for the paired checks. */
static inline u8 nonzero_size(u8 value)
{
    if (!value) value = 1;
    return value;
}

/* Return 1 for an occupied neighbor other than moving. Holding slots have none. */
static inline u8 neighbor_occupied(u8 moving, u16 squad, u8 slot)
{
    int direction;
    u8 found = 0;
    if (slot < 9) {
        ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
        for (direction = 0; direction < 8; direction++) {
            if ((((u8 *)D_801EF474)[slot] >> direction) & 1) {
                u8 id = row->members[slot + D_801EF480[direction]];
                if ((id != 255) & (id != moving)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

/* Return 1 for a size 2 neighbor of the selected grid cell, ignoring moving_id. */
static inline u8 has_large_neighbor(u8 moving_id)
{
    u8 found = 0;
    int direction;
    ArmyOrgSquad *row;
    u32 slot, moving;
    u32 squad;
    /* KMC barrier: preserves register allocation for slot in the neighbor scan. */
    do { slot = (u8)SELECTION->formation_slot; } while (0);
    squad = SELECTION->squad;
    direction = 0;
    moving = moving_id;
    /* KMC barrier: preserves register allocation for row in the neighbor scan. */
    do { row = &ARMY_ORG_WORKSPACE->squads[squad]; } while (0);
    for (; direction < 8; direction++) {
        if ((((u8 *)D_801EF474)[slot] >> direction) & 1) {
            u8 id = row->members[slot + D_801EF480[direction]];
            if ((id != 255) & (id != moving)) {
                CharacterRecord *character = &g_player_character_records[id < 100 ? id : 0].record;
                if (class_get_unit_size(character->primary_class_id, character->secondary_class_id) == 2) {
                    found++;
                    break;
                }
            }
        }
    }
    /* KMC barrier: preserves nested loop-depth register weighting for found. */
    do { do { return found; } while (0); } while (0);
}

/*
 * Validate a swap or transfer between draft grids and holding slots 9
 * through 12. Return zero on success or the first failing reason, 1 to 9.
 * Use original squads for command roles and drafts for current occupancy.
 * The caller applies a successful move with army_org_swap_workspace_member_slots.
 */
u8 army_org_validate_member_move(void)
{
    int result = 0;
    u8 source_squad, destination_squad, moving, displaced, moving_size, displaced_size;
    ArmyOrgLegion *legion_row;
    u32 first_count, second_count;
    /* Moving entirely within holding bypasses even the reset of byte 0xA2. */
    if ((u32)(SELECTION->formation_slot - 9) < 4 && (u32)(MOVE_MENU->second_slot - 9) < 4) return 0;
    {
        u8 *menu = g_army_org_workspace;
        menu[0xA2] = 0;
        moving = MOVE_MENU->moving_member;
        /* Read the displaced ID at the current grid or holding position. */
        displaced = func_000c1578(SELECTION->squad, ((ArmyOrgSelection *)menu)->formation_slot);
    }
    moving_size = member_size(moving);
    moving_size = nonzero_size(moving_size);
    /* Resolve the original squad for each endpoint before checking legion links. */
    source_squad = MOVE_MENU->source_squad == 30 ? MOVE_MENU->field_193 : MOVE_MENU->field_195;
    displaced_size = member_size(displaced);
    displaced_size = nonzero_size(displaced_size);
    destination_squad = SELECTION->squad == 30 ? MOVE_MENU->field_193 : MOVE_MENU->field_195;
    /*
     * Reasons 1 and 2 test space for each large arrival. The destination
     * scan excludes SELECTION->member and the source scan excludes moving.
     * Reason 3 checks for a large neighbor only at the destination.
     */
    if (moving_size == 2 && neighbor_occupied((u8)SELECTION->member, SELECTION->squad, (u8)SELECTION->formation_slot)) result = 1;
    else if (displaced_size == 2 && neighbor_occupied(moving, MOVE_MENU->source_squad, (u8)MOVE_MENU->second_slot)) result = 2;
    else if (SELECTION->formation_slot < 9 && has_large_neighbor(moving)) result = 3;
    /*
     * Reasons 4 to 6 apply only when leaving a grid, including a trip to
     * holding. Check protection on moving, then leadership on the selected
     * member and on the displaced occupant.
     */
    else if (MOVE_MENU->second_slot < 9 && (u8)army_org_is_protected_member(moving) &&
             (SELECTION->formation_slot >= 9 || SELECTION->squad != MOVE_MENU->source_squad)) result = 4;
    else if (MOVE_MENU->second_slot < 9 && (u8)army_org_is_squad_leader((u8)SELECTION->member) &&
             (SELECTION->formation_slot >= 9 || SELECTION->squad != MOVE_MENU->source_squad)) result = 5;
    else if (((SELECTION->formation_slot < 9) & (displaced != 255)) && (u8)army_org_is_squad_leader(displaced) &&
             (MOVE_MENU->second_slot >= 9 || SELECTION->squad != MOVE_MENU->source_squad)) result = 6;
    if (result) return result;
    /*
     * Reason 7 prevents the source commander from losing a needed soldier
     * cell to a character or vacancy. Capacity equals one plus soldier cells.
     * The comparison uses the draft count before making the exchange.
     */
    if (MOVE_MENU->second_slot < 9 && (u8)army_org_is_legion_commander_squad(source_squad) && moving >= 100 &&
        (displaced < 100 || displaced == 255) && (SELECTION->formation_slot >= 9 || SELECTION->squad != MOVE_MENU->source_squad)) {
        u8 legion = army_org_find_squad_legion(source_squad);
        legion_row = &ARMY_ORG_WORKSPACE->legions[legion];
        if (army_org_count_squad_soldier_slots(MOVE_MENU->source_squad) + 1 == legion_row->count) result = 7;
    }
    if (result) return result;
    /* Reason 8 checks the other commander when a character displaces a soldier. */
    if (SELECTION->formation_slot < 9 && (u8)army_org_is_legion_commander_squad(destination_squad) && (displaced >= 100 && displaced != 255) &&
        moving < 100 && (MOVE_MENU->second_slot >= 9 || SELECTION->squad != MOVE_MENU->source_squad)) {
        u8 legion = army_org_find_squad_legion(destination_squad);
        legion_row = &ARMY_ORG_WORKSPACE->legions[legion];
        if (army_org_count_squad_soldier_slots(SELECTION->squad) + 1 == legion_row->count) result = 8;
    }
    if (result) return result;
    /*
     * Project only changed grids. For each, subtract the outgoing weight
     * and add the incoming weight. An internal swap leaves both totals zero.
     */
    first_count = second_count = 0;
    if (SELECTION->formation_slot >= 9) {
        /* Grid to holding can bring a held member back to the source. */
        first_count = army_org_get_squad_slot_cost(MOVE_MENU->source_squad);
        if (moving != 255) first_count -= moving_size == 2 ? 2 : 1;
        if (displaced != 255) first_count += displaced_size == 2 ? 2 : 1;
    } else if (MOVE_MENU->second_slot >= 9) {
        /* Holding to grid charges the picked member even if the target is empty. */
        int prior = army_org_get_squad_slot_cost(SELECTION->squad);
        if (moving_size == 2) first_count = prior + 2;
        else first_count = prior + 1;
        if (displaced != 255) first_count -= displaced_size == 2 ? 2 : 1;
    } else if (SELECTION->squad != MOVE_MENU->source_squad) {
        /* For two grids the displaced occupant moves back to the source. */
        first_count = army_org_get_squad_slot_cost(MOVE_MENU->source_squad);
        if (displaced != 255) first_count += displaced_size == 2 ? 2 : 1;
        if (moving != 255) first_count -= moving_size == 2 ? 2 : 1;
        second_count = army_org_get_squad_slot_cost(SELECTION->squad);
        second_count += moving_size == 2 ? 2 : 1;
        if (displaced != 255) second_count -= displaced_size == 2 ? 2 : 1;
    }
    /* Reason 9 rejects either projected cost above five, regardless of free cells. */
    if (first_count >= 6 || second_count >= 6) result = 9;
    return result;
}

/* === Directional class compatibility === */
/*
 * Return 1 if the low byte of first_class can lead to that of second_class
 * under the family and category rules. The first mask selects the rule.
 * The getters return zero for IDs from 0x51 up.
 */
s32 army_org_class_change_masks_compatible(s32 first_class, s32 second_class)
{
    s32 result;
    u8 class_a;
    u8 class_b;
    s32 saved_second_class;
    s32 mask_a;
    s32 mask_b;
    s32 kind;
    s32 intersection;
    s32 class_group;

    saved_second_class = second_class;
    result = 0;
    class_a = first_class;
    mask_a = army_org_get_class_category_mask(class_a);
    class_b = saved_second_class;
    mask_b = army_org_get_class_category_mask(class_b);
    kind = mask_a & 0xFFFF;

    /* Only source masks 1, 2 and 8 can pass. */
    switch (kind) {
    case 1:
    case 2:
        /*
         * For mask 1 or 2, changing IDs requires a nonzero source family.
         * Both equal and different IDs still need a shared category bit.
         */
        if (class_a == class_b) {
            intersection = mask_a & mask_b;
        } else if ((army_org_get_class_change_family(class_a) & 0xFFFF) != 0) {
            intersection = mask_a & mask_b;
        } else {
            break;
        }
        if (((mask_a & intersection) & 0xFFFF) != 0) {
            result++;
            break;
        }
        return result & 0xFF;
    case 8:
        /* Mask 8 requires family 5 on both sides. This branch skips mask overlap. */
        class_group = army_org_get_class_change_family(class_a) & 0xFFFF;
        if (class_group != 5) {
            break;
        }
        if ((army_org_get_class_change_family(class_b) & 0xFFFF) == class_group) {
            result = 1;
        }
        break;
    case 0:
    case 3:
    case 4:
    case 0x20:
    case 0x40:
    case 0x80:
    default:
        break;
    }
    return result & 0xFF;
}

/*
 * Use the same directional rules for the byte IDs in the unlock pass.
 * Keep these tests aligned with army_org_class_change_masks_compatible.
 */
static inline s32 class_masks_compatible(s32 first_class, s32 second_class)
{
    s32 result;
    s32 class_a;
    u32 class_b;
    s32 saved_second_class;
    s32 mask_a;
    s32 mask_b;
    s32 kind;
    s32 intersection;
    s32 class_group;

    saved_second_class = second_class;
    result = 0;
    class_a = first_class;
    mask_a = army_org_get_class_category_mask(class_a);
    class_b = saved_second_class;
    mask_b = army_org_get_class_category_mask(class_b);
    kind = mask_a & 0xFFFF;

    switch (kind) {
    case 1:
    case 2:
        if (class_a == class_b) {
            intersection = mask_a & mask_b;
        } else if ((army_org_get_class_change_family(class_a) & 0xFFFF) != 0) {
            intersection = mask_a & mask_b;
        } else {
            break;
        }
        if (((mask_a & intersection) & 0xFFFF) != 0) {
            result++;
            break;
        }
        return result & 0xFF;
    case 8:
        class_group = army_org_get_class_change_family(class_a) & 0xFFFF;
        if (class_group != 5) {
            break;
        }
        if ((army_org_get_class_change_family(class_b) & 0xFFFF) == class_group) {
            result = 1;
        }
        break;
    case 0:
    case 3:
    case 4:
    case 0x20:
    case 0x40:
    case 0x80:
    default:
        break;
    }
    return result & 0xFF;
}

/* === Class unlock requirements === */
/*
 * Each requirement byte can independently disable its test with 0xFF.
 * Compare raw character fields. Equality passes both alignment limits.
 */
#define CHECK_STAT_MINIMUM(index, field)                                                           \
    {                                                                                              \
        limit = requirements[index];                                                               \
        if ((u8)limit != 255 && (u32)entry->record.field < (u32)limit)                             \
            valid = 0;                                                                             \
    }
#define CHECK_ALIGNMENT_LIMIT(index, outside)                                                      \
    do {                                                                                           \
        limit = requirements[index];                                                               \
        if (limit != 255 && (u32)entry->record.alignment outside(u32) limit) {                     \
            valid = 0;                                                                             \
        }                                                                                          \
    } while (0)

/*
 * Return 1 if member qualifies to unlock new_class for the roster. Require
 * a primary class, compatible classes, the target body and stat checks,
 * and any special conditions and equipment below. No stock is consumed.
 */
static u8 func_000c3900(u8 member, u8 new_class)
{
    CharacterRecord56 *entry;
    u32 primary;
    u16 current;
    u8 valid;
    u8 mapped, related;
    u16 limit;
    s32 slot;
    const u8 *requirements;
    u32 offset;
    const ClassChangeMenu *menu;
    const u8 *table;
    menu = (const ClassChangeMenu *)g_army_org_workspace;
    table = menu->requirements;
    entry = &g_player_character_records[member];
    current = entry->record.secondary_class_id;
    /* Rows are indexed by the target ID, with six stat bytes and two alignment bytes. */
    offset = new_class * 8;
    primary = entry->record.primary_class_id;
    mapped = D_801EF3B8[primary];
    requirements = &table[offset];
    valid = primary != 0;
    /*
     * Prefer the mapped ID for related. Substitute it for the current
     * secondary class only if the primary row points to that secondary.
     */
    if (!mapped) {
        related = g_class_records[primary].related_class_id;
    } else {
        related = mapped;
        if (g_class_records[primary].related_class_id == current) {
            current = (u16)related;
        }
    }
    if (valid) {
        valid = (u8)class_masks_compatible((u8)current, new_class) ? valid : 0;
        /* At 0x2A and above, current needs a related ID in 1 through 0x29. */
        if (valid && (u8)current >= 0x2A && (!related || ((related != 0) & (related >= 0x2A)))) {
            valid = 0;
        }
    }
    /* Target 0x26 alone bypasses the body_code comparison with gender. */
    if (((valid != 0) & (new_class != 0x26)) &&
        g_class_records[new_class].body_code != entry->record.gender) {
        valid = 0;
    }
    /* Bytes 0 to 5 are inclusive minima in the order below. Equipment bonuses are absent. */
    if (valid) {
        CHECK_STAT_MINIMUM(0, strength);
    }
    if (valid) {
        CHECK_STAT_MINIMUM(1, vitality);
    }
    if (valid) {
        CHECK_STAT_MINIMUM(2, intelligence);
    }
    if (valid) {
        CHECK_STAT_MINIMUM(3, mentality);
    }
    if (valid) {
        CHECK_STAT_MINIMUM(4, agility);
    }
    if (valid) {
        CHECK_STAT_MINIMUM(5, dexterity);
    }
    /* Byte 6 is the alignment floor and byte 7 is the ceiling. */
    if (valid) {
        CHECK_ALIGNMENT_LIMIT(6, <);
    }
    if (valid) {
        CHECK_ALIGNMENT_LIMIT(7, >);
    }
    /*
     * Targets 0x22 and 0x23 require event flag 3 and field_36 == 99.
     * CharacterRecord56 stores level and experience in separate fields.
     */
    if ((u8)valid && (u8)(new_class - 0x22) <= 1) {
        if (!event_flag_test(3))
            valid = 0;
        if (entry->field_36 != 99)
            valid = 0;
    }
    /*
     * For targets 2 through 0x50, each nonzero default needs an inventory
     * row with positive total_count. Equipped copies count here. Repeated
     * IDs are checked independently without reserving additional copies.
     */
    if ((((u8)valid != 0) & (new_class >= 2)) && new_class < 0x51) {
        for (slot = 0; slot < 4; slot++) {
            u16 id = g_army_org_default_equipment_getters[slot](new_class, new_class);
            if (id) {
                u16 stock = inventory_find_equipment_index(id);
                if (stock == EQUIPMENT_INVENTORY_NOT_FOUND ||
                    !g_equipment_inventory[stock].total_count) {
                    valid = 0;
                }
            }
        }
    }
    return valid;
}

#undef CHECK_STAT_MINIMUM
#undef CHECK_ALIGNMENT_LIMIT

/* === Accumulate global unlock bits === */
/*
 * Add classes represented on the roster, then try each still locked class
 * against the roster requirements. Existing bits survive both passes.
 * The controller stores the pointer to resource 0x01E39C4E at workspace
 * offset 0x80 for the duration of this call.
 */
void func_000c3dac(void)
{
    s32 character, class_id;
    u16 *entry;
    /*
     * This pass includes member 99 and prefers any nonzero mapping, even
     * when the primary row's related ID differs from the secondary class.
     */
    for (character = 1; character < 100; character++) {
        CharacterRecord *row = &g_player_character_records[character].record;
        s32 primary = row->primary_class_id;
        s32 mapped = D_801EF3B8[primary];
        u8 selected = mapped;
        if (!mapped)
            selected = row->secondary_class_id;
        if ((primary != 0) & (selected < 81U)) {
            class_id = selected;
            /* Use the external mask table for bit order within each byte. */
            if (!(g_unlocked_class_flags[class_id / 8] & D_801EF3B0[class_id % 8]))
                g_unlocked_class_flags[class_id / 8] |= D_801EF3B0[class_id % 8];
        }
    }

    /*
     * The running index is the class ID. Test the table terminator after
     * processing that index, so the 0xFFFF entry also gets an iteration.
     */
    entry = g_class_change_table;
    class_id = 0;
    do {
        if (!(g_unlocked_class_flags[class_id / 8] & D_801EF3B0[class_id % 8])) {
            /* Only members 1 to 98 are tested here. A match does not end the loop. */
            for (character = 1; character < 99; character++) {
                if (func_000c3900(character, class_id))
                    g_unlocked_class_flags[class_id / 8] |= D_801EF3B0[class_id % 8];
            }
        }
        class_id++;
    } while (*entry++ != 0xFFFF);
}
