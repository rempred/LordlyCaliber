/*
 * Army organization menu lifecycle. Entry expands the resident army records into a shared
 * workspace. The update loop drives roster selection, action pages, dialogs and help. All
 * three terminal routes repack the workspace before releasing it.
 *
 * ArmyMenuWork covers the controller fields in the 0x2528 byte allocation. The live mode,
 * phase and step are at +0x120. ArmyOrgSelection overlays the cursors at +0x134,
 * ArmyOrgWindowList holds ten windows at +0x650 and ArmyOrgWorkspace exposes the legion
 * and squad arrays at +0x10D4 and +0x117C.
 *
 * For roster limit changes, check the entry test, list lengths, draft rows and record
 * conversion together. For class changes, check both the unlock scan in mode 0 and the
 * interactive test in army_org_can_change_class. A visible choice can still fail
 * confirmation.
 */

#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_selection_message.h"
#include "game/army_org_window.h"
#include "game/ovl01_sprite.h"

typedef struct BootSlot {
    struct BootSlot *parent;
    u16 state;
    u16 field06;
} BootSlot;

/*
 * DialogData views the tail of the text allocation built by army_org_prepare_window_text.
 */
typedef struct {
    u8 reserved[0x5C0];
    u8 state, position, furthest, advance, limit, field_5C5, choiceMode;
} DialogData;

/* The page loader writes action and submenu as signed x and y in each ten byte entry. */
typedef struct {
    s16 field_00, field_02, action, submenu, field_08;
} MenuEntry;

typedef struct {
    MenuEntry entries[8];
    s32 selected, count;
    u8 tail[4];
} ArmyMenu;

typedef struct {
    s16 mode, phase, step;
} MenuState;

typedef struct {
    s16 x, y, field_04;
} MenuPoint;

typedef struct {
    MenuPoint *points;
    s16 x, y;
    u8 disabled[48];
    s32 count, selected;
} MenuPointList;

typedef struct {
    void *resources[25];
    u8 pad_064[0x4];
    void *resources_68[2];
    u8 pad_070[0x8];
    s32 field_78;
    u8 pad_07C[0x4];
    void *resource_80;
    u8 pad_084[0x4];
    s8 field_88;
    u8 pad_089[0x7];
    u16 field_90;
    u8 pad_092[0x6];
    s8 field_98;
    u8 field_99;
    u8 field_9A;
    u8 field_9B;
    s8 field_9C;
    u8 pad_09D[0x1];
    s8 field_9E;
    u8 field_9F;
    u8 field_A0;
    u8 field_A1;
    u8 field_A2;
    u8 pad_0A3[0x1];
    u16 field_A4;
    u16 depth;
    MenuState saved[20];
    MenuState current;
    u8 pad_126[0x2];
    s32 field_128;
    u16 field_12C;
    u16 field_12E;
    u16 field_130;
    u8 pad_132[0x2];
    u16 field_134;
    u8 pad_136[0x2];
    u16 field_138;
    u16 field_13A;
    u8 pad_13C[0x8];
    u32 field_144;
    u32 field_148;
    u8 pad_14C[0x1];
    s8 field_14D;
    u8 pad_14E[0x34];
    u16 field_182;
    u8 pad_184[0x6];
    u16 field_18A;
    u16 squad_index;
    u16 legion_index;
    u16 field_190;
    u8 pad_192[0x8];
    u16 field_19A;
    u8 pad_19C[0x8];
    u16 saved_18A;
    u8 pad_1A6[0x2];
    u16 field_1A8;
    u16 field_1AA;
    u8 pad_1AC[0x10C];
    s32 field_2B8;
    s32 field_2BC;
    u8 pad_2C0[0x326];
    u8 level_5E6;
    u8 pad_5E7[0x21];
    u8 field_608;
    s8 field_609;
    u8 field_60A;
    u8 pad_60B[0x2];
    s8 field_60D;
    u8 pad_60E[0x2];
    MenuPointList point_list;
    u8 pad_650[0xA5C];
    s32 field_10AC;
    u8 pad_10B0[0xC];
    s32 field_10BC;
    u8 pad_10C0[0x4];
    s16 field_10C4;
    u16 field_10C6;
    u8 pad_10C8[0x966];
    u8 field_1A2E;
    u8 pad_1A2F[0x89];
    ArmyMenu menus[3];
    s16 field_1BCC, field_1BCE;
    s32 index, action;
    u8 field_1BD8;
    u8 pad_1BD9[0x253];
    u8 field_1E2C;
    u8 field_1E2D;
    u8 pad_1E2E[0x6BE];
    u16 field_24EC;
    u8 pad_24EE[0x2];
    void *resources_24F0[2];
} ArmyMenuWork;

#define MENUS(base) ((ArmyMenuWork *)(base))
#define MENU_WORK MENUS(g_army_org_workspace)

extern u8 D_801939D0;
extern u8 D_801939D3;
extern u8 D_801939D8;
extern u8 D_801936E0;
extern u8 cold_087200_rom_end[];
/* The last archive block ends at the ROM start of overlay 02. */
extern const u8 data_000e44bc[0x434];
extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;
extern u16 D_800C4B28;
extern BootSlot *D_800C4BBC;

extern void *resource_alloc(u32 bytes);
extern void memset_00023780(void *destination, s32 count);
extern void func_0006e810(void);
extern void func_000b3438(void);
extern void army_org_set_roster_draw_order(s8 first, s8 second, s8 third, s8 fourth, u8 fifth);
extern void army_org_rebuild_formation_draw_masks(s32 squad);
extern void army_org_compact_member_order(void);
extern void army_org_compact_squad_order(void);
extern void army_org_compact_legion_order(void);
extern u16 army_org_build_free_member_list(void);
extern u16 army_org_build_independent_squad_list(void);
extern void army_org_build_legion_list(void);
extern void army_org_restore_member_selection(void);
extern void func_000B8DE0(void);
extern void army_org_reset_menu_pages(void);
extern void func_001BAE48(void);
extern void func_001C9074(void);
void *func_000016C4(void *ptr);
void func_00019e10(void);
void D_80197DB8(void);
void func_000c1d68(void);
void D_80221CB8(void);
void func_001BAC6C(void);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void *resource_load_decompressed(u32);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void *resource_free(void *);
void army_org_build_warm_and_dark_palettes(void);
void func_000c3dac(void);
s32 story_event_read_masked_rom_word(s32);
s32 func_0005c110(s32);
s32 army_org_get_roster_excess_counts(u8 *a, u8 *b);
void army_org_save_selection_and_load_menu_page(s32, s32);
void army_org_ensure_action_window(void);
void army_org_open_menu_status_windows(void);
s32 army_org_check_menu_input_mask_0x2020(void);
void army_org_close_window_by_id(s32);
void func_000c4a40(void *, s32);
void army_org_create_selection_panel(void);
u8 *army_org_find_window(s32 id);
void army_org_set_window_start_bounds(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom);
void army_org_update_primary_selection(u8, u8);
unsigned char army_org_get_legion_menu_flag(void);
void army_org_show_message_at(s32, u8);
void army_org_init_inventory_categories(void);
void army_org_close_inventory_windows(void);
s32 army_org_read_menu_direction(void);
void army_org_dispatch_menu_action(void);
void army_org_show_message_with_choice(s32, s32);
u8 *army_org_find_last_occupied_window(void);
void army_org_refresh_formation_menu_marker(u16 squad);
s32 army_org_find_window_index(s32);
void army_org_open_two_choice_window(u8 *o);
void army_org_open_three_choice_window(u8 *o);
void func_001BA140(void);
void army_org_update_window_transitions(void);
s32 func_000c4eb4(MenuPointList *list);
u16 func_000c53a8(ArmyOrgSelectionCursor *menu);
void func_000c71e0(void);

