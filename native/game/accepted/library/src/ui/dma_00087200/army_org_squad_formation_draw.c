/*
 * Squad formation drawing for the army roster and the two squad editor. ArmyOrgSquad has
 * nine member cells at +0x04 and fifteen drawing masks at +0x0E. Its leader byte
 * identifies a cell. FormationMenu reads the selected member, squad and cell at workspace
 * offsets +0x18A, +0x18C and +0x19A.
 *
 * The nine positions share a budget of five. army_org_get_squad_slot_cost charges two for
 * class size 2 and one for other occupants. During unpack, size 2 characters get kind 3
 * for drawing. A large portrait still uses a single member ID.
 *
 * For placement changes, check army_org_check_formation_action and
 * army_org_validate_member_move for size, neighbor and leader restrictions. Keep
 * army_org_rebuild_formation_draw_masks in sync with the geometry here. The preview can
 * draw a proposed occupant before a move is accepted.
 */

#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    s16 x, y;
} CellOrigin;

typedef struct {
    u8 pad00[4];
    u8 *image, *palette;
    u8 pad0C[0x14];
    u8 *large_image, *small_image, *alternate_image;
    u8 pad2C[0x1C];
    u8 *petrified_palette, *zero_hp_palette;
    u8 pad50[0x4A], field9A, pad9B, field9C, pad9D[7];
    u16 flagsA4;
    u8 padA6[0x12C - 0xA6];
    u16 flags12C, pad12E, flags130;
    u8 pad132[0x50];
    u16 mode;
    u8 pad184[6];
    s16 selected_member;
    u16 selected_squad, pad18E, field190;
    u8 pad192[8];
    u16 selected_cell, field19C;
} FormationMenu;

#define FORMATION_MENU ((FormationMenu *)g_army_org_workspace)

typedef struct {
    u8 pad0[0x10A4];
    struct Mk87 {
        u8 pad0[4];
        u8 shown;
        u8 kind;
        u8 pad6[2];
        s32 x;
        s32 y;
    } mk[3];
} Main87;

typedef struct {
    u8 pad0[6];
    u16 x, y;
    u8 padA, alpha, kind, tile, padE, visible;
} IconSlot;

typedef struct {
    u8 *image;
    u8 *palette;
} IconImages;

extern u8 D_801EE7C4[];
extern u8 D_801EE7A0[];
extern u8 D_80191010[];
extern u8 D_06001BD8[];
extern u8 D_06001A30[];
extern u8 D_06000000[];
extern u8 D_06000060[];
extern u8 D_06000020[];
extern u8 D_06001890[];
extern u8 D_060016F0[];
extern u8 D_06002238[];
extern u8 D_06002050[];
extern u8 D_06001EE8[];
extern u8 D_06001D80[];
extern u8 D_06004FA8[];
extern u8 D_06004EE0[];
extern u8 D_06004C98[];
extern u8 D_8018ECE4[][6];
extern const unsigned char data_000dc3e8[];
extern const u32 D_801EE638[][15];
extern CellOrigin D_801EE38C[];
extern u8 D_80190F81;
extern CombatDrawCommand D_801EEFB0[];
extern CombatDrawCommand D_801EEF70[];
extern CombatDrawCommand D_06005950[];
extern u16 D_801EE378[];

void army_org_set_indexed_panel_color(u8 k);
u16 army_org_count_soldiers_from_hp(u8);
int class_get_icon_index(int, int);

void army_org_draw_effect_icon_pair(u8 slot, s32 origin_x, s32 origin_y);
static s32 func_000ab040(s32 k);

/* === Portrait banks and colors === */

#define LOAD_FORMATION_PALETTE(palette)                                                                 \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette));                                                       \
    COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                    \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                           \
    COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                    \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                           \
    COMBAT_DRAW_PAIR(0xE7000000, 0)

/* Bit 0x80 in the class image table selects the other small portrait bank. */
static inline int alternate_image(u8 id)
{
    return D_8018ECE4[id][0] & 0x80;
}

/* Large portraits start at +0x400 and occupy 0x380 bytes each. */
static inline void draw_large_image(void *palette, s32 icon)
{
    s32 offset = icon * 0x380 + 0x400;
    u8 *texture = FORMATION_MENU->large_image;
    army_org_load_8bit_panel_texture(palette, texture + offset, 32, 28);
}

