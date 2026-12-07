#include "game/scenario_item_views.h"

typedef struct {
    u8 reserved_00, flags, reserved_02, leader, members[9], reserved_0D[16], field_1D;
    u8 reserved_1E, field_1F, reserved_20[22];
} SquadRow;

typedef struct { u8 flags, kind; } MemberState;
typedef struct {
    u8 reserved_000[0x182];
    u16 mode;
    u8 reserved_184[0x9], selected_squad, reserved_18E[0xA];
    u16 column;
    u8 reserved_19A[0x5D4 - 0x19A];
    s32 removed_count;
    u8 reserved_5D8[0x10D4 - 0x5D8];
    u8 reserved_10D4[0x117C - 0x10D4];
    SquadRow squads[33];
    MemberState states[256];
} FormationMenu;

extern u8 *D_80196AF8;
#define FORMATION_MENU ((FormationMenu *)D_80196AF8)
extern u16 D_80190EBC[];
extern u8 D_80191010[], D_80190F81;
u16 func_000b86f8(u8 member);
u8 func_000b86c4(void);
u16 func_000baad4(void);
void func_000b3210(s32 squad);
void func_000b6eac(u8 *squad);
void func_000b6fe8(u16 squad);
void func_000b7164(u16 row);
void func_000b726c(u16 row, u16 column);
s32 func_000ba918(s32 squad);
void func_000badd4(void);
u16 func_000bacec(void);
void func_000bcee4(s32 squad);
s32 func_000bd154(s32 squad);
s32 func_000bd26c(s32 row);
s32 func_000bd318(s32 row);

#define RESERVE_COUNT (((u8 *)D_80190EBC)[0xC5])
#define ASSIGNMENT(index) (D_80196AF8 + 0x10D4 + (index) * 14)
#define MEMBER(squad, slot) (FORMATION_MENU->squads[squad].members[slot])
#define FLAGS(member) (FORMATION_MENU->states[member].flags)

static inline void clear_squad_flags(u16 squad)
{
    s32 slot;
    for (slot = 0; slot < 9; slot++) {
        u8 member = MEMBER(squad, slot);
        if (member != 0xFF) FLAGS(member) &= ~4;
    }
}

static inline void remove_member(u16 member)
{
    if (member != 0xFF) {
        if (member >= 100) {
            u16 count = func_000b86f8(member);
            D_80190EBC[member] = 0;
            ((u8 *)D_80190EBC + 0x154)[member] = 0;
            D_80190F81 += count;
            FLAGS(member) = 0;
        }
        if (FLAGS(member) & 8) FORMATION_MENU->removed_count++;
        FLAGS(member) = 0;
        func_000baad4();
    }
}

void func_000b7c7c(u16 squad, u16 slot, u16 replacement)
{
    SquadRow *row = &FORMATION_MENU->squads[squad];
    MemberState *replacement_state = &FORMATION_MENU->states[replacement];
    u8 old_member = MEMBER(squad, slot);
    u8 leader_removed = 0;
    u8 special;
    u16 mode = FORMATION_MENU->mode;

    if (((mode == 6) | (mode == 0)) || mode == 1) special = 0;
    else special = replacement_state->kind == 3;
    clear_squad_flags(squad);

    if (FORMATION_MENU->mode == 0) {
        u8 clear_row = 1;
        if (row->flags & 8) {
            u8 index = func_000ba918((u8)squad);
            u8 *assignment = ASSIGNMENT(index);
            u16 column = FORMATION_MENU->column;
            if (column == 0) {
                if (row->members[row->leader] == old_member) {
                    func_000b7164(index);
                } else if ((old_member != 0xFF) & (old_member >= 100)) {
                    u8 other = func_000ba918(FORMATION_MENU->selected_squad);
                    func_000b6eac(ASSIGNMENT(other));
                }
            } else {
                if (row->members[row->leader] != old_member) goto remove_from_squad;
                func_000b726c(index, column);
                assignment[10] = func_000bd26c(index);
                assignment[11] = func_000bd318(index);
            }
            func_000badd4();
            func_000bacec();
        }
remove_from_squad:
        if ((old_member != 0xFF) & (old_member >= 100)) clear_row = 0;
        remove_member(old_member);
        MEMBER(squad, slot) = 0xFF;
        if (FORMATION_MENU->squads[squad].leader == slot) {
            func_000b6fe8(squad);
            leader_removed++;
        } else if (clear_row) {
            FORMATION_MENU->squads[squad].field_1F = 0;
        }
    } else if (special) {
        remove_member(old_member);
        MEMBER(squad, slot) = replacement;
        replacement_state->flags |= 0x82;
    } else {
        remove_member(old_member);
        if (replacement == 0) {
            u8 member = func_000b86c4();
            u16 soldiers;
            u8 *reserve_count = &RESERVE_COUNT;

            MEMBER(squad, slot) = member;
            FLAGS(member) = 0xC2;
            soldiers = *reserve_count < 3 ? *reserve_count : 3;
            RESERVE_COUNT = *reserve_count - soldiers;
            if (soldiers == 3) {
                D_80190EBC[member] = D_80190F82.pool.maximum;
            } else {
                D_80190EBC[member] = soldiers * (D_80190F82.pool.maximum / 3U);
            }
            D_80191010[member] = 0;
        } else {
            MEMBER(squad, slot) = replacement;
            replacement_state->flags = 0x82;
            if (FORMATION_MENU->mode == 2) FORMATION_MENU->squads[squad].field_1F = 0;
        }
    }
    if (!leader_removed) {
        func_000bcee4(squad);
        row->field_1D = func_000bd154(squad);
        func_000b3210(squad);
    }
}