#define ARMY_ORG_ARCHIVE_END (data_000e44bc + sizeof(data_000e44bc))
#define ARMY_ORG_ARCHIVE_SIZE ((u32)ARMY_ORG_ARCHIVE_END - (u32)cold_087200_rom_end)

/* === Entry and roster expansion === */

/*
 * Allocate and clear the menu workspace, reserve the archive buffer and rebuild the lists
 * from resident records. Initialize the cursor for normal entry or restore the saved
 * selection when D_801939D0 is 1. Mode 0 loads the archive contents on update.
 */
void army_org_init_menu(void)
{
    s32 index;
    s32 slot;
    void *archive;

    /*
     * The allocation extends beyond ArmyOrgWorkspace to include effect and portrait
     * state.
     */
    g_army_org_workspace = resource_alloc(0x2528);
    memset_00023780(g_army_org_workspace, 0x2528);
    archive = resource_alloc(ARMY_ORG_ARCHIVE_SIZE);
    {
        u8 *workspace = g_army_org_workspace;
        u8 *next_workspace;
        workspace[0x60B] = 0;
        next_workspace = g_army_org_workspace;
        MENUS(workspace)->resources[0] = archive;
        MENUS(workspace)->field_12E = 0;
        next_workspace[0x88] = 1;
    }
    MENU_WORK->field_1BD8 = 0;
    MENU_WORK->resources[13] = MENU_WORK->resources[14] = 0;
    MENU_WORK->field_24EC = 0;
    MENU_WORK->resources_24F0[0] = MENU_WORK->resources_24F0[1] = 0;
    MENU_WORK->resources_68[0] = MENU_WORK->resources_68[1] = 0;
    func_0006e810();
    {
        u8 *motion, *selection, *flags, *cursor;
        motion = g_army_org_workspace;
        motion[0x609] = 3;
        selection = g_army_org_workspace;
        /*
         * Depth counts saved triples. The current state starts outside the stack in mode
         * 0.
         */
        MENUS(motion)->depth = 0;
        MENUS(motion)->current.mode = 0;
        MENUS(motion)->current.phase = 0;
        MENUS(motion)->current.step = 0;
        *(float *)(motion + 0x5F0) = *(float *)(motion + 0x5F4) = 0.0f;
        *(float *)(motion + 0x5F8) = *(float *)(motion + 0x5FC) = *(float *)(motion + 0x600) = *(float *)(motion + 0x604) = 0.0f;
        selection[0x9E] = 1;
        flags = g_army_org_workspace;
        *(s32 *)(selection + 0x5E0) = 0;
        *(s32 *)(selection + 0x2B0) = *(s32 *)(selection + 0x2B4) = 0;
        flags[0x9C] = 0;
        cursor = g_army_org_workspace;
        *(u16 *)(flags + 0xA4) = 0;
        cursor[0x60D] = 0;
    }
    D_801939D3 = 0;
    D_801939D8 = 0;
    MENU_WORK->field_99 = 0;
    {
        u8 *lists, *slots, *indices;
        s32 offset;

        /*
         * Both list cursors have a 0x20 byte stride. A duration of 255 bypasses the
         * increment logic at the end of the update.
         */
        for (index = 0; index < 2; index++) {
            memset_00023780(g_army_org_workspace + 0x134 + index * 0x20, 0x20);
            offset = index * 0x20;
            lists = g_army_org_workspace;
            *(s32 *)(lists + offset + 0x144) = ARMY_ORG_EMPTY_SLOT;
        }
        lists[0x14D] = 0;
        slots = g_army_org_workspace;
        /*
         * Start on member page 2. The view at +0x182 can later diverge from the page at
         * +0x134.
         */
        *(u16 *)(lists + 0x182) = 2;
        *(u16 *)(lists + 0x136) = 14;
        *(u16 *)(lists + 0x134) = 2;
        *(u16 *)(lists + 0x138) = 2;
        slots[0x97] = 0;
        indices = g_army_org_workspace;
        *(u16 *)(slots + 0x198) = 0;
        *(u16 *)(indices + 0x13A) = 0;
        *(u16 *)(indices + 0x184) = 0;
        *(u16 *)(indices + 0x186) = 0;
        /*
         * These first IDs come from the cleared allocation. The populated lists supply
         * them again after unpack.
         */
        *(u16 *)(indices + 0x18A) = indices[0x1A2E];
        *(u16 *)(indices + 0x18C) = (indices + (*(u16 *)(indices + 0x13A)))[0x1A92];
        *(u16 *)(indices + 0x18E) = (indices + (*(u16 *)(indices + 0x13A)))[0x1AB0];
        *(u16 *)(indices + 0x1A4) = (*(u16 *)(indices + 0x18A));
        indices[0x98] = 0;
    }
    func_000b3438();
    MENU_WORK->field_9A = 0;
    /*
     * Row 30 is the first draft squad. The draw order is members, independent squads,
     * legion slots, page controls and extras.
     */
    MENU_WORK->field_190 = 30;
    MENU_WORK->field_1A8 = 0;
    army_org_set_roster_draw_order(1, 2, 3, 0, 4);
    MENU_WORK->field_2B8 = 0;
    MENU_WORK->field_2BC = 0;
    ARMY_ORG_WORKSPACE->independent_squads = 0;
    ARMY_ORG_WORKSPACE->legion_count = 0;
    /*
     * Initialize the 30 player rows. Each has nine cell IDs with 0xFF for gaps, a leader
     * cell and ten halfword item IDs with zero for gaps.
     */
    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        u8 *member = g_army_org_workspace + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads) +
                     index * sizeof(ArmyOrgSquad) + ARMY_ORG_SQUAD_FORMATION_SLOTS - 1;
        squad->flags = 0;
        squad->legion = ARMY_ORG_EMPTY_SLOT;
        squad->leader = ARMY_ORG_EMPTY_SLOT;
        squad->source = ARMY_ORG_EMPTY_SLOT;
        for (slot = ARMY_ORG_SQUAD_FORMATION_SLOTS - 1; slot >= 0; slot--) {
            member[ARMY_ORG_OFFSETOF(ArmyOrgSquad, members)] = ARMY_ORG_EMPTY_SLOT;
            member--;
        }
        for (slot = 9; slot >= 0; slot--) {
            squad->items[slot] = 0;
        }
    }
    ARMY_ORG_WORKSPACE->independent_squads = 0;
    /*
     * Clear all 12 legion rows, each with five squad slots. Record conversion visits ten
     * rows, the menu list holds six IDs and the editor uses row 10 as a draft.
     */
    for (index = 0; index < ARMY_ORG_LEGION_CAPACITY; index++) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[index];
        u8 *squad_slot = g_army_org_workspace + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions) +
                         index * sizeof(ArmyOrgLegion) + ARMY_ORG_LEGION_SQUAD_SLOTS - 1;
        legion->count = legion->capacity = 0;
        legion->source = ARMY_ORG_EMPTY_SLOT;
        for (slot = ARMY_ORG_LEGION_SQUAD_SLOTS - 1; slot >= 0; slot--) {
            squad_slot[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)] = ARMY_ORG_EMPTY_SLOT;
            squad_slot--;
        }
    }
    ARMY_ORG_WORKSPACE->legion_count = 0;
    /*
     * Import records with (flags & 0x81) == 1, translate lock bit 0x04 to 0x10 and clear
     * the imported active bits with 0x7E. Up to five nonzero saved member IDs scatter
     * into nine cells using their saved positions. Entry zero supplies the leader cell.
     *
     * The unpacker replaces the count of nonzero items with carrying capacity. During
     * edits army_org_update_squad_item_capacity adds one class contribution per occupied
     * cell, including large members. It copies items forward, then releases assignments
     * from capacity through slot 9. The sum has no explicit clamp to ten.
     *
     * Legion slot zero commands the legion. Capacity is one plus its squad's occupied
     * soldier cells, regardless of how many HP thirds each represents.
     */
    army_org_unpack_workspace();
    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        army_org_rebuild_formation_draw_masks(index);
    }
    /* Compact the ordering arrays before deriving the ID lists used by the cursor. */
    army_org_compact_member_order();
    army_org_compact_squad_order();
    army_org_compact_legion_order();
    for (index = 0; index < 65; index++) {
        (g_army_org_workspace + index)[0x2C8] = ARMY_ORG_EMPTY_SLOT;
    }
    army_org_build_free_member_list();
    army_org_build_independent_squad_list();
    army_org_build_legion_list();
    /*
     * Cursor zero now indexes the member, independent squad and legion lists
     * respectively.
     */
    MENU_WORK->field_13A = 0;
    MENU_WORK->field_18A = g_army_org_workspace[0x1A2E];
    *(u16 *)(g_army_org_workspace + 0x18C) = (g_army_org_workspace + MENU_WORK->field_13A)[0x1A92];
    *(u16 *)(g_army_org_workspace + 0x18E) = (g_army_org_workspace + MENU_WORK->field_13A)[0x1AB0];
    *(u16 *)(g_army_org_workspace + 0x1A4) = MENU_WORK->field_18A;
    /*
     * Resume uses the saved member's assignment flags to locate its list and slots.
     * Normal entry switches to page 3 if independent squads exist, then reads the leader
     * cell.
     */
    if (D_801939D0 == 1) {
        army_org_restore_member_selection();
    } else {
        if (ARMY_ORG_WORKSPACE->independent_squads) {
            MENU_WORK->field_182 = 3;
            MENU_WORK->field_134 = 3;
            MENU_WORK->field_138 = 3;
        }
        MENU_WORK->field_19A = ARMY_ORG_WORKSPACE->squads[*(u16 *)(g_army_org_workspace + 0x18C)].leader;
    }
    MENU_WORK->field_9F = 0;
    {
        u8 *first, *second;

        first = g_army_org_workspace;
        first[0x10A8] = first[0x10B8] = 0;
        second = g_army_org_workspace;
        *(s32 *)(first + 0x10A4) = *(s32 *)(first + 0x10B4) = 0;
        second[0x10A9] = second[0x10B9] = 0;
    }
    MENU_WORK->field_1E2C = 0;
    /*
     * Projection flag 0x01 enables all three main roster lists in
     * army_org_draw_roster_and_windows.
     */
    MENU_WORK->field_130 = 1;
    func_000B8DE0();
    MENU_WORK->field_1E2D = 0;
    /* Clear the visible byte of ten 0x10 byte effect records starting at +0x1E30. */
    for (index = 0; index < 10; index++) {
        u8 *entry = g_army_org_workspace + index * 16;
        entry[0x1E3F] = 0;
    }
    MENU_WORK->field_608 = MENU_WORK->field_60A = 0;
    MENU_WORK->field_A2 = 0;
    MENU_WORK->field_10C4 = 0;
    MENU_WORK->field_10C6 = 0;
    army_org_reset_menu_pages();
    {
        u8 mode = D_801936E0;

        MENU_WORK->field_128 = 0;
        if (mode) {
            func_001BAE48();
            func_001C9074();
        }
    }
}