/* Emit the portrait display list for a single cell. */
static inline void draw_portrait_list(u8 **entries, s32 slot)
{
    CombatDrawCommand *cursor = g_display_list_cursor;
    u8 *address;
    cursor->first = 0xDE000000;
    address = entries[slot];
    g_display_list_cursor = cursor + 1;
    cursor->second = (u32)address;
}

/* Read the member kind from the workspace view at +0x1872. */
static inline int member_kind(u8 *base, s32 index)
{
    return ((ArmyOrgWorkspace *)base)->members[index].kind;
}

/* Use color 5 when both member bits 0x80 and 0x08 are set and overrides are enabled. */
static inline void set_member_color(s32 member, u8 use_color)
{
    s32 color;
    u8 *state;
    u32 bits;

    if (!use_color) {
        color = g_army_org_workspace[0x5E4];
    } else {
        state = g_army_org_workspace;
        bits = ((ArmyOrgWorkspace *)state)->members[member].flags & 0x88;
        if (bits == 0x88) {
            color = 5;
        } else {
            color = state[0x5E4];
        }
    }
    army_org_set_indexed_panel_color(color);
}

/* === Formation geometry and occupants === */

/*
 * Draw the squad at the current matrix. The (x, y) origin positions effect icons in
 * screen coordinates. Draw the mask layout first, then each occupant, its leader mark and
 * any active selection overlay. Draft squads 30 and 31 may refer back to the original
 * squads for commander marks.
 */