/* === Exit and record conversion === */

/*
 * Stop roster drawing, release the display resources and repack while the workspace is
 * still valid. Clear the workspace pointer and resume byte. Mode 14 sets the resume byte
 * again after this call.
 */
static void func_000ae908(void) {
    func_00019e10();
    D_801939D8 = 0;
    MENU_WORK->current.mode = -1;
    /* This scalar load keeps the preceding clear before the first release. */
    func_000016C4(*(void **)(g_army_org_workspace + 0x58));
    func_000016C4(MENU_WORK->resources[19]);
    func_000016C4(MENU_WORK->resources[18]);
    func_000016C4(MENU_WORK->resources[10]);
    func_000016C4(MENU_WORK->resources[9]);
    func_000016C4(MENU_WORK->resources[8]);
    func_000016C4(MENU_WORK->resources[24]);
    func_000016C4(MENU_WORK->resources[23]);
    func_000016C4(MENU_WORK->resources[7]);
    func_000016C4(MENU_WORK->resources[6]);
    func_000016C4(MENU_WORK->resources[5]);
    func_000016C4(MENU_WORK->resources[4]);
    func_000016C4(MENU_WORK->resources[11]);
    func_000016C4(MENU_WORK->resources[3]);
    func_000016C4(MENU_WORK->resources[12]);
    /*
     * Release the two icon buffers, label buffers and optional copies only when
     * allocated.
     */
    if (MENU_WORK->resources[13] != 0) {
        func_000016C4(MENU_WORK->resources[13]);
    }
    if (MENU_WORK->resources[14] != 0) {
        func_000016C4(MENU_WORK->resources[14]);
    }
    func_000016C4(MENU_WORK->resources[15]);
    if (MENU_WORK->resources[16] != 0) {
        func_000016C4(MENU_WORK->resources[16]);
    }
    if (MENU_WORK->resources[17] != 0) {
        func_000016C4(MENU_WORK->resources[17]);
    }
    if (MENU_WORK->resources[20] != 0) {
        func_000016C4(MENU_WORK->resources[20]);
    }
    if (MENU_WORK->resources[21] != 0) {
        func_000016C4(MENU_WORK->resources[21]);
    }
    func_000016C4(MENU_WORK->resources[2]);
    func_000016C4(MENU_WORK->resources[1]);
    func_000016C4(MENU_WORK->resources_68[0]);
    func_000016C4(MENU_WORK->resources_68[1]);
    D_80199E00(MENU_WORK->resources_24F0[0]);
    D_80199E00(MENU_WORK->resources_24F0[1]);
    D_80197DB8();
    /*
     * army_org_commit_squad applies edits within the workspace. This call writes led
     * squads and nonempty legions back to resident records. It rebuilds leader flags,
     * places the leader in saved slot zero and packs other members in cell order. Nonzero
     * item IDs narrow to bytes and close up gaps.
     *
     * New squad records search 50 source indices even though the player loop visits 30
     * rows. Legion links use the resulting source IDs. The same routine rebuilds squad
     * order and repacks the byte and nibble lists.
     */
    func_000c1d68();
    func_000016C4(MENU_WORK->resources[0]);
    func_000016C4(g_army_org_workspace);
    g_army_org_workspace = 0;
    D_801939D0 = 0;
    if (D_801936E0 != 0) {
        D_80221CB8();
    }
}

/* === Menu state stack === */

#define WORK g_army_org_workspace
#define MODE(base) (MENUS(base)->current.mode)
#define PHASE(base) (MENUS(base)->current.phase)
#define STEP(base) (MENUS(base)->current.step)
#define SLOTS(x) (((ArmyOrgWindowList *)(x))->windows)

/*
 * SAVE_STATE writes without advancing depth. PUSH_STATE also advances depth and clears
 * the new step. Callers must stay within the twenty saved triples.
 */
#define SAVE_STATE(base) { \
    MENUS(base)->saved[MENUS(base)->depth].mode = MENUS(base)->current.mode; \
    MENUS(base)->saved[MENUS(base)->depth].phase = MENUS(base)->current.phase; \
    MENUS(base)->saved[MENUS(base)->depth].step = MENUS(base)->current.step; \
}

#define PUSH_STATE(base, nextMode, nextPhase) { \
    SAVE_STATE(base); \
    MENUS(base)->depth++; \
    MODE(base) = (nextMode); \
    PHASE(base) = (nextPhase); \
    STEP(base) = 0; \
}

/* A pop restores only control flow. Selections, window data and roster changes survive. */
#define RESTORE_STATE(base) { \
    MENUS(base)->depth--; \
    MENUS(base)->current.mode = MENUS(base)->saved[MENUS(base)->depth].mode; \
    MENUS(base)->current.phase = MENUS(base)->saved[MENUS(base)->depth].phase; \
    MENUS(base)->current.step = MENUS(base)->saved[MENUS(base)->depth].step; \
}

/* === Menu update and dispatch === */

/*
 * Process one update, allowing completed waits to resume a caller in the same call.
 * Return 0 while the menu stays open. After cleanup, 1 selects engine target 0xFFFE, 2
 * selects target 7 with resume set and 3 resumes story dispatch. Terminal returns bypass
 * the common window update.
 */