void army_org_draw_squad_formation(s32 squad_index, s32 x, s32 y)
{
    struct PositionTable {
        s32 index[16];
    } positions;
    s32 cell;
    s32 origin_x;
    s32 origin_y;
    u8 use_member_color;

    s32 overlay_list;

    u8 *image_base;
    u8 *overlay_image_base;
    s32 image_index;

    u8 zero_hp;
    u8 petrified;
    s32 leader_texture_offset;

    u16 selected_squad;
    u16 overlay_mode;
    u32 layout;
    s32 member;

    u8 portrait_variant;

    u8 color;
    u8 image_class;
    u8 overlay_class;
    u8 primary_class;
    u8 secondary_class;
    u8 overlay_secondary_class;

    void *color_state;

    void *overlay_state;

    void *image_state;
    void *leader_state;

    void *overlay_image_state;
    const CharacterRecord *character_record;

    const ArmyOrgSquad *squad;
    void *cell_state;

    void *selection_state;

    void *initial_state;

    void *large_palette;
    void *small_palette;
    void *overlay_large_palette;
    void *overlay_small_palette;

    CombatDrawCommand *overlay_command;

    origin_y = y;
    origin_x = x;
    /* Translate each four bit mask into a row of D_801EE638, then index by cell. */
    positions = *(const struct PositionTable *)(data_000dc3e8 + 0x30);
    initial_state = g_army_org_workspace;
    /* Only draft 30 always keeps the base draw color at +0x5E4. */
    use_member_color = squad_index != 0x1E;
    squad = &((ArmyOrgWorkspace *)initial_state)->squads[squad_index];
    army_org_set_indexed_panel_color(((u8 *)initial_state)[0x5E4]);

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE3001201, 0x3000);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    /*
     * The layout selects a base display list. Squad flag 0x10 selects its locked variant.
     */
    layout = func_000ab040(squad_index);
    switch (layout) {
    case 0:
        if (squad->flags & 0x10) {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001BD8);
        } else {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001A30);
        }
    default:
        break;
    case 1:
        if (squad->flags & 0x10) {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001BD8);
        } else {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001A30);
        }
        /*
         * Layout 1 adds the six extra masks to the same base as layout 0. Only masks 1, 2
         * and 3 emit extra pieces.
         */
        for (cell = 9; cell < 15; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 1:
                case 2:
                case 3:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        break;
    case 2:
        if (squad->flags & 0x10) {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001890);
        } else {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060016F0);
        }
        /* Layout 2 redraws cells 0 through 2 and extra masks 12 through 14. */
        for (cell = 0; cell < 3; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 3:
                case 7:
                case 11:
                case 15:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        for (cell = 0xC; cell < 15; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 1:
                case 2:
                case 3:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        break;
    case 3:
        if (squad->flags & 0x10) {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002238);
        } else {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06002050);
        }
        /* Layout 3 pairs cells 3 through 5 with extra masks 9 through 11. */
        for (cell = 3; cell < 6; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 3:
                case 7:
                case 11:
                case 15:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        for (cell = 9; cell < 12; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 1:
                case 2:
                case 3:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        break;
    case 4:
        if (squad->flags & 0x10) {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001EE8);
        } else {

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06001D80);
        }
        for (cell = 0; cell < 6; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 3:
                case 7:
                case 11:
                case 15:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        /*
         * This loop reaches index 15. Both reserved_0E and each D_801EE638 row declare
         * only 15 entries. Check that boundary before editing layout 4.
         */
        for (cell = 9; cell < 16; ++cell) {
            if ((cell & 1) == 0) {
                LOAD_FORMATION_PALETTE(D_06000000);
            } else if (squad->flags & 0x10) {
                LOAD_FORMATION_PALETTE(D_06000060);
            } else {
                LOAD_FORMATION_PALETTE(D_06000020);
            }
            {
                s32 kind =
                    ((ArmyOrgWorkspace *)g_army_org_workspace)->squads[squad_index].reserved_0E[cell];
                switch (kind) {
                case 1:
                case 2:
                case 3:
                    COMBAT_DRAW_PAIR(0xDE000000, D_801EE638[positions.index[kind]][cell]);
                    break;
                }
            }
        }
        break;
    }

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0x3000);
    /* === Cell portraits and leader marks === */

    /*
     * Only the first nine positions hold members. Empty cells can still receive an
     * overlay.
     */
    for (cell = 0; cell < 9; cell++) {

        cell_state = g_army_org_workspace;
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        petrified = 0;
        member = ((ArmyOrgWorkspace *)cell_state)->squads[squad_index].members[cell];
        zero_hp = 0;
        if (member != 0xFF) {
            {
                {
                    /*
                     * Frame mask 0x08 can hide the destination occupant during selection.
                     * With projection flag 0x800 the squad must match exactly. Otherwise
                     * draft 30 also qualifies, and flag 0x02 at +0xA4 bypasses this test
                     * for both squads.
                     */
                    if (((FormationMenu *)cell_state)->field9C == 1)
                        goto check_alternate;
                    if (((FormationMenu *)cell_state)->flags130 & 0x800) {
                        if (squad_index != ((FormationMenu *)cell_state)->selected_squad)
                            goto check_alternate;
                        if (((FormationMenu *)cell_state)->field9A != 1)
                            goto check_alternate;
                    } else {
                        if (((FormationMenu *)cell_state)->flagsA4 & 2)
                            goto check_alternate;
                        if (squad_index != 30 && squad_index != ((FormationMenu *)cell_state)->selected_squad)
                            goto check_alternate;
                        if (((FormationMenu *)cell_state)->field9A != 1)
                            goto check_alternate;
                    }
                    if (cell != ((FormationMenu *)cell_state)->selected_cell)
                        goto check_alternate;
                    if ((((FormationMenu *)cell_state)->flags12C & 8))
                        goto overlay;
                }
            check_alternate:;
                {
                    u8 *menu = g_army_org_workspace;
                    /*
                     * In view 1 the source cell at +0x19C blinks on the opposite half of
                     * the cycle. The two squad path checks the source squad at +0x190.
                     */
                    if (((FormationMenu *)menu)->mode != 1)
                        goto draw_portrait;
                    if (((FormationMenu *)menu)->flags130 & 0x800) {
                        if (squad_index != ((FormationMenu *)menu)->field190)
                            goto draw_portrait;
                        if (menu[0x9A] != 1)
                            goto draw_portrait;
                    } else {
                        if (squad_index != 30 && squad_index != ((FormationMenu *)menu)->selected_squad)
                            goto draw_portrait;
                        if (menu[0x9A] != 1)
                            goto draw_portrait;
                    }
                    if (cell != ((FormationMenu *)menu)->field19C)
                        goto draw_portrait;
                    if (!(((FormationMenu *)menu)->flags12C & 8))
                        goto overlay;
                }
            draw_portrait:;
                {
                    {
                        /*
                         * Soldiers use class pair (1, 1) and an image based on group
                         * count. Status bit 0x04 still applies but this branch clears
                         * zero_hp.
                         */
                        if ((member != 0xFF) & (member >= 100)) {
                            image_index = (u16)army_org_count_soldiers_from_hp((u8)member) - 1;
                            if (image_index < 0)
                                image_index = 0;
                            secondary_class = 1;
                            primary_class = 1;
                            zero_hp = 0;
                            petrified = D_80191010[member] & 4;
                        } else {
                            character_record = &g_player_character_records[member].record;
                            primary_class = character_record->primary_class_id;
                            secondary_class = character_record->secondary_class_id;
                            image_index = class_get_icon_index((s32)primary_class, (s32)secondary_class) & 0xFF;
                            petrified = character_record->status_flags & CHARACTER_STATUS_PETRIFIED;
                            zero_hp = character_record->hp == 0;
                        }
                        if (member != 0xFF) {
                            set_member_color(member, use_member_color);
                            image_state = g_army_org_workspace;
                            /*
                             * Both portrait sizes give the zero HP palette priority over
                             * petrification.
                             */
                            if (member_kind(image_state, member) == 3) {
                                if ((u8)zero_hp) {
                                    large_palette = ((FormationMenu *)image_state)->zero_hp_palette + 0x400;
                                } else if (petrified != 0) {
                                    large_palette = ((FormationMenu *)image_state)->petrified_palette + 0x400;
                                } else {
                                    large_palette = ((FormationMenu *)image_state)->large_image + 0x200;
                                }
                                draw_large_image(large_palette, image_index);

                                draw_portrait_list((u8 **)D_801EE7C4, cell);
                            } else {
                                {
                                    s32 related;
                                    /*
                                     * Use the primary class image only when its related
                                     * class equals the secondary.
                                     */
                                    related = (int)g_class_records[primary_class].related_class_id -
                                              (int)secondary_class;
                                    image_class = secondary_class;
                                    if (related == 0)
                                        image_class = primary_class;
                                }
                                if (alternate_image(image_class)) {
                                    image_base = ((FormationMenu *)image_state)->alternate_image;
                                } else {
                                    image_base = ((FormationMenu *)image_state)->small_image;
                                }

                                /*
                                 * Status palettes reserve +0x200 for alternate small
                                 * images and +0x400 for large ones.
                                 */
                                if ((u8)zero_hp) {
                                    if (alternate_image(image_class)) {
                                        small_palette =
                                            FORMATION_MENU->zero_hp_palette + 0x200;
                                        goto draw_small_portrait;
                                    }
                                    small_palette = FORMATION_MENU->zero_hp_palette;

                                } else if (petrified != 0) {
                                    if (alternate_image(image_class)) {
                                        small_palette =
                                            FORMATION_MENU->petrified_palette + 0x200;
                                        goto draw_small_portrait;
                                    }
                                    small_palette = FORMATION_MENU->petrified_palette;

                                } else {
                                    small_palette = image_base + 0x200;
                                draw_small_portrait:
                                    ;
                                }
                                army_org_load_8bit_panel_texture(small_palette,
                                              image_base + (image_index * 0x180 + 0x400), 16, 24);

                                draw_portrait_list((u8 **)D_801EE7A0, cell);
                                COMBAT_DRAW_PAIR(0xE7000000, 0);
                            }
                            leader_state = g_army_org_workspace;
                            /*
                             * The stored leader cell controls the mark. A squad in legion
                             * slot zero gets texture offset 0x50. For replacement rules
                             * see army_org_check_formation_action. In view 2, zero
                             * leadership gives message 0x24 and a commander replacement
                             * lacking leadership 2 can produce 0x81.
                             */
                            if (((ArmyOrgWorkspace *)leader_state)->squads[squad_index].leader == cell) {
                                {
                                    u8 *menu;
                                    s32 is_current, enabled;
                                    s32 flags;
                                    s32 pending;
                                    u16 chosen;
                                    CombatDrawCommand *commands = g_display_list_cursor;
                                    CombatDrawCommand *entry0, *entry1;
                                    ((u32 *)commands)[1] = 0;
                                    entry0 = g_display_list_cursor;
                                    ((u32 *)commands)[0] = 0xE3001201;
                                    ((u32 *)commands)[2] = 0xDE000000;
                                    g_display_list_cursor = entry0 + 1;
                                    ((u32 *)commands)[3] = (u32)D_06004FA8;
                                    entry1 = g_display_list_cursor;
                                    g_display_list_cursor = entry1 + 1;
                                    /*
                                     * Halfword index 0x98 reads +0x130. In the two squad
                                     * editor the low bytes at +0x193 and +0x195 recover
                                     * the original squad IDs for drafts 30 and 31.
                                     */
                                    flags = ((u16 *)leader_state)[0x98];
                                    if ((flags & 0x800) && (u32)(squad_index - 30) < 2) {
                                        chosen = squad_index == 30 ? ((u8 *)leader_state)[0x193]
                                                                   : ((u8 *)leader_state)[0x195];
                                        {
                                            s32 selected_index = (u8)chosen;
                                            s32 legion;
                                            ArmyOrgWorkspace *table;
                                            leader_state = g_army_org_workspace;
                                            table = (ArmyOrgWorkspace *)leader_state;
                                            legion = table->squads[selected_index].legion;
                                            leader_texture_offset = 0;
                                            if (legion != 255) {
                                                /*
                                                 * Negating the equality gives either all
                                                 * bits or zero before masking to 0x50.
                                                 */
                                                leader_texture_offset =
                                                    -(table->legions[legion].squads[0] ==
                                                      selected_index) &
                                                    0x50;
                                            }
                                        }
                                    } else {
                                        menu = g_army_org_workspace;
                                        enabled = (((FormationMenu *)menu)->flags130 >> 4) & 1;
                                        is_current = (squad_index == 30);
                                        pending = enabled & is_current;
                                        if (pending) {
                                            /*
                                             * For draft 30 with projection bit 0x10,
                                             * action 32 uses the first original ID. Other
                                             * actions use the current selection.
                                             */
                                            chosen = *(s32 *)(menu + 0x1bd4) == 32 ? menu[0x193]
                                                                                   : menu[0x18d];
                                            {
                                                s32 selected_index = (u8)chosen;
                                                s32 legion;
                                                ArmyOrgWorkspace *table;
                                                leader_state = g_army_org_workspace;
                                                table = (ArmyOrgWorkspace *)leader_state;
                                                legion = table->squads[selected_index].legion;
                                                leader_texture_offset = 0;
                                                if (legion != 255) {
                                                    leader_texture_offset =
                                                        -(table->legions[legion].squads[0] ==
                                                          selected_index) &
                                                        0x50;
                                                }
                                            }
                                        } else {
                                            s32 local_index = squad_index;
                                            ArmyOrgWorkspace *table = (ArmyOrgWorkspace *)menu;
                                            s32 legion = table->squads[local_index].legion;
                                            leader_texture_offset = 0;
                                            if (legion != 255) {
                                                leader_texture_offset =
                                                    -(table->legions[legion].squads[0] == local_index) &
                                                    0x50;
                                            }
                                        }
                                    }
                                }

                                COMBAT_DRAW_PAIR(0xFD500000,
                                                 (s32)(leader_texture_offset + (u32)D_06004EE0));
                                COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                                COMBAT_DRAW_PAIR(0xE6000000, 0);
                                COMBAT_DRAW_PAIR(0xF3000000, 0x07027800);
                                COMBAT_DRAW_PAIR(0xE7000000, 0);
                                COMBAT_DRAW_PAIR(0xF5400200, 0);
                                COMBAT_DRAW_PAIR(0xF2000000, 0x3C024);
                                COMBAT_DRAW_PAIR(0x01004008, (s32)((cell << 6) + (u32)D_06004C98));
                                COMBAT_DRAW_PAIR(0x06000204, 0x406);
                                COMBAT_DRAW_PAIR(0xE7000000, 0);
                            }
                            selection_state = g_army_org_workspace;
                            /*
                             * With effects enabled and list mode 1, align the first pair
                             * to the selected member.
                             */
                            if ((((u8 *)selection_state)[0x1E2D] != 0) &&
                                (((u8 *)selection_state)[0x14D] == 1) &&
                                (member == ((FormationMenu *)selection_state)->selected_member)) {
                                {
                                    CellOrigin *position = &D_801EE38C[cell];
                                    army_org_draw_effect_icon_pair(0, origin_x + position->x + 12,
                                                  origin_y + position->y - 32);
                                }

                                COMBAT_DRAW_PAIR(0xE7000000, 0);
                                COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
                                COMBAT_DRAW_PAIR(0xE3000C00, 0x80000);
                            }
                        }
                    }
                }
            }
        }
    /* === Selected member preview === */

    overlay:;
        overlay_state = g_army_org_workspace;
        selected_squad = ((FormationMenu *)overlay_state)->selected_squad;
        member = ((FormationMenu *)overlay_state)->selected_member;
        /*
         * Require active state 1, the current cell and a clear +0x9C. Views 0 and 6
         * suppress the overlay. Bit 0x800 restricts it to the selected squad even for
         * draft 30.
         *
         * The move validator separately tests neighbors for a moving or displaced large
         * member and keeps leaders in their formations. For cross squad swaps, each
         * resulting slot cost must stay below six.
         */
        if ((((squad_index == selected_squad) | (squad_index == 0x1E)) != 0) &&
            (((FormationMenu *)overlay_state)->field9A == 1) &&
            (cell == ((FormationMenu *)overlay_state)->selected_cell) &&
            (((FormationMenu *)overlay_state)->field9C == 0)) {
            overlay_mode = ((FormationMenu *)overlay_state)->mode;
            if (((overlay_mode != 0) & (overlay_mode != 6)) &&
                (!(((FormationMenu *)overlay_state)->flags130 & 0x800) ||
                 (squad_index == selected_squad))) {
                if (member == 0) {
                    /*
                     * The reserve byte chooses image 0 for zero or one, 1 for two and 2
                     * for three or more. This path leaves the cell's status palette flags
                     * as they were.
                     */
                    portrait_variant = D_80190F81;
                    if (portrait_variant == 0) {
                        image_index = 0;
                    } else {
                        image_index = 2;
                        if (portrait_variant < 3U) {
                            image_index = portrait_variant - 1;
                        }
                    }
                    overlay_secondary_class = 1;
                    primary_class = 1;
                } else if (member >= 0x64) {
                    overlay_secondary_class = 1;
                    primary_class = 1;
                    image_index = (army_org_count_soldiers_from_hp(member & 0xFF) & 0xFFFF) - 1;
                    zero_hp = 0;
                    petrified = ((u8 *)0x80191010)[member] & CHARACTER_STATUS_PETRIFIED;
                } else {
                    character_record = &g_player_character_records[member].record;
                    primary_class = character_record->primary_class_id;
                    overlay_secondary_class = character_record->secondary_class_id;
                    image_index = class_get_icon_index((s32)primary_class, (s32)overlay_secondary_class) & 0xFF;
                    petrified = character_record->status_flags & CHARACTER_STATUS_PETRIFIED;
                    zero_hp = character_record->hp == 0;
                }
                /* The empty ID skips drawing here, after the image selection above. */
                if (member != 255) {
                    {
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        /*
                         * Draw the proposed occupant at alpha 0x80 with the same cell
                         * lists as the base portrait.
                         */
                        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF80);
                        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
                        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                        overlay_image_state = g_army_org_workspace;
                        if (member_kind(overlay_image_state,
                                        ((FormationMenu *)overlay_image_state)->selected_member) == 3) {
                            if ((u8)zero_hp) {
                                overlay_large_palette =
                                    ((FormationMenu *)overlay_image_state)->zero_hp_palette + 0x400;
                            } else if (petrified != 0) {
                                overlay_large_palette =
                                    ((FormationMenu *)overlay_image_state)->petrified_palette + 0x400;
                            } else {
                                overlay_large_palette =
                                    ((FormationMenu *)overlay_image_state)->large_image + 0x200;
                            }
                            draw_large_image(overlay_large_palette, image_index);
                            overlay_command = g_display_list_cursor;
                            overlay_command->first = 0xDE000000;
                            overlay_list = (u32)((const u8 **)D_801EE7C4)[cell];
                        } else {
                            {
                                s32 related;
                                related = (int)g_class_records[primary_class].related_class_id -
                                          (int)overlay_secondary_class;
                                overlay_class = overlay_secondary_class;
                                if (related == 0)
                                    overlay_class = primary_class;
                            }
                            if (alternate_image(overlay_class)) {
                                overlay_image_base = ((FormationMenu *)overlay_image_state)->alternate_image;
                            } else {
                                overlay_image_base = ((FormationMenu *)overlay_image_state)->small_image;
                            }

                            if ((u8)zero_hp) {
                                if (alternate_image(overlay_class)) {
                                    overlay_small_palette =
                                        FORMATION_MENU->zero_hp_palette + 0x200;
                                    goto draw_small_overlay;
                                }
                                overlay_small_palette =
                                    FORMATION_MENU->zero_hp_palette;

                            } else if (petrified != 0) {
                                if (alternate_image(overlay_class)) {
                                    overlay_small_palette =
                                        FORMATION_MENU->petrified_palette + 0x200;
                                    goto draw_small_overlay;
                                }
                                overlay_small_palette =
                                    FORMATION_MENU->petrified_palette;

                            } else {
                                overlay_small_palette = overlay_image_base + 0x200;
                            draw_small_overlay:
                                ;
                            }
                            army_org_load_8bit_panel_texture(overlay_small_palette,
                                          overlay_image_base + (image_index * 0x180 + 0x400), 16,
                                          24);
                            overlay_command = g_display_list_cursor;
                            overlay_command->first = 0xDE000000;
                            overlay_list = (u32)((const u8 **)D_801EE7A0)[cell];
                        }
                        g_display_list_cursor = overlay_command + 1;
                        overlay_command->second = overlay_list;
                    }
                }
            }
        }
    }
}

/* === Slot highlights and roster markers === */

/* Draw the 32 by 32 highlight at the current squad position. */
void army_org_draw_squad_slot_highlight(void) {
    CombatDrawCommand *g = g_display_list_cursor;
    u8 *s = g_army_org_workspace;
    u8 *pal;
    u8 *img;
    g->first = 0xDE000000;
    g->second = (u32)D_801EEFB0;
    pal = (*(u8 * *)((u8 *)(s) + (8)));
    img = (*(u8 * *)((u8 *)(s) + (4)));
    g_display_list_cursor = g + 1;
    army_org_load_4bit_panel_texture(pal + 0x1C0, img + 0x1668, 32, 32, 3);
    g = g_display_list_cursor++;
    g->first = 0x01004008;
    g->second = (u32)D_801EEF70;
    g = g_display_list_cursor++;
    g->first = 0x06000204;
    g->second = 0x406;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xD7000000;
    g->second = 0x80008000;
}

/* Draw marker i from +0x10A4, with a kind icon and an optional extra icon when shown. */
void army_org_draw_roster_marker(s32 i) {
    struct Mk87 *e = &((Main87 *)g_army_org_workspace)->mk[i];
    s32 x;
    s32 y;
    army_org_set_indexed_panel_color(3);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = ((u32)D_06005950); };
    /* Kind 9 uses alpha 0xA6 for the base icon only. */
    if (e->kind == 9) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (0xFFFFFFA6); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0x504240); };
    }
    x = e->x;
    y = e->y;
    army_org_draw_panel_icon(x, y, 0x45);
    if (e->kind == 9) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (0xFFFFFFFF); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0xF0A7008); };
    }
    if (e->kind != 0) {
        s32 k = e->kind - 1;
        army_org_load_4bit_panel_texture(FORMATION_MENU->palette + D_801EE378[k],
                                 FORMATION_MENU->image + (k * 0x58 + 0x630), 0x10, 0x10, 2);
        army_org_draw_panel_icon((x + 8), y - 8, 0x3F);
    }
    if (e->shown) {
        army_org_load_4bit_panel_texture(FORMATION_MENU->palette + D_801EE378[3],
                                 FORMATION_MENU->image + 0x738, 0x10, 0x10, 2);
        army_org_draw_panel_icon(x, y, 0x3F);
    }
}