s32 army_org_update_menu(void)
{
    ArmyOrgWindow *window;
    s16 mode;
    s32 flaggedCount;
    u16 countdown;
    u32 increment;
    u32 sum;
    u32 clamped;
    u32 nextIncrement;
    u8 *record;
    u8 *initial;
    u8 *work;

    if (D_801936E0 != 0) {
        func_001BAC6C();
    }
    initial = WORK;
    /*
     * Sample the low input halfword, clear context bit 0x0800 and advance the timers once
     * even if several modes run.
     */
    MENUS(initial)->field_1AA = (u16) D_800E79B0;
    MENUS(initial)->field_A4 &= 0xF7FF;
    MENUS(initial)->field_12C++;
    countdown = MENUS(initial)->field_12E;
    if (countdown != 0) {
        MENUS(initial)->field_12E = (u16) (countdown - 1);
    }

/* Modes that restore a waiting caller can dispatch it again in the same call. */
dispatch:
    work = WORK;
    mode = MODE(work);

    switch (mode) {
    /* === Resource loading and entry checks === */

    case 0: {
        BootSlot *stateSlot;
        u8 *resource;
        s32 inventoryIndex;
        u32 *firstTable;
        u32 *secondTable;

        func_0002de50((u32)cold_087200_rom_end, MENUS(work)->resources[0], ARMY_ORG_ARCHIVE_SIZE);
        MENU_WORK->resources[1] = resource_load_decompressed(0x01DC873EU);
        resource = resource_load_decompressed(0x01DCB92CU);
        stateSlot = D_800C4BBC;
        MENU_WORK->resources[2] = resource;
        record = (u8 *)stateSlot->parent;
        /* A missing parent shares the tile bank used for parent state 3. */
        if (record && ((BootSlot *)record)->state != 3) {
            MENU_WORK->resources[3] = resource_load_decompressed(0x01DB156C);
        } else {
            MENU_WORK->resources[3] = resource_load_decompressed(0x01DB25F0);
        }
        MENU_WORK->resources[11] = resource_load_decompressed(0x01DC2D10U);
        /*
         * Each table's first key supplies a palette. Page loads later index these tables
         * for icon and label data.
         */
        firstTable = resource_alloc(resource_read_header_size(0x01DEA00AU));
        resource_dma_read(firstTable, 0x01DEA00AU);
        MENU_WORK->resources[12] = resource_load_decompressed(*firstTable);
        resource_free(firstTable);
        secondTable = resource_alloc(resource_read_header_size(0x01DEC07CU));
        resource_dma_read(secondTable, 0x01DEC07CU);
        MENU_WORK->resources[15] = resource_load_decompressed(*secondTable);
        resource_free(secondTable);
        MENU_WORK->resources[4] = resource_load_decompressed(0x01DB3672U);
        MENU_WORK->resources[5] = resource_load_decompressed(0x01DB399AU);
        MENU_WORK->resources[6] = resource_load_decompressed(0x01DEE82CU);
        MENU_WORK->resources[7] = resource_load_decompressed(0x01DF7BF8U);
        MENU_WORK->resources[23] = resource_load_decompressed(0x01DC326EU);
        MENU_WORK->resources[24] = resource_load_decompressed(0x01DF98EAU);
        MENU_WORK->resources[8] = resource_load_decompressed(0x01DB47A0U);
        MENU_WORK->resources[9] = resource_load_decompressed(0x01DBB2ACU);
        MENU_WORK->resources[10] = resource_load_decompressed(0x01DC3320U);
        /* The three portrait banks share two 0xC00 byte allocations for status palettes. */
        MENU_WORK->resources[18] = resource_alloc(0xC00U);
        MENU_WORK->resources[19] = resource_alloc(0xC00U);
        army_org_build_warm_and_dark_palettes();
        MENU_WORK->resources[22] = resource_load_decompressed(0x01DC2EE8U);
        /*
         * The temporary table at +0x80 holds eight bytes per class. For player rows 1
         * through 99 with a primary class, func_000c3dac takes the mapped ID if nonzero
         * or the secondary otherwise. It sets unlock bits for those IDs below 0x51. The
         * next pass checks still locked entries against rows 1 through 98.
         *
         * The unlock test reads six raw stat minima followed by inclusive alignment
         * bounds. A byte of 0xFF skips its test. Targets 0x22 and 0x23 also require event
         * flag 3 and field_36 == 99. For targets 2 through 0x50 each nonzero default
         * needs positive total stock, including equipped copies.
         *
         * During selection, army_org_can_change_class also checks purchases for missing
         * gear. Parent state 3 blocks required purchases. Otherwise Goth must cover
         * army_org_calc_class_change_equipment_cost.
         */
        MENU_WORK->resource_80 = resource_load_decompressed(0x01E39C4EU);
        func_000c3dac();
        resource_free(MENU_WORK->resource_80);
        MENU_WORK->level_5E6 = 0x10U;
        /*
         * This stock write occurs after the unlock scan. Both tests with argument 0x20
         * and input mask 0x08 must pass. A nonzero ID with total below 99 gets exactly
         * 98, even from zero. Assigned counts and Goth stay unchanged.
         */
        if ((story_event_read_masked_rom_word(0x20) != 0) && (func_0005c110(0x20) != 0)) {
            if (D_800E79B0 & 8) {
                for (inventoryIndex = 0; inventoryIndex < 40; inventoryIndex++) {
                    ScenarioInventory *item = &g_item_inventory[inventoryIndex];
                    if (item->field00 && item->field03 < 99U) {
                        item->field03 = 98;
                    }
                }
                for (inventoryIndex = 0; inventoryIndex < EQUIPMENT_INVENTORY_CAPACITY; inventoryIndex++) {
                    InventoryEntry *equipment = &g_equipment_inventory[inventoryIndex];
                    if (equipment->equipment_id && equipment->total_count < 99U) {
                        equipment->total_count = 98;
                    }
                }
            }
        }
        STEP(WORK) = 0;
        PHASE(WORK) = 0;
        MODE(WORK)++;
        break;
    }

    case 1: {
        u8 excess;
        u8 *resume;

        /*
         * At 30 or more squads the excess is squad_count minus 29. At 96 or more members
         * it is member_count minus 95. Either takes precedence over resume and selects
         * layout 8.
         */
        /* Both excess counts go to the same byte. Only the return value is used. */
        if (army_org_get_roster_excess_counts(&excess, &excess) & 0xFF) {
            MENUS(WORK)->index = 0;
            /* Both writes to menus[0].selected precede the layout 8 load. */
            (((volatile ArmyMenuWork *)WORK)->menus[0].selected) = 0;
            MENUS(WORK)->menus[0].selected = 0;
            army_org_save_selection_and_load_menu_page(MENUS(WORK)->index, 8);
            MODE(WORK) = 15;
        } else {
            resume = &D_801939D0;
            if (*resume == 1) {
                /*
                 * Resume at page index 1, entry 4. Save roster mode 3 and menu mode 4
                 * beneath action 0x17, which starts in mode 6 at phase 1.
                 */
                MENU_WORK->field_14D = 0;
                MENU_WORK->field_609 = 0;
                MENUS(WORK)->index = 1;
                MENUS(WORK)->menus[0].selected = 0;
                MENUS(WORK)->menus[1].selected = 4;
                army_org_save_selection_and_load_menu_page(MENUS(WORK)->index, 4);
                MENU_WORK->field_9E = 0;
                MODE(WORK) = 3;
                SAVE_STATE(WORK);
                MENUS(WORK)->depth++;
                STEP(WORK) = 0;
                MODE(WORK) = 4;
                PHASE(WORK) = 2;
                SAVE_STATE(WORK);
                MODE(WORK) = 6;
                MENUS(WORK)->action = 0x17;
                PHASE(WORK) = 0;
                STEP(WORK) = 0;
                MENUS(WORK)->depth++;
                *resume = 0;
                PHASE(WORK) = 1;
                army_org_ensure_action_window();
                MENU_WORK->level_5E6 = 0U;
            } else {
                MODE(WORK)++;
            }
            D_801939D0 = 0U;
        }
        break;
    }

    /* === Opening windows and roster input === */

    /*
     * Mode 2 opens the status windows. Phases 1 and 3 raise +0x5E6 by 16 to 255 and push
     * a window wait before phase 4.
     */
    case 2: {
        s16 transitionPhase;
        u16 transitionButtons;
        u8 level;
        u8 previousLevel;

        transitionPhase = PHASE(work);

        switch (transitionPhase) {
        case 0:
            army_org_open_menu_status_windows();
            MENU_WORK->field_14D = 0;
            PHASE(WORK)++;
            break;

        case 1:
            level = MENU_WORK->level_5E6;
            if ((level + 0x10) < 0xFF) {
                MENU_WORK->level_5E6 = (u8) (level + 0x10);
            } else {
                MENU_WORK->level_5E6 = 0xFFU;
                PHASE(WORK) = 4;
                PUSH_STATE(WORK, 10, 0);
            }
            break;

        case 2:
            army_org_open_menu_status_windows();
            MENU_WORK->field_14D = 0;
            MENU_WORK->level_5E6 = 0x80U;
            PHASE(WORK)++;
            break;

        case 3:
            if ((MENUS(work)->level_5E6 + 0x10) >= 0xFF) {
                MENUS(work)->level_5E6 = 0xFFU;
                PHASE(WORK)++;
                PUSH_STATE(WORK, 10, 0);
                break;
            }
            MENUS(work)->level_5E6 += 0x10;
            break;

        case 4:
            /*
             * The shared 0x2020 test checks input, window state and flag 0x80 before
             * entering the choice prompt in mode 8.
             */
            if (army_org_check_menu_input_mask_0x2020() & 0xFF) {
                MENU_WORK->field_A0 |= 0x82;
                PUSH_STATE(WORK, 8, 0);
                break;
            }
            transitionButtons = D_800E8100;
            if (transitionButtons & 0xC000) {
                army_org_play_sound_effect(6);
                army_org_close_window_by_id(0x15);
                army_org_close_window_by_id(6);
                army_org_close_window_by_id(0x10);
                PHASE(WORK)++;
                /*
                 * These pushes run in reverse order. Phase 10 lowers the level, mode 10
                 * waits for windows, then phase 5 creates the selection panel.
                 */
                PUSH_STATE(WORK, 10, 0);
                PUSH_STATE(WORK, 2, 10);
                break;
            }
            if (transitionButtons & 0x1000) {
                D_801939D4 = (s8) MENU_WORK->field_18A;
                MENU_WORK->field_98 = 0;
                MENU_WORK->field_60D = 1;
                /*
                 * Request 9 is already prepared, so enter point help after its request
                 * lookup.
                 */
                func_000c4a40(WORK + 0x610, 9);
                PUSH_STATE(WORK, 13, 1);
                break;
            }
            if (transitionButtons & 0x10) {
                army_org_play_sound_effect(6);
                army_org_close_window_by_id(0x15);
                army_org_close_window_by_id(6);
                army_org_close_window_by_id(0x10);
                MODE(WORK)++;
                PHASE(WORK) = 0;
                PUSH_STATE(WORK, 4, 0);
                PUSH_STATE(WORK, 10, 0);
                PUSH_STATE(WORK, 2, 10);
            }
            break;

        case 5:
            army_org_create_selection_panel();
            PHASE(WORK) = 99;
            PUSH_STATE(WORK, 10, 0);
            break;

        case 10:
            previousLevel = MENU_WORK->level_5E6;
            /*
             * Once the next subtraction would reach 128 or less, drop straight to zero
             * and pop.
             */
            if (previousLevel - 16 > 128) {
                MENU_WORK->level_5E6 = previousLevel - 16;
            } else {
                MENU_WORK->level_5E6 = 0;
                RESTORE_STATE(WORK);
            }
            break;

        case 99:
            PHASE(WORK) = 0;
            MODE(WORK)++;
            break;
        }
        break;
    }

    case 3: {
        u16 windowButtons;

        /*
         * Mode 3 opens the action menu or point help only with window 0 present and type
         * zero.
         */
        window = (ArmyOrgWindow *)army_org_find_window(0);
        if ((window != 0) && (window->type == 0)) {
            if (army_org_check_menu_input_mask_0x2020() & 0xFF) {
                MENU_WORK->field_A0 |= 0x82;
                PUSH_STATE(WORK, 8, 0);
            } else {
                windowButtons = D_800E8100;
                if (windowButtons & 0x10) {
                    army_org_play_sound_effect(6);
                    if (MENU_WORK->field_99 != 0) {
                        army_org_set_window_start_bounds(army_org_find_window(0), 0x120, 0x14, 0x128, 0x1C);
                        MENU_WORK->field_99 = 0U;
                    }
                    army_org_close_window_by_id(0);
                    PUSH_STATE(WORK, 4, 0);
                    PUSH_STATE(WORK, 10, 0);
                } else if (windowButtons & 0x1000) {
                    /* Save all three selection indices before entering the point list. */
                    do {
                        D_801939D4 = (s8) MENU_WORK->field_18A;
                        D_801939D5 = (s8) *(u16 *)(g_army_org_workspace + 0x18C);
                        D_801939D6 = (s8) *(u16 *)(g_army_org_workspace + 0x18E);
                    } while (0);
                    PUSH_STATE(WORK, 13, 0);
                }
            }
        }

        /* Ordinary roster input has a separate mask outside the window test. */
        if (!(D_800E8100 & 0x1030)) {
            army_org_update_primary_selection(1U, 0U);
        }
        break;
    }

    /* === Action pages and submenus === */

    case 4: {
        s16 menuPhase;
        s16 submenu;
        s32 nextMenu;
        s32 previousIndex;
        s32 parentMenu;
        s32 direction;
        s32 nextIndex;
        s32 previous;
        s32 index;
        u8 selectionChanged;
        s32 menuIndex;
        u16 menuButtons;
        ArmyMenu *menu;
        MenuEntry *entry;
        BootSlot *parentSlot;

        menuPhase = PHASE(work);

        switch (menuPhase) {
        case 0:
            MENUS(work)->index = 0;
            MENUS(work)->menus[0].selected = 0;
            /*
             * The legion menu flag chooses the root layout both here and on return from a
             * submenu.
             */
            if (army_org_get_legion_menu_flag()) {
                army_org_save_selection_and_load_menu_page(0, 1);
            } else {
                army_org_save_selection_and_load_menu_page(0, 0);
            }
            /* fall through */
        case 1:
            MENU_WORK->field_10BC = 0x309;
            MENU_WORK->field_10AC = 0x309;
            MENU_WORK->field_10C4 = 0;
            PHASE(WORK) = 2;
            /* fall through */
        case 2:
            MENU_WORK->field_14D = 0;
            MENU_WORK->field_609 = 0;
            PHASE(WORK)++;
            break;

        case 3:
            /* Enable the icon strip and resolve the selected entry of the current page. */
            MENUS(work)->field_1BCC = 1;
            menu = &MENUS(work)->menus[MENUS(work)->index];
            index = menu->selected;
            entry = &menu->entries[index];
            previousIndex = index;
            if (army_org_check_menu_input_mask_0x2020() & 0xFF) {
                MENU_WORK->field_A0 |= 0x82;
                PUSH_STATE(WORK, 8, 0);
                break;
            }
            menuButtons = D_800E8100;
            if (menuButtons & 0x1000) {
                army_org_play_sound_effect(0x10);
                /* Help keys combine the action with selector 0x11 for message bank 1. */
                army_org_show_message_at(entry->action | 0x110000, 1U);
            } else if (menuButtons & 0x8000) {
                army_org_play_sound_effect(6);
                submenu = entry->submenu;
                /*
                 * Positive submenu values are layout indices. A leaf instead hands its
                 * action to mode 6.
                 */
                if (submenu > 0) {
                    /*
                     * The special case changes the stored submenu from 7 to 9 before
                     * loading it.
                     */
                    if ((submenu == 7) && (D_801936E0 == 0)) {
                        parentSlot = D_800C4BBC->parent;
                        if ((parentSlot != 0) && (parentSlot->state != 5)) {
                            entry->submenu = 9;
                        }
                    }
                    /*
                     * There are three page records. Layout data determines how far
                     * nesting can go.
                     */
                    nextMenu = MENUS(WORK)->index + 1;
                    MENUS(WORK)->index = nextMenu;
                    army_org_save_selection_and_load_menu_page(nextMenu, (s32) entry->submenu);
                    MENUS(WORK)->menus[MENUS(WORK)->index].selected = 0;
                    /*
                     * Submenu 5 builds the inventory categories and waits for the window
                     * transition.
                     */
                    if (entry->submenu == 5) {
                        army_org_init_inventory_categories();
                        PUSH_STATE(WORK, 10, 0);
                        break;
                    }
                } else {
                    MENUS(WORK)->action = (s32) entry->action;
                    MENUS(WORK)->field_1BCC = 0;
                    MENU_WORK->field_78 = MENUS(WORK)->menus[MENUS(WORK)->index].selected;
                    if ((MENU_WORK->field_A1 != 1) && (MENUS(WORK)->action != 8)) {
                        army_org_ensure_action_window();
                    }
                    /* Return to phase 2 for menu setup after the action finishes. */
                    PHASE(WORK)--;
                    PUSH_STATE(WORK, 6, 0);
                    break;
                }
            } else if (menuButtons & 0x4000) {
                army_org_play_sound_effect(1);
                menuIndex = MENUS(WORK)->index;
                if (menuIndex > 0) {
                    selectionChanged = 0;
                    if (menuIndex == 1) {
                        /* Keep the old byte across the call, then reuse it as the change flag. */
                        selectionChanged = MENU_WORK->field_A1;
                        army_org_close_inventory_windows();
                        selectionChanged = selectionChanged != MENU_WORK->field_A1;
                    }
                    parentMenu = MENUS(WORK)->index - 1;
                    MENUS(WORK)->index = parentMenu;
                    if (parentMenu == 0) {
                        if (army_org_get_legion_menu_flag()) {
                            army_org_save_selection_and_load_menu_page(MENUS(WORK)->index, 1);
                        } else {
                            army_org_save_selection_and_load_menu_page(MENUS(WORK)->index, 0);
                        }
                    }
                    if (selectionChanged != 0) {
                        PUSH_STATE(WORK, 5, 0);
                        break;
                    }
                } else {
                    func_000b3438();
                    army_org_create_selection_panel();
                    RESTORE_STATE(WORK);
                    MENUS(WORK)->field_1BCC = 0;
                }
            } else {
                /* Direction 3 advances and 2 retreats, wrapping within the current page. */
                direction = army_org_read_menu_direction();
                if (direction == 3) {
                    nextIndex = menu->selected + 1;
                    menu->selected = nextIndex;
                    if (nextIndex >= menu->count) {
                        menu->selected = 0;
                    }
                } else if (direction == 2) {
                    previous = menu->selected - 1;
                    menu->selected = previous;
                    if (previous < 0) {
                        menu->selected = (s32) (menu->count - 1);
                    }
                }
                if (previousIndex != menu->selected) {
                    army_org_play_sound_effect(2);
                }
            }
            break;
        }
        break;
    }

    /* === Window waits and action dispatch === */

    /*
     * Mode 5 waits for every flagged slot to clear and resumes on the next update. Mode
     * 1001 counts only flagged windows with a nonzero type and retries immediately.
     */
    case 5: {
        s32 slotIndex;

        flaggedCount = 0;
        for (slotIndex = 0; slotIndex < 10; slotIndex++) {
            window = &SLOTS(work)[slotIndex];
            flaggedCount += window->flags != 0;
        }
        if (flaggedCount == 0) {
            RESTORE_STATE(WORK);
        }
        break;
    }

    case 1001: {
        s32 typedSlotIndex;

        flaggedCount = 0;
        for (typedSlotIndex = 0; typedSlotIndex < 10; typedSlotIndex++) {
            window = &SLOTS(work)[typedSlotIndex];
            if (window->type) {
                flaggedCount += window->flags != 0;
            }
        }
        if (flaggedCount == 0) {
            goto restoreAndRetry;
        }
        break;
    }

    case 6:
        /*
         * The action at +0x1BD4 selects the handler. The current phase and step belong to
         * that action.
         */
        army_org_dispatch_menu_action();
        break;

    case 7: {
        u8 *resetWork;

        MENUS(work)->field_88 = 1;
        resetWork = WORK;
        MENUS(resetWork)->field_A0 = 0U;
        /* Reset to the second saved triple regardless of the previous nesting depth. */
        MENUS(resetWork)->depth = 2;
        RESTORE_STATE(WORK);
        break;
    }

    /*
     * Modes 8 and 9 ask the same question. A nonzero result clears the action flags and
     * pops. Zero leads to action 8.
     */
    case 8:
        switch (PHASE(work)) {
        case 0:
            PHASE(WORK)++;
            army_org_show_message_with_choice(0x40066, 1);
            break;

        case 1:
            if (!MENUS(work)->field_9B) {
                PHASE(work)++;
            } else {
                MENUS(work)->field_A0 = 0;
                RESTORE_STATE(WORK);
            }
            break;

        case 2:
            MENUS(WORK)->action = 8;
            PHASE(WORK) = 0;
            MODE(WORK) = 6;
            break;
        }
        break;

    case 9:
        switch (PHASE(work)) {
        case 0:
            PHASE(WORK)++;
            army_org_show_message_with_choice(0x40066, 1);
            break;

        case 1:
            if (MENUS(work)->field_9B == 0) {
                PHASE(work)++;
                /*
                 * Mode 9 first calls the action dispatcher at phase 99 before switching
                 * to action 8.
                 */
                PUSH_STATE(work, 6, 99);
            } else {
                MENU_WORK->field_A0 = 0U;
                RESTORE_STATE(WORK);
            }
            break;

        case 2:
            MENUS(WORK)->action = 8;
            PHASE(WORK) = 0;
            MODE(WORK) = 6;
            break;
        }
        break;

    case 10: {
        s16 step;
        ArmyOrgWindow *activeWindow;
        u8 *stepWork;

        /*
         * Wait on the last occupied window's type. While waiting, steps 1 through 3 use
         * window 0's alternate alpha to switch the view to the current page, 0 or 1.
         */
        activeWindow = (ArmyOrgWindow *)army_org_find_last_occupied_window();
        if ((activeWindow != 0) && (activeWindow->type != 0)) {
            activeWindow = (ArmyOrgWindow *)army_org_find_window(0);
            stepWork = WORK;
            step = STEP(stepWork);

            switch (step) {
            case 1:
                if (activeWindow->alternate_alpha != 0) {
                    STEP(stepWork) = 0;
                    MENUS(stepWork)->field_182 = (u16) MENUS(stepWork)->field_134;
                }
                break;

            case 2:
                if (activeWindow->alternate_alpha != 0) {
                    u8 *next;
                    /*
                     * Returning to view zero clears preview suppression and refreshes the
                     * formation marker.
                     */
                    MENUS(stepWork)->field_9C = 0;
                    next = WORK;
                    MENUS(stepWork)->field_182 = 0;
                    army_org_refresh_formation_menu_marker(MENUS(next)->squad_index);
                    STEP(WORK) = 0;
                }
                break;

            case 3:
                if (activeWindow->alternate_alpha != 0) {
                    MENUS(stepWork)->field_182 = 1U;
                    STEP(stepWork) = 0;
                }
                break;
            }
            break;
        }
        goto restoreAndRetry;
    }

    case 17: {
        ArmyOrgWindow *firstWindow;

        /* Mode 17 waits only on window 0. A missing window also ends this wait. */
        firstWindow = (ArmyOrgWindow *)army_org_find_window(0);
        if (firstWindow && firstWindow->type) {
            break;
        }
        /* fall through */
    }

    restoreAndRetry:
        RESTORE_STATE(WORK);
        goto dispatch;

    /* === Paged dialogs and choice input === */

    /*
     * Mode 11 follows message window 0x100 until it disappears. Its DialogData tracks the
     * first visible row, the furthest row reached and whether to open a choice window.
     */
    case 11: {
        ArmyOrgWindow *dialogSlot;
        s32 windowIndex;
        s32 decremented;
        s32 sound;
        u16 scrollButtons;
        u16 choiceButtons;
        u16 moveButtons;
        u8 oldPosition;
        u8 choiceMode;
        u8 dialogState;
        u8 position;
        u8 choice;
        u8 nextPosition;
        DialogData *dialog;

        windowIndex = army_org_find_window_index(0x100);
        if ((s16)windowIndex >= 0) {
            record = WORK;
            dialog = SLOTS(record)[(s16)windowIndex].data;
            dialogState = dialog->state;
            dialogSlot = &SLOTS(record)[(s16)windowIndex];

            switch (dialogState) {
            case 0:
                if (dialog->position && (D_800E8100 & 0x10)) {
                    dialog->state = 1;
                /*
                 * Advance by one visible page only if another row remains beyond the
                 * current page.
                 */
                } else if ((dialog->position + dialog->advance) < (s32) dialog->limit) {
                    if (D_800E8100 & 0x8000) {
                        army_org_play_sound_effect(3);
                        dialog->position = (u8) (dialog->position + dialog->advance);
                    }
                } else {
                    choiceMode = dialog->choiceMode;
                    if (choiceMode) {
                        /*
                         * The text parser supplies choice mode 1 or 2, mapping to states
                         * 5 and 6.
                         */
                        dialog->state = choiceMode + 4;
                    } else if ((D_800E8100 & 0xC000) && dialogSlot->type == 0) {
                        army_org_play_sound_effect(0x19);
                        dialog->state = 3;
                    }
                }
                position = dialog->position;
                if ((u8) dialog->furthest < position) {
                    dialog->furthest = position;
                }
                break;

            case 1:
                /*
                 * While 0x10 is held, review one row at a time between zero and the
                 * furthest row reached.
                 */
                if (D_800E79B0 & 0x10) {
                    scrollButtons = D_800E8700;
                    oldPosition = dialog->position;
                    if (scrollButtons & 0x800) {
                        decremented = oldPosition - 1;
                        /* Clamp the decrement at zero. */
                        dialog->position = (u8)(decremented & (~decremented >> 31));
                    } else if (scrollButtons & 0x400) {
                        if (oldPosition + 1 <= dialog->furthest) {
                            nextPosition = oldPosition + 1;
                        } else {
                            nextPosition = oldPosition;
                        }
                        dialog->position = nextPosition;
                    }
                    if (oldPosition != dialog->position) {
                        army_org_play_sound_effect(2);
                    }
                } else {
                    dialog->state = 2U;
                }
                break;

            case 2:
                /*
                 * On release, catch up to the furthest row on odd frames unless review
                 * starts again.
                 */
                if (D_800E8100 & 0x10) {
                    dialog->state = 1;
                } else if (dialog->position < dialog->furthest) {
                    if (MENU_WORK->field_12C & 1) {
                        army_org_play_sound_effect(2);
                        dialog->position++;
                    }
                } else {
                    dialog->state = 0;
                }
                break;

            case 3:
                army_org_close_window_by_id(0x100);
                dialog->state++;
                break;

            case 5:
                army_org_open_two_choice_window((u8 *)dialogSlot);
                dialog->state = 7U;
                break;

            case 6:
                army_org_open_three_choice_window((u8 *)dialogSlot);
                dialog->state = 7;
                break;

            case 7:
                {
                    s16 choiceWindow = army_org_find_window_index(4);
                    dialogSlot = &SLOTS(WORK)[choiceWindow];
                }
                /*
                 * Accept input from D_800C4B28 only when choice window 4 reaches full
                 * opacity.
                 */
                if (dialogSlot->alpha == 0xFF) {
                    choiceButtons = D_800C4B28;
                    if (choiceButtons & 0x8000) {
                        sound = 6;
                        if (dialogSlot->field_E7 != 0) {
                            sound = 1;
                        }
                        army_org_play_sound_effect(sound);
                        army_org_close_window_by_id(4);
                        /*
                         * Confirmation returns the highlighted zero based choice in
                         * workspace byte +0x9B.
                         */
                        MENU_WORK->field_9B = dialogSlot->field_E7;
                        dialog->state = 3;
                        break;
                    }
                    if (choiceButtons & 0x4000) {
                        army_org_play_sound_effect(1);
                        /* Cancel always reports choice 1, even in a three choice dialog. */
                        dialogSlot->field_E7 = 1U;
                        army_org_close_window_by_id(4);
                        MENU_WORK->field_9B = dialogSlot->field_E7;
                        dialog->state = 3U;
                    } else {
                        if ((dialog->position != 0) && (choiceButtons & 0x10)) {
                            /*
                             * Store the highlight on the message window while reviewing
                             * earlier rows.
                             */
                            SLOTS(WORK)[(s16)windowIndex].field_E7 = dialogSlot->field_E7;
                            army_org_close_window_by_id(4);
                            dialog->state = 1;
                            break;
                        }
                        moveButtons = D_800C4B28;
                        if (moveButtons & 0x800) {
                            if (dialogSlot->field_E7 != 0) {
                                army_org_play_sound_effect(2);
                                dialogSlot->field_E7--;
                            }
                        } else if (moveButtons & 0x400) {
                            choice = dialogSlot->field_E7;
                            /*
                             * The last allowed index is 1 for choice mode 1 and 2 for
                             * choice mode 2.
                             */
                            if (choice != 0) {
                                if (dialog->choiceMode == 1) {
                                    break;
                                }
                                if (choice != 1) {
                                    break;
                                }
                            }
                            army_org_play_sound_effect(2);
                            dialogSlot->field_E7++;
                        }
                    }
                }
                break;
            }
        } else {
            RESTORE_STATE(WORK);
        }
        break;
    }

    /* The simple dismissal path closes the message and pops immediately on 0x8000. */
    case 12:
        if (D_800E8100 & 0x8000) {
            army_org_close_window_by_id(0x100);
            RESTORE_STATE(WORK);
        }
        break;

    /* === Point help and terminal modes === */

    case 13: {
        s16 pointPhase;
        s32 request;
        MenuPoint *points;
        s32 previousPoint;
        s32 pointResult;
        u16 pointValue;
        u8 messageMode;

        pointPhase = PHASE(work);

        switch (pointPhase) {
        case 0:
            /*
             * Resolve the active list to a point request. A result of 0xFFFF plays sound
             * 7 and restores the caller.
             */
            request = func_000c53a8(&((ArmyOrgListWorkspace *)WORK)->selection.lists[0]) & 0xFFFF;
            if (request != 0xFFFF) {
                func_000c4a40(WORK + 0x610, request);
                MENU_WORK->field_60D = 1;
            } else {
                army_org_play_sound_effect(7);
                RESTORE_STATE(WORK);
            }
            /*
             * This increment also applies to the restored phase when no request was
             * available.
             */
            PHASE(WORK) += 2;
            break;

        case 1:
            MENUS(work)->field_60D = 1;
            PHASE(WORK)++;
            break;

        case 2:
            previousPoint = MENU_WORK->point_list.selected;
            pointResult = func_000c4eb4(&MENU_WORK->point_list);

            /*
             * Result 1 opens help, 2 hides the point cursor and returns, and 0 checks for
             * movement.
             */
            switch (pointResult) {
            case 1:
                army_org_play_sound_effect(0x10);
                points = MENU_WORK->point_list.points;
                pointValue = points[MENU_WORK->point_list.selected].field_04;
                messageMode = 1;
                /*
                 * Request 10 changes message placement. Point bit 0x4000 selects a
                 * contextual key. Other points use the low byte as an entry in bank 4.
                 */
                if (MENU_WORK->field_90 == 0xA) {
                    messageMode = 2;
                }
                if (pointValue & 0x4000) {
                    army_org_show_message_at(army_org_get_selection_message((u8)pointValue), messageMode);
                } else {
                    army_org_show_message_at((pointValue & 0xFF) | 0x150000, messageMode);
                }
                break;

            case 2:
                MENU_WORK->field_60D = 0;
                RESTORE_STATE(WORK);
                break;

            case 0:
                if (previousPoint != MENU_WORK->point_list.selected) {
                    army_org_play_sound_effect(2);
                }
                break;
            }
            break;
        }
        break;
    }

    /* All exits call the same repacker. Only this route requests selection restoration. */
    case 14:
        func_000ae908();
        D_801939D0 = 1U;
        return 2;

    case 15:
        /*
         * Raise the level by 16 until the next step reaches 0x80, then clear it and enter
         * mode 16.
         */
        if ((MENUS(work)->level_5E6 + 0x10) < 0x80) {
            MENUS(work)->level_5E6 = (u8) (MENUS(work)->level_5E6 + 0x10);
        } else {
            MENUS(work)->level_5E6 = 0U;
            MODE(WORK)++;
        }
        break;

    case 16:
        /*
         * The excess handler recomputes separate counts and handles squads before
         * members.
         */
        func_000c71e0();
        break;

    case 999:
        func_000ae908();
        return 1;

    case 1000:
        func_000ae908();
        return 3;
    }

    /* === Common end of update === */

    /*
     * For duration below 255, double the previous increment if it is below 32, otherwise
     * use 8. Add the new increment and cap the result at 255. An increment of zero stays
     * zero.
     */
    if (MENU_WORK->field_144 < 0xFFU) {
        increment = MENU_WORK->field_148;
        nextIncrement = 8;
        if (increment < 0x20U) {
            nextIncrement = increment * 2;
        }
        MENU_WORK->field_148 = nextIncrement;
        sum = MENU_WORK->field_144 + nextIncrement;
        clamped = 0xFF;
        if (sum < 0x100U) {
            clamped = sum;
        }
        MENU_WORK->field_144 = clamped;
    } else {
        MENU_WORK->field_144 = 0xFFU;
    }
    army_org_update_window_transitions();
    if (D_801936E0 != 0) {
        func_001BA140();
    }
    return 0;
}