/* === Effects on members and squads === */

#define SLOT(menu, offset, i) (&((IconSlot *)((menu) + (offset)))[i])

#define ICON_PALETTE(palette) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Load the palette for one effect layer. */
static inline void load_icon_palette(u8 *palette)
{
    ICON_PALETTE(palette);
}

#define ICON_IMAGE(image, extent, tile, size) { \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(image)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, (extent)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((tile), 0x80200); \
    COMBAT_DRAW_PAIR(0xF2000000, (size)); \
}

/*
 * Draw two adjacent IconSlot records relative to the supplied origin. The slot argument
 * is the index of the first 0x10 byte record at +0x1E30. Each record has its own
 * visibility, position and alpha.
 */
void army_org_draw_effect_icon_pair(u8 slot, s32 origin_x, s32 origin_y)
{
    u8 *menu = g_army_org_workspace;
    IconSlot *icon = SLOT(menu, 0x1E30, slot);
    IconImages *images = *(IconImages **)(menu + 0x1E28);
    s16 x, y;
    u8 kind;
    s32 overlay_slot;

    if (icon->visible) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        /* The base palette always tests the kind at +0x1E4C, even for later pairs. */
        if (menu[0x1E4C] == 6 || menu[0x1E4C] == 7) {
            load_icon_palette(images->palette + 0x60);
        } else {
            load_icon_palette(images->palette);
        }
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | icon->alpha);
        x = icon->x + origin_x;
        y = icon->y + origin_y;
        /* The tile number advances the image pointer by 0x200 bytes per tile. */
        ICON_IMAGE(images->image + (icon->tile << 9), 0x070FF400, 0xF5400400, 0x7C07C);
        army_org_draw_panel_icon(x, y, 0x55);
    }

    overlay_slot = slot;
    {
        u8 *overlay_menu = g_army_org_workspace;
        IconSlot *overlay = SLOT(overlay_menu, 0x1E40, overlay_slot);

        if (overlay->visible) {
            kind = overlay->kind;
            if (kind >= 9) {
                x = overlay->x + origin_x;
                y = overlay->y + origin_y;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | overlay->alpha);
                /*
                 * All pairs read the same signed result at +0x2500. Positive results
                 * select rows seven pixels apart, negative results columns 16 pixels
                 * apart. Zero draws neither.
                 */
                if (*(s32 *)(overlay_menu + 0x2500) > 0) {
                    ICON_PALETTE(images->palette + 0x20);
                    ICON_IMAGE(images->image + 0x800, 0x07133800, 0xF5400200, 0x3C130);
                    PANEL_RECT(x, y, x + 16, y + 7, 0, (kind - 9) * 7);
                    PANEL_RECT(x, y + 7, x + 16, y + 14, 0, 63);
                } else if (*(s32 *)(overlay_menu + 0x2500) < 0) {
                    ICON_PALETTE(images->palette + 0x40);
                    ICON_IMAGE(images->image + 0xA68, 0x07067400, 0xF5400400, 0x7C030);
                    PANEL_RECT(x, y, x + 16, y + 7, (kind - 18) * 16, 0);
                    PANEL_RECT(x, y + 7, x + 17, y + 13, 0, 7);
                }
            }
        }
    }
}

/*
 * Walk squad k in cell order. Occupied cells consume two effect records each, so a gap
 * advances the position table alone.
 */
void army_org_draw_squad_effect_icons(s32 k, s32 x, s32 y) {
    CellOrigin *position;
    s32 j = 0;
    s32 i = 0;
    s32 o = k * sizeof(ArmyOrgSquad);
    s32 none = 0xFF;
    for (position = D_801EE38C; i < 9; i++, position++) {
        if (((ArmyOrgWorkspace *)(g_army_org_workspace + o + i))->squads[0].members[0] != none) {
            army_org_draw_effect_icon_pair(j, x + position->x + 12, y + position->y - 32);
            j += 2;
        }
    }
}

/* === Layout selection and movement icon === */

/*
 * Return the layout for squad k. A row passes when its three masks AND to 0x0F. Both rows
 * passing gives 0 or 1 according to the six extra masks. Only the first gives 3, only the
 * second gives 2 and neither gives 4.
 */
static s32 func_000ab040(s32 k) {
    ArmyOrgSquad *p = &ARMY_ORG_WORKSPACE->squads[k];
    s32 r;
    /*
     * The mask builder starts cells at 0x0F and extras at zero. A kind 3 member in cells
     * 0 through 5 sets bits in the extra masks. In cells 3 through 8 it also masks the
     * preceding row, using 3 in the same column, 7 to the left and 0x0B to the right
     * where present.
     */
    if ((p->reserved_0E[0] & p->reserved_0E[1] & p->reserved_0E[2]) == 0xF) {
        if ((p->reserved_0E[3] & p->reserved_0E[4] & p->reserved_0E[5]) == 0xF) {
            r = (p->reserved_0E[9] | p->reserved_0E[10] | p->reserved_0E[11] | p->reserved_0E[12] | p->reserved_0E[13] | p->reserved_0E[14]) != 0;
        } else {
            r = 3;
        }
    } else {
        r = 4;
        if ((p->reserved_0E[3] & p->reserved_0E[4] & p->reserved_0E[5]) == 0xF) {
            r = 2;
        }
    }
    return r;
}

/*
 * Draw a one based movement icon at (x + 10, y) from a grid of three columns. Zero skips
 * drawing.
 */
void army_org_draw_squad_movement_icon(u8 icon, s32 x, s32 y) {
    s32 index = icon - 1;
    if (icon == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(FORMATION_MENU->palette + 0x400, FORMATION_MENU->image + 0x3548, 0x40, 0x24, 2);
    /*
     * For priority changes see army_org_get_squad_movement_type. It fills five initially
     * zero bytes in occupied cell order. army_resolve_squad_movement_type picks the first
     * of seven D_80186FBC entries present in any byte, falling back to 7.
     */
    PANEL_RECT(x + 10, y, x + 27, y + 12, index % 3 * 17, index / 3 * 12);
}
