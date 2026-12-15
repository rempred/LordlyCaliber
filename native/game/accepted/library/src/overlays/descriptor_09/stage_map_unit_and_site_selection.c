/*
 * Stage map unit, site and deployment chooser.
 * Pages 0 and 2 show the two unit pools. Page 1 shows enabled sites with a separate occupant
 * cursor. Page 3 keeps the order supplied by the caller and can end with a site. D_80213778
 * exposes the same work area through SelectionMenu for control and SelectionState for row
 * access.
 *
 * Change ordinary eligibility in stage_map_build_selection_unit_list. For cursor hits and
 * deployment, check the caller that supplies the ordered list. Keep the squad numbers used
 * for lookup distinct from unit slots and visible row positions. The ordinary and ordered
 * paths resolve those numbers differently.
 *
 * D_80213780 is zero while the chooser is busy. Once it becomes nonzero, read the kind in
 * D_80213781 and the result in D_80213782. D_80213783 is a separate preview byte that is
 * cleared on close.
 */
#include "common/bcopy.h"
#include "game/class_sprite_table.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/dialogue_text.h"
#include "game/display_list_cursor.h"
#include "game/map_unit.h"
#include "game/ovl04_window_records.h"
#include "game/ovl09_draw.h"
#include "game/ovl09_stat_tables.h"
#include "game/ovl09_legion_list.h"
#include "game/ovl09_menu.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/selection_display_rows.h"
#include "game/stage_site.h"
#include "game/texture_load_calls.h"
#include "game/unit_record_lookup.h"

struct ShopCategoryRow;

typedef struct {
    s16 field00, field02, field04, field06;
    u16 field08;
} ScenarioCursor;

/*
 * The 0x644 byte scene holds page bounds at +0x5C, row tables starting at +0x60, and five ten
 * byte cursors at +0x604. The fifth cursor belongs to the side panel.
 */
typedef struct {
    s16 slot;
    u8 reserved_02[0x5C - 2];
    u8 first_page, last_page;
    s8 page;
    u8 reserved_5F[0x5D8 - 0x5F];
    u8 row_count;
    u8 indices[0x5F3 - 0x5D9];
    u8 field_5F3, field_5F4, field_5F5;
    s8 focus;
    u8 first_pool_count, second_pool_end;
    s8 field_5F9;
    u8 reserved_5FA[2];
    Panel *panel;
    Panel *subpanel;
    ScenarioCursor pages[5];
    u8 previous_selection;
    u8 field_637;
    u8 step;
    u8 reserved_639[3];
    u8 *header_icon_data;
    u8 phase;
} SelectionMenu;

#define SELECTION_MENU ((SelectionMenu *)D_80213778)

typedef struct { s32 value[4]; } FourValues;

typedef struct { s32 value[10]; } TenValues;

/* Only six rows are projected for drawing. The source tables keep the full list. */
typedef struct {
    SelectionDisplayRow rows[6];
    FourValues label_x_offsets;
    FourValues label_widths;
    FourValues label_styles;
    TenValues digit_tiles;
    FourValues row_icon_tiles;
} SelectionDrawWork;

extern u16 D_800E79B0;
extern u16 D_800E7A30;
extern u8 D_800E7A32[];
extern u8 D_800E7A33;
extern s32 D_800E7A44;
extern s32 D_800E7A48;
extern u16 D_800E7A50;
extern s32 D_800E7A54;
extern u8 D_800E7AB8;
extern u8 D_800E91D0[];
extern u8 D_800E97C3;
extern u16 D_800E97D4;
extern u16 D_800E97D6;
extern u16 D_800E97DC;
extern u16 D_800E97DE;
extern u16 D_800E97E0;
extern u16 D_800E97E6;
extern u16 D_800E97E8;
extern u16 D_800E97EA;
extern u16 D_800E97F0;
extern u16 D_800E97F2;
extern u16 D_800E97F6;
extern u8 D_801951B0[];
extern s32 D_801F1070;
void stage_map_animate_selection_indicators(void);
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern s32 D_801ED5B0;
extern s32 D_801F0B94;
extern s32 D_801F0B98;
extern s32 D_801F0DE0;
extern s32 D_801F3618;
extern s32 D_80214E90;
extern u8 D_800E95AF[][8];
extern s32 D_801F0BA8;
static s32 D_80214E70;
static u8 D_80214E74;
extern u8 D_8018F481;
extern u8 D_801E8564[];
extern s8 D_801F1039[];
extern u8 g_scenario_resource_containers[];
extern u8 D_801969BA[][11];
extern void *D_801F3654;
/* The boot stream fills eight consecutive texture slots beginning here. */
extern void *D_801F0B58[];
extern u8 D_801F0BAB;
extern u16 D_801F0BAA;

/* Diagnostic strings retain the original Shift JIS byte sequences. */
static const char D_80214D10[32] = "\203\206\203j\203b\203g\210\352\227\227\202\315\212\371\202\311\213N\223\256\222\206\202\305\202\267\201B\n";
static const char D_80214D30[36] = "\203\206\203j\203b\203g\226\274\203A\203h\203\214\203X\202\252\202O....No.%d\n";
static const char D_80214D54[48] = "\215\\\220\254\203\206\203j\203b\203g\202\311\203\214\203M\203I\203\223\203\212\201[\203_\201[\202\252\221\266\215\335\202\265\202\334\202\271\202\361\201B\n";
static const char D_80214D84[24] = "\203\214\203M\203I\203\223No.\214\237\215\365\216\270\224s\n";
static const char D_80214D9C[24] = "\203\206\203j\203b\203gNo.\214\237\215\365\216\270\224s\n";
static const FourValues D_80214DB4 = { { 67, 62, 73, 67 } };
static const FourValues D_80214DC4 = { { 48, 56, 38, 48 } };
static const FourValues D_80214DD4 = { { 40, 24, 48, 40 } };
static const TenValues D_80214DE4 = { { 63, 0, 7, 14, 21, 28, 35, 42, 49, 56 } };
static const FourValues D_80214E0C = { { 0, 11, 22, 33 } };

static const u8 D_80214E1C[8] = "{C6}";
static const u8 D_80214E24[8] = "{C7}";
static const u8 D_80214E2C[8] = "{C0}";
static const u8 D_80214E34[12] = "{C1}";

/* Icon dimensions and source coordinates, followed by tile addressing modes. */
Icon151 D_80213180[129] = {
    { 15, 7, 24, 27 },
    { 14, 7, 20, 8 },
    { 17, 7, 7, 27 },
    { 18, 8, 35, 8 },
    { 18, 7, 0, 36 },
    { 33, 8, 30, 38 },
    { 30, 10, 0, 54 },
    { 7, 7, 7, 8 },
    { 29, 10, 0, 44 },
    { 19, 15, 0, 0 },
    { 7, 7, 31, 48 },
    { 7, 7, 39, 48 },
    { 7, 7, 47, 48 },
    { 10, 16, 0, 0 },
    { 22, 48, 0, 0 },
    { 23, 50, 0, 0 },
    { 21, 8, 0, 0 },
    { 21, 8, 0, 8 },
    { 31, 39, 0, 0 },
    { 15, 15, 0, 0 },
    { 9, 10, 0, 0 },
    { 12, 10, 16, 0 },
    { 18, 15, 0, 0 },
    { 20, 15, 19, 0 },
    { 15, 15, 48, 0 },
    { 7, 8, 73, 0 },
    { 23, 8, 25, 0 },
    { 16, 16, 0, 0 },
    { 40, 48, 0, 0 },
    { 48, 46, 0, 0 },
    { 22, 8, 0, 0 },
    { 33, 8, 0, 8 },
    { 32, 8, 0, 8 },
    { 16, 16, 0, 0 },
    { 32, 8, 0, 0 },
    { 30, 8, 0, 16 },
    { 12, 16, 17, 0 },
    { 12, 16, 3, 0 },
    { 3, 8, 19, 0 },
    { 16, 8, 32, 8 },
    { 14, 8, 34, 0 },
    { 18, 8, 0, 24 },
    { 27, 8, 0, 0 },
    { 27, 8, 0, 0 },
    { 45, 8, 0, 8 },
    { 34, 8, 0, 16 },
    { 18, 8, 28, 0 },
    { 32, 8, 0, 32 },
    { 28, 8, 0, 40 },
    { 34, 8, 0, 24 },
    { 38, 8, 0, 48 },
    { 24, 8, 0, 0 },
    { 6, 3, 38, 13 },
    { 37, 8, 0, 9 },
    { 4, 4, 0, 0 },
    { 16, 16, 16, 0 },
    { 16, 16, 0, 0 },
    { 11, 11, 0, 0 },
    { 11, 7, 53, 57 },
    { 21, 7, 32, 57 },
    { 7, 8, 20, 36 },
    { 7, 8, 55, 49 },
    { 6, 6, 54, 9 },
    { 15, 17, 0, 14 },
    { 16, 12, 16, 0 },
    { 43, 8, 0, 16 },
    { 62, 16, 0, 0 },
    { 47, 16, 0, 0 },
    { 48, 16, 0, 0 },
    { 30, 8, 0, 8 },
    { 6, 6, 14, 8 },
    { 8, 8, 0, 0 },
    { 25, 8, 0, 24 },
    { 9, 12, 0, 0 },
    { 17, 8, 0, 8 },
    { 7, 7, 0, 0 },
    { 7, 7, 8, 0 },
    { 20, 8, 27, 24 },
    { 15, 15, 0, 0 },
    { 32, 32, 0, 0 },
    { 99, 5, 15, 0 },
    { 88, 8, 0, 0 },
    { 16, 16, 0, 0 },
    { 97, 8, 0, 0 },
    { 26, 8, 0, 0 },
    { 26, 8, 0, 0 },
    { 8, 16, 0, 0 },
    { 8, 16, 8, 0 },
    { 15, 8, 30, 8 },
    { 16, 7, 0, 63 },
    { 17, 6, 0, 7 },
    { 35, 8, 0, 8 },
    { 31, 21, 0, 0 },
    { 240, 2, 0, 0 },
    { 16, 24, 0, 0 },
    { 10, 9, 0, 0 },
    { 16, 8, 6, 0 },
    { 16, 8, 22, 0 },
    { 256, 1, 0, 0 },
    { 256, 8, 0, 0 },
    { 8, 3, 0, 0 },
    { 8, 3, 4, 0 },
    { 8, 3, 8, 0 },
    { 8, 33, 0, 0 },
    { 2, 33, 9, 0 },
    { 11, 33, 12, 0 },
    { 6, 7, 0, 8 },
    { 19, 13, 0, 0 },
    { 16, 11, 16, 0 },
    { 124, 13, 0, 0 },
    { 80, 10, 0, 0 },
    { 66, 10, 0, 0 },
    { 52, 10, 0, 0 },
    { 91, 6, 0, 0 },
    { 91, 4, 0, 0 },
    { 82, 24, 0, 0 },
    { 82, 19, 0, 0 },
    { 20, 20, 0, 0 },
    { 16, 24, 0, 0 },
    { 16, 24, 16, 0 },
    { 20, 7, 0, 0 },
    { 54, 8, 0, 0 },
    { 16, 8, 0, 0 },
    { 14, 8, 16, 0 },
    { 28, 8, 0, 8 },
    { 25, 8, 0, 16 },
    { 22, 8, 0, 24 },
    { 22, 8, 0, 32 },
    { 2, 7, 25, 24 },
};
TexMode151 D_80213588[12] = {
    { 0, 0, 6, 6 },
    { 2, 2, 0, 0 },
    { 0, 0, 0, 0 },
    { 1, 1, 5, 5 },
    { 2, 0, 4, 4 },
    { 0, 0, 4, 4 },
    { 2, 0, 4, 0 },
    { 2, 2, 4, 3 },
    { 0, 0, 6, 4 },
    { 1, 1, 0, 0 },
    { 0, 0, 5, 0 },
    { 0, 2, 0, 3 },
};
u8 D_80213648[32] = {
    0xE7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE3, 0x00, 0x10, 0x01, 0x00, 0x00, 0x80, 0x00,
    0xD7, 0x00, 0x00, 0x02, 0x80, 0x00, 0x80, 0x00, 0xDF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static u32 D_80213668[2] = { 0 };

/* The command menu and unit chooser reuse the same scene buffer. */
MenuState *D_80213670 = (MenuState *)D_800E91D0;
static u32 D_80213674[3] = { 0 };
static u16 D_80213680[16] = {
    0x001F, 0x533F, 0x19B7, 0x6C36, 0x7413, 0xD7C1, 0xB681, 0x6381,
    0x5B07, 0x9501, 0xF7D7, 0xFFE5, 0x6311, 0x0001, 0x0001, 0x0001,
};
static u8 D_802136A0[216] = {
    0x03, 0x03, 0x08, 0x08, 0x0D, 0x0D, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x03, 0x0C, 0x00, 0x00, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x03, 0x08, 0x06, 0x0A, 0x0A, 0x06, 0x0D, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x0C, 0x02, 0x01, 0x00, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x08, 0x06, 0x0B, 0x0B, 0x0A, 0x05, 0x09, 0x0D, 0x03, 0x03, 0x03, 0x0C,
    0x00, 0x01, 0x02, 0x0D, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x08, 0x0A, 0x0B, 0x0B, 0x0A, 0x05, 0x07, 0x0D, 0x0C, 0x03, 0x0D, 0x0D,
    0x02, 0x01, 0x02, 0x0D, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x0D, 0x0A, 0x0A, 0x0A, 0x05, 0x06, 0x07, 0x0D, 0x0C, 0x0D, 0x02, 0x01,
    0x00, 0x00, 0x00, 0x02, 0x0D, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x0D, 0x06, 0x05, 0x05, 0x06, 0x07, 0x07, 0x0D, 0x0C, 0x0D, 0x02, 0x01,
    0x02, 0x02, 0x02, 0x01, 0x0D, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x04, 0x0D, 0x09, 0x07, 0x07, 0x07, 0x0D, 0x0C, 0x0C, 0x0C, 0x0D, 0x02,
    0x01, 0x01, 0x01, 0x0D, 0x0C, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x03, 0x04, 0x0D, 0x0D, 0x0D, 0x0D, 0x0C, 0x0C, 0x03, 0x03, 0x0C, 0x0D,
    0x0D, 0x0D, 0x0D, 0x0C, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x03, 0x03, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x0C,
    0x0C, 0x0C, 0x0C, 0x0C, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
};
static SelectionState *D_80213778 = (SelectionState *)D_800E91D0;
static s16 D_8021377C = 32;
static s16 D_8021377E = 16;
u8 D_80213780 = 1;
u8 D_80213781 = 0;
u8 D_80213782 = 0;
u8 D_80213783 = 0;
static u16 D_80213784[4] = { 0x0000, 0xF7BD, 0x5A17, 0xCEF3 };
static u16 D_8021378C[4] = { 0x0000, 0x1085, 0x94D3, 0x42CD };
static u16 D_80213794[26] = {
    0x0000, 0xD697, 0xE729, 0xB597, 0x0000, 0x78C7, 0x79CF, 0x6A95,
    0x0000, 0x39CF, 0x0001, 0x2109,
};
static u32 D_802137C8[2] = { 0xDF000000, 0 };
static u8 D_802137D0[128] = {
    0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x66, 0x66, 0x66, 0x00, 0x66, 0x66, 0x66,
    0x00, 0x66, 0x66, 0x66, 0x00, 0x06, 0x66, 0x66, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static u32 D_80213850[2] = { 0xDF000000, 0 };
static u16 D_80213858[16] = { 0xAD5E, 0xAD1F, 0x945B, 0x83D5, 0xACDF, 0x8C17, 0x941B };
static u32 D_80213878[2] = { 0xDF000000, 0 };
static u8 D_80213880[320] = {
    0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x02, 0x03, 0x04, 0x04, 0x04, 0x04, 0x02, 0x04, 0x04, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x04, 0x02, 0x03, 0x04,
    0x04, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x04, 0x04, 0x02, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x03, 0x04, 0x04, 0x02, 0x02, 0x02, 0x02, 0x04, 0x04, 0x02, 0x02, 0x04, 0x04, 0x02, 0x04, 0x04, 0x02, 0x04,
    0x04, 0x02, 0x04, 0x04, 0x02, 0x02, 0x04, 0x04, 0x02, 0x02, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x04, 0x04, 0x02, 0x04,
    0x04, 0x02, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x03, 0x03, 0x02, 0x02, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x04, 0x04, 0x04, 0x02, 0x04,
    0x04, 0x04, 0x04, 0x02, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x03, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x02, 0x03, 0x04, 0x04, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x04, 0x04, 0x02, 0x04,
    0x04, 0x02, 0x04, 0x04, 0x02, 0x03, 0x04, 0x04, 0x02, 0x03, 0x02, 0x01, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x05, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
    0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static u32 D_802139C0[2] = { 0xDF000000, 0 };
static u16 D_802139C8[256] = { 0x5294, 0x8211, 0x9AD7, 0xCBDF, 0xF6B5, 0x28C7 };
static u8 D_80213BC8 = 0;
static u8 D_80213BC9 = 0;
static u16 D_80213BCA = 0;

extern const u16 D_801EC740[];
extern const u8 D_801ECB60[];
extern const u8 D_801EC760[];
extern const u16 D_80212768[];
extern u8 D_801F39B0[];
extern s32 D_801F3678;
extern struct SquadScreenState *D_801ED5C0;
extern s32 D_80213BCC[][2];

int func_0000735C(unsigned short, void *, short, short, short, short, unsigned short);
void func_0015DF10(unsigned int value);
void *resource_load_decompressed(u32);
void func_00052284(Panel *panel);
void func_0005c090(s32, s32);
s32 func_0005c110(s32);
void stage_map_update_list_cursor(struct ShopCategoryRow *row);
void *resource_free(void *);
void func_0004ef18(void);
void *resource_alloc(unsigned int);
void *memcpy_00023884(void *dst, const void *src, u32 n);
void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);
void stage_site_get_owner_faction(u16, s8 *, u8 *);
void stage_map_load_palette_256(u32);
s32 class_get_icon_index(s32 primary, s32 secondary);

static void func_00157EE8(void);
static s8 func_00157F54(s8 cur, s8 page);
static void func_00158024(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data);
static void func_001581D8(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data);
static void func_00159A90(SortRec *list, s16 n);
static void func_00159BAC(u8 *a, s16 n);
static void func_00159C4C(LegionListEntry *a, s16 n);
static void func_00159D54(LegionListEntry *sets, s32 nsets, LegionListItem *items, s32 n);
void stage_map_draw_unit_and_site_selection(Panel *panel, s32 slot);
void stage_map_draw_selection_sublist(Panel *panel, s32 slot);

/*
 * The first four bytes of SortRec hold unit slot, tagged squad number, status and role.
 * SortRec.key at +4 controls ordering. SelectionUnitRow.key instead names byte zero.
 */
#define UNIT_GROUP(unit) ((unit)->squad_index)
#define FIRST_POOL_COUNT (SELECTION_MENU->first_pool_count)
#define SECOND_POOL_END (SELECTION_MENU->second_pool_end)
#define ENTRY_BYTE(entry, offset) (((u8 *)&(entry).a)[offset])
#define RECORD_GROUP(unit) (((u8 *)(unit))[4])
#define LIST_VALUE(list, slot) ((list)[slot])
/* Each ordered input is a signed word. Byte 3 holds its low byte on the target. */
#define LIST_UNIT_INDEX(list, slot) (((u8 *)&(list)[slot])[3])
/* Source 0xFE reserves a visible separator with no record. Navigation skips one such row. */
#define WRITE_SEPARATOR(entry, empty_priority) { \
    (entry)->source_id = 0xFE; \
    (entry)->record_or_fallback = 0; \
    (entry)->priority = (empty_priority); \
    (entry)->record_kind = 0; \
    (entry)->trailing = 0; \
}
#define CLIP4(value) (((u32)(value) << 2) & (u32)(~(s32)(s16)((u32)(value) << 2) >> 31) & 0xFFC)
/* These two status textures use 24 by 9 RGBA16 texels. The packed line
 * and inclusive tile bounds agree with the project's texture field layout.
 * Keep these fixed dimensions as constant expressions: KMC retains extra
 * operations when the same fields are first built through scalar locals. */
#define STATUS_RGBA16_LINE(width) (((width) * 2U + 7U) >> 3)
#define STATUS_RGBA16_LOAD(width, height) \
    (0x07000000U | ((((width) * (height) - 1U) & 0xFFFU) << 12) | \
     (((2048U + STATUS_RGBA16_LINE(width) - 1U) / STATUS_RGBA16_LINE(width)) & 0xFFFU))
#define STATUS_RGBA16_RENDER(width) \
    (0xF5100000U | ((STATUS_RGBA16_LINE(width) & 0x1FFU) << 9))
#define STATUS_TILE_BOUNDS(width, height) \
    (((((width) - 1U) * 4U & 0xFFFU) << 12) | (((height) - 1U) * 4U & 0xFFFU))
#define STATE_BYTES ((u8 *)D_80213778)

/* === Chooser requests === */
/*
 * Request a starting page with argument a. Return 1 on success or log and return 0 if busy.
 * Slot byte +0x88 equal to 0xFF means there is no saved row.
 */
s32 stage_map_open_unit_and_site_list(u8 a) {
    u8 *f = &D_80213780;
    s32 i;
    s32 r;
    if (*f != 0) {
        *f = 0;
        D_80213781 = a;
        i = func_0000735C(0xC000, stage_map_init_unit_and_site_selection, 0x19, 0x28, 0x23, 0x32, 0xC8);
        g_state_slot_records[i].unk88 = 0xFF;
        func_0015DF10(6);
        r = 1;
    } else {
        func_00023940(D_80214D10);
        r = 0;
    }
    return r;
}

/*
 * Request page 3 for the signed unit list and optional site. Return 0 if busy, otherwise
 * store both pointers for the scene and return 1. A negative list word ends the search for unit_id.
 */
s32 stage_map_open_ordered_selection_list(void *site, s32 *list, s32 unit_id) {
    u8 *available = &D_80213780;
    s32 slot;
    s32 row;
    if (*available == 0) {
        func_00023940(D_80214D10);
        return 0;
    }
    *available = 0;
    D_80213781 = 3;
    slot = func_0000735C(0xC000, stage_map_init_unit_and_site_selection, 0x19, 0x28, 0x23, 0x32, 0xC8);
    if (unit_id < 0) {
        goto no_saved_row;
    }
    /* Compare full input words here. The row builder later reads only their low bytes. */
    for (row = 0; list[row] >= 0; row++) {
        if (list[row] == unit_id) {
            break;
        }
    }
    /*
     * Only the first 30 input positions can be restored. The saved ordinal precedes insertion
     * of separators, so it need not point to the same unit in the finished list.
     */
    if (row >= 30 || list[row] < 0) {
    no_saved_row:
        g_state_slot_records[slot].unk88 = 0xFF;
    } else {
        g_state_slot_records[slot].unk88 = row;
    }
    g_state_slot_records[slot].slotsB[0] = site;
    g_state_slot_records[slot].slotsB[1] = list;
    return 1;
}

/* === Page limits and scene setup === */
/* Save the combined unit count temporarily and tag the rows belonging to enabled legions. */
static inline u8 build_legions(s32 limit, LegionRecord *groups, u8 *entries, s32 count) {
    SELECTION_MENU->pages[0].field06 = count;
    return stage_map_build_selection_legion_list(groups, limit, (LegionListEntry *)entries, (LegionListItem *)(STATE_BYTES + 0x60),
                         count);
}

/* Save the legion count temporarily and build the site index against the regrouped units. */
static inline u8 build_other_groups(s32 group_count, s32 legion_count, s32 unit_count, u8 *entries, u8 *state,
                                    u8 *groups) {

    ((SelectionMenu *)state)->pages[2].field06 = legion_count;
    return stage_map_build_selection_site_list((Group151 *)groups, group_count, (GroupOut151 *)entries, (Ref151 *)(state + 0x60),
                         unit_count);
}

/*
 * Replace temporary counts with inclusive last indices. For an empty page the result is
 * negative one.
 */
static inline void initialize_limits(u8 second_page_count, u16 *second_page_last, s16 *third_page_last,
                                     u32 first_page_count, u8 *state) {
    s16 stored_second_count;
    u32 total_count;
    s32 current_first_count;
    s32 first_last;
    s16 second_last;
    u32 third_last;
    first_last = first_page_count - 1;
    /*
     * At +0x5F8 the compacted end covers both pools. Subtract the first count at +0x5F7 for
     * page 2.
     */
    total_count = state[0x5f8];
    *second_page_last = second_page_count;
    *(s16 *)(state + 0x60A) = first_last;
    current_first_count = state[0x5f7];
    third_last = total_count - current_first_count - 1;
    *third_page_last = third_last;
    stored_second_count = *second_page_last;
    second_last = stored_second_count - 1;
    *second_page_last = second_last;
}

/* Clamp the requested page to the available range at +0x5C and +0x5D. */
static inline void init_page(const u8 *bounds) {
    u8 saved_page;
    u8 *menu_state;
    u8 bound;
    u8 clamped_page;
    u32 page_index;
    saved_page = D_80213781;
    menu_state = D_800E91D0;
    page_index = (u32)(u8)saved_page;
    bound = bounds[0x5c];
    if (page_index < bound)
        clamped_page = bound;
    else if ((bound = bounds[0x5d]) < page_index)
        clamped_page = bound;
    else
        clamped_page = saved_page;
    menu_state[0x5e] = clamped_page;
}

/* Store the ordered list limit and restrict forward page navigation to page 3. */
static inline void set_restored_count(u8 count, u8 *after, u8 *before) {
    ((SelectionMenu *)before)->pages[3].field06 = (s16)((u8)count - 1);
    after[0x5D] = 3;
}

/* Clear both panel pointers, the pending occupant count and the transition step. */
static inline void reset_list_panels(u8 *current, u8 *next) {
    ((SelectionMenu *)current)->panel = 0;
    ((SelectionMenu *)current)->subpanel = 0;
    D_80214E74 = 0;
    next[0x638] = 0;
}

/* End at the site page if there are no rows in the second unit pool. */
static inline u16 last_available_page(void) {
    s32 value;
    value = (s32)D_80213778->pages[2].last_drawn_row + 1;
    if (!(value))
        value = 1;
    else
        value = 2;
    return value;
}

/*
 * Position a restored selection beyond the first six rows. From last minus five onward the
 * window shows the final six rows. Otherwise the saved row goes at the bottom.
 */
static inline void restore_window(s16 last, u8 checked_index, u8 saved_index) {
    s16 first_visible;
    u8 *state;
    s32 threshold;
    state = D_800E91D0;
    threshold = (s32)last - 5;
    if (checked_index >= threshold)
        first_visible = last - 5;
    else
        first_visible = saved_index - 5;
    ((SelectionMenu *)state)->pages[3].field02 = first_visible;
}

/*
 * Initialize the chooser for slot. Build the ordinary unit, legion and site tables even for
 * an ordered request, then select the available pages and initialize their cursors.
 */
void stage_map_init_unit_and_site_selection(s32 slot)
{
    s32 entry_count;
    s32 legion_count;
    u8 other_count;
    u8 *entries;
    u8 restored_count;

    *D_800E7A32 |= 8;
    D_800E7A33 |= 1;
    *D_800E7A32 |= 1;
    D_800E7A30 |= 0x200;
    D_800E7A44 = (s32)stage_map_update_unit_and_site_selection;
    D_800E7A48 = (s32)stage_map_animate_selection_indicators;
    D_800E7A50 = 0x644;
    D_800E7A54 = 0;
    ((SelectionMenu *)D_800E91D0)->slot = (s16)slot;
    SELECTION_MENU->first_pool_count = 0U;
    SELECTION_MENU->second_pool_end = 0U;
    SELECTION_MENU->field_5F9 = 0;
    /*
     * The work area fits 50 unit rows at +0x60, ten legions at +0x2B8, 16 sites at +0x358 and
     * 64 compact rows at +0x3D8.
     */
    entries = D_800E91D0 + 0x60;
    entry_count = stage_map_build_selection_unit_list(g_map_unit_ptrs, g_map_unit_active_count, (SortRec *)entries);
    legion_count = build_legions(10, g_legion_records, D_800E91D0 + 0x2b8, entry_count);
    other_count = build_other_groups(D_801F1070, legion_count, SELECTION_MENU->pages[0].field06,
                                     D_800E91D0 + 0x358, STATE_BYTES, D_801951B0);
    initialize_limits(other_count, (u16 *)(STATE_BYTES + 0x614), (s16 *)(STATE_BYTES + 0x61e),
                      SELECTION_MENU->first_pool_count, STATE_BYTES);
    /*
     * An ordered request fixes both bounds at 3. The ordinary range always includes page 1.
     */
    if (D_80213781 == 3) {
        restored_count = stage_map_build_ordered_selection_list((SortRec *)entries, SELECTION_MENU->pages[0].field06 + 1,
                                       (CompactSelectionEntry *)(D_800E91D0 + 0x3D8), g_map_unit_ptrs);
        {
            u8 *before = STATE_BYTES;
            ((SelectionMenu *)before)->first_page = 3;
            set_restored_count(restored_count, STATE_BYTES, before);
        }
    } else {
        SELECTION_MENU->pages[3].field06 = 0;
        if ((SELECTION_MENU->pages[0].field06 + 1) != 0) {
            SELECTION_MENU->first_page = 0U;
        } else {
            SELECTION_MENU->first_page = 1U;
        }
        {
            u8 *menu = STATE_BYTES;
            ((SelectionMenu *)menu)->last_page = last_available_page();
        }
    }
    init_page(STATE_BYTES);
    /*
     * Clear the selection and first visible index for each ordinary cursor before setting six
     * visible lines per page.
     */
    D_800E97D4 = 0;
    D_800E97DE = 0;
    D_800E97E8 = 0;
    D_800E97D6 = 0;
    D_800E97E0 = 0;
    D_800E97EA = 0;
    /* KMC schedules these three page stores together with byte-based addresses. */
    *(s16 *)(STATE_BYTES + 0x608) = 6;
    *(s16 *)(STATE_BYTES + 0x612) = 6;
    *(s16 *)(STATE_BYTES + 0x61C) = 6;
    D_800E97DC = 0xFF;
    D_800E97E6 = 0xFF;
    D_800E97F0 = 0xFF;
    D_800E97C3 = 0;
    SELECTION_MENU->field_5F4 = 0x90;
    SELECTION_MENU->field_5F5 = 0;
    SELECTION_MENU->focus = 1;
    {
        u8 *current = STATE_BYTES;
        current[0x636] = 0;
        reset_list_panels(current, STATE_BYTES);
    }
    {
        SelectionMenu *out;
        u8 *menu;
        s32 raw = D_800E7AB8;
        u8 index = (u8)raw;
        s16 confirmed;
        out = ((SelectionMenu *)D_800E91D0);
        /*
         * An absent or out of range saved row starts at zero. Indices 0 through 5 share
         * origin zero.
         */
        if (index == 255 || ((SelectionMenu *)(menu = STATE_BYTES))->pages[3].field06 < index) {
            D_800E97F2 = 0;
            ((SelectionMenu *)D_800E91D0)->pages[3].field02 = 0;
        } else {
            confirmed = index;
            out->pages[3].field00 = confirmed;
            if ((u32)index >= 6) {
                restore_window(((SelectionMenu *)menu)->pages[3].field06, index, (u8)raw);
            } else {
                ((SelectionMenu *)D_800E91D0)->pages[3].field02 = 0;
            }
        }
    }
    D_800E97F6 = 6;
    ((SelectionMenu *)D_800E91D0)->pages[3].field08 = 0xFF;
    func_00157EE8();
    stage_map_init_selection_sublist_cursor(SELECTION_MENU->row_count, &SELECTION_MENU->pages[4], 1);
    SELECTION_MENU->phase = 0;
    /*
     * Latch a held page advance input so the button used to open the list cannot immediately
     * advance it.
     */
    if (D_800E79B0 & 0x2020) {
        SELECTION_MENU->field_637 = 1;
        return;
    }
    SELECTION_MENU->field_637 = 0;
}

/* === Panel phases and input === */
/*
 * Advance the scene from opening to navigation, closing and release. Both transitions wait
 * for step 6. Focus 1 controls the main list and focus 2 controls the selected site
 * occupants.
 */
void stage_map_update_unit_and_site_selection(s32 slot) {
    SelectionMenu *state_entry = SELECTION_MENU;
    u8 phase = state_entry->phase;
    ScenarioCursor *active_page = &SELECTION_MENU->pages[SELECTION_MENU->page];
    u8 rows;
    /* KMC frame gap above the outgoing arguments. The original locals are unknown. */
    u8 unused_frame[16];

    switch (phase) {
    case 0: {
        u8 step = SELECTION_MENU->step;
        if (step == 0) {
            s32 *mode = &D_801F0DE0;
            /*
             * Deployment uses a 128 pixel panel. The ordinary width is 158 and both heights
             * are 114.
             */
            u32 width = ((*mode != 12) ? 0x9E : 0x80);
            Panel *panel;
            {
                u16 x, y;
                s32 center;
                u8 *owner;
                void *data;
                data = resource_load_decompressed(0x01DEDD82U);
                owner = STATE_BYTES;
                x = D_8021377C;
                center = x + (width >> 1);
                y = D_8021377E;
                ((SelectionMenu *)owner)->header_icon_data = data;
                panel = func_00051eb0(0x400, 0, stage_map_draw_unit_and_site_selection, center - 4, y + 53, center + 4, y + 61, x, y,
                                      x + width, y + 114);
            }
            SELECTION_MENU->panel = panel;
            ((Panel *)panel)->flags |= 8;
            SELECTION_MENU->step++;
            /*
             * Deployment opens the squad summary immediately, using only the low six preview
             * bits as the selected index.
             */
            if (*mode == 0xC) {
                s32 selection_id;
                func_001581D8(SELECTION_MENU->page, STATE_BYTES + 0x604, STATE_BYTES + 0x60,
                              STATE_BYTES + 0x2B8, STATE_BYTES + 0x358);
                D_801ED5B0 = -1;
                D_801F0B94 = 0xAF;
                D_801F0B98 = 0x38;
                selection_id = D_80213783 & 0x3F;
                D_80214E90 = selection_id;
                D_801F3618 = selection_id;
                stage_map_update_squad_summary_panels(1, selection_id);
                return;
            }
            return;
        }
        if (step == 6) {
            state_entry->phase = 1;
            SELECTION_MENU->step = 0;
            return;
        }
        state_entry->step = step + 1;
        return;
    }
    case 1:
        /*
         * The draw pass publishes the highlighted site count. Recreate the side panel when
         * the main selection changes and remove it when the count drops to zero.
         */
        if (D_80214E74 != 0) {
            void *sub = SELECTION_MENU->subpanel;
            if (sub == 0 || SELECTION_MENU->previous_selection != active_page->field00) {
                if (sub != 0) {
                    panel_destroy(sub);
                    SELECTION_MENU->subpanel = 0;
                }
                func_00157EE8();
                stage_map_init_selection_sublist_cursor(SELECTION_MENU->row_count, &SELECTION_MENU->pages[4], 0);
                rows = SELECTION_MENU->row_count;
                /*
                 * Display up to four 16 pixel lines plus 12 pixels of padding. The cursor
                 * retains the full count.
                 */
                if (rows >= 5U) {
                    rows = 4;
                }
                SELECTION_MENU->previous_selection = (u8)(u16)active_page->field00;
                SELECTION_MENU->subpanel = panel_create(
                    0x400U, 0U, stage_map_draw_selection_sublist, (s16)((u16)D_8021377C + 0xAA),
                    (s16)(s32)(s16)((u16)D_8021377E +
                                    (((active_page->field00 - active_page->field02) * 0x10) + 6)),
                    (s16)(s32)(s16)((u16)D_8021377C + 0x108),
                    (s16)(s32)(s16)((s32)((u16)D_8021377E +
                                    (((active_page->field00 - active_page->field02) * 0x10) + 6)) +
                                    (u32)((rows * 0x10) + 0xC)));
            }
        }
        if (D_80214E74 == 0) {
            if (SELECTION_MENU->subpanel != 0) {
                panel_destroy(SELECTION_MENU->subpanel);
                SELECTION_MENU->subpanel = 0;
            }
        }
        break;
    case 2: {
        u8 step = SELECTION_MENU->step;
        if (step == 0) {
            Panel *sub;
            /* The main panel closes to the same eight pixel square in both width modes. */
            SELECTION_MENU->panel->field4C = D_8021377C + 0x4B;
            SELECTION_MENU->panel->field50 = D_8021377E + 0x35;
            SELECTION_MENU->panel->field54 = D_8021377C + 0x53;
            SELECTION_MENU->panel->field58 = D_8021377E + 0x3D;
            func_00052284(SELECTION_MENU->panel);
            sub = SELECTION_MENU->subpanel;
            if (sub != 0) {
                s32 height, base_y;
                rows = SELECTION_MENU->row_count;
                if (rows >= 5U) {
                    rows = 4;
                }
                height = rows;
                height = height * 16;
                height += 12;
                sub->field4C = D_8021377C + 213;
                {
                    Panel *p = SELECTION_MENU->subpanel;
                    base_y = D_8021377E;
                    {
                        s32 off = ((active_page->field00 - active_page->field02) * 16) + 20;
                        p->field50 = (((base_y + off) * 2 + height) >> 1) - 4;
                    }
                }
                SELECTION_MENU->subpanel->field54 = D_8021377C + 221;
                {
                    Panel *p = SELECTION_MENU->subpanel;
                    s32 off = ((active_page->field00 - active_page->field02) * 16) + 20;
                    p->field58 = (((base_y + off) * 2 + height) >> 1) + 4;
                }
                func_00052284(SELECTION_MENU->subpanel);
            }
            SELECTION_MENU->step++;
            /*
             * End the deployment summary and clear its selection before releasing the list.
             */
            if (D_801F0DE0 == 0xC) {
                stage_map_update_squad_summary_panels(0, D_80214E90);
                D_801F3618 = -1;
                return;
            }
            return;
        }
        if (step == 6) {
            state_entry->phase = 3;
            SELECTION_MENU->step = 0;
            return;
        }
        state_entry->step = step + 1;
        return;
    }
    case 3:
        /*
         * Signal completion, clear only the live preview and release the header image at
         * +0x63C.
         */
        D_80213780 = 1;
        {
            void *buf = *(void **)(STATE_BYTES + 0x63C);
            D_80213783 = 0;
            resource_free(buf);
        }
        *D_800E7A32 |= 2;
        return;
    }

    {
        u16 btn = *D_800C4BDC;
        s8 focus;
        /*
         * Confirm resolves the focused row before closing. Result consumers wait for phase 3.
         */
        if (btn & 0x8000) {
            func_00158024(SELECTION_MENU->page, STATE_BYTES + 0x604, STATE_BYTES + 0x60,
                          STATE_BYTES + 0x2B8, STATE_BYTES + 0x358);
            SELECTION_MENU->phase = 2U;
            func_0015DF10(6U);
            return;
        }
        /*
         * Back first leaves the occupant list. A second back on the main list cancels both
         * result bytes.
         */
        if (btn & 0x4000) {
            if (SELECTION_MENU->focus == 1) {
                D_80213781 = 0xFF;
                D_80213782 = 0xFF;
                SELECTION_MENU->phase = 2U;
            } else {
                SELECTION_MENU->focus = 1;
            }
            func_0015DF10(1U);
            return;
        }
        SELECTION_MENU->focus =
            func_00157F54(SELECTION_MENU->focus, SELECTION_MENU->page);
        focus = SELECTION_MENU->focus;
        if (focus == 1) {
            s8 page = SELECTION_MENU->page;
            if (page == 3) {
                s16 prev_sel = SELECTION_MENU->pages[3].field00;
                ScenarioCursor *cur;
                s16 sel;
                /*
                 * Page 3 uses the cursor at +0x622. Treat 0xFE as one extra step in the
                 * direction of movement, adjusting the origin if the separator is at a window
                 * edge.
                 */
                stage_map_update_list_cursor((struct ShopCategoryRow *)(STATE_BYTES + 0x622));
                cur = &SELECTION_MENU->pages[SELECTION_MENU->page];
                sel = cur->field00;
                if (D_80213778->mode_three_rows[sel].source_index == 0xFE) {
                    /* An unchanged selection on a separator takes the backward path too. */
                    if (prev_sel < sel) {
                        if (sel == (cur->field04 - 1) + cur->field02) {
                            if (cur->field02 < cur->field06 - (cur->field04 - 1)) {
                                cur->field02++;
                            }
                        }
                        cur->field00 = (cur->field00 < cur->field06) ? (cur->field00 + 1) : cur->field06;
                    } else {
                        if (sel == cur->field02) {
                            if (sel != 0) {
                                cur->field02--;
                            }
                        }
                        cur->field00 = (cur->field00 > 0) ? (cur->field00 - 1) : 0;
                    }
                }
            } else {
                stage_map_update_list_cursor((struct ShopCategoryRow *)(STATE_BYTES + ((page * 0xA) + 0x604)));
            }
            {
                u16 rep = *D_800C4C4C;
                /*
                 * Mask 0x10 cycles backward and 0x2020 cycles forward. Both wrap and discard
                 * an old side panel.
                 */
                if (rep & 0x10) {
                    u8 old_page = SELECTION_MENU->page;
                    SELECTION_MENU->page = (SELECTION_MENU->first_page < SELECTION_MENU->page) ? (SELECTION_MENU->page - 1) : SELECTION_MENU->last_page;
                    if (SELECTION_MENU->page != old_page) {
                        func_0015DF10(2U);
                        if (SELECTION_MENU->subpanel != 0) {
                            panel_destroy(SELECTION_MENU->subpanel);
                            SELECTION_MENU->subpanel = 0;
                        }
                    }
                } else if (!SELECTION_MENU->field_637 && (rep & 0x2020)) {
                    u8 old_page = SELECTION_MENU->page;
                    SELECTION_MENU->page = (SELECTION_MENU->page < SELECTION_MENU->last_page) ? (SELECTION_MENU->page + 1) : SELECTION_MENU->first_page;
                    if (SELECTION_MENU->page != old_page) {
                        func_0015DF10(2U);
                        if (SELECTION_MENU->subpanel != 0) {
                            panel_destroy(SELECTION_MENU->subpanel);
                            SELECTION_MENU->subpanel = 0;
                        }
                    }
                } else if ((*D_800C4BDC & 0x1000) && ((SELECTION_MENU->page == 0 ||
                                                       SELECTION_MENU->page == 2) ||
                                                      (SELECTION_MENU->page == 3 && D_801F0DE0 != 0xC))) {
                    /*
                     * Flag 35 selects fatigue in place of status icons. The site page and
                     * deployment page 3 omit this toggle.
                     */
                    if (func_0005c110(35) != 0) {
                        func_0005c090(35, 0);
                    } else {
                        func_0005c090(35, 1);
                    }
                    func_0015DF10(0U);
                }
            }
            /*
             * Release the opening latch when the advance input clears or the reverse input is
             * held.
             */
            if ((SELECTION_MENU->field_637 != 0) && (!(D_800E79B0 & 0x2020) || (D_800E79B0 & 0x10))) {
                SELECTION_MENU->field_637 = 0U;
            }
            func_00157EE8();
        } else if (focus == 2) {
            stage_map_update_list_cursor((struct ShopCategoryRow *)(&SELECTION_MENU->pages[4]));
        }
        /*
         * Refresh the preview after movement. Deployment mirrors its low six bits to both
         * summary indices.
         */
        D_80213780 = 0;
        func_001581D8(SELECTION_MENU->page, STATE_BYTES + 0x604, STATE_BYTES + 0x60,
                      STATE_BYTES + 0x2B8, STATE_BYTES + 0x358);
        if (D_801F0DE0 == 0xC) {
            s32 val = D_80213783 & 0x3F;
            D_80214E90 = val;
            D_801F3618 = val;
        }
    }
}

/*
 * Advance the indicators. Bit 7 of field_5F3 flips every 16 steps. Set adds two to field_5F4
 * and clear subtracts two.
 */
void stage_map_animate_selection_indicators(void) {
    u8 v;
    v = SELECTION_MENU->field_5F3;
    if ((s8)(v & 0x7F) >= 0x10) {
        SELECTION_MENU->field_5F3 = v & 0x80;
        SELECTION_MENU->field_5F3 ^= 0x80;
    }
    SELECTION_MENU->field_5F3++;
    if (SELECTION_MENU->field_5F3 & 0x80) {
        SELECTION_MENU->field_5F4 += 2;
    } else {
        SELECTION_MENU->field_5F4 -= 2;
    }
    /*
     * The low part of field_5F5 moves between zero and four. Bit 7 marks the return
     * direction.
     */
    v = SELECTION_MENU->field_5F5;
    if (v & 0x80) {
        if (v & 0xF) {
            SELECTION_MENU->field_5F5 = v - 1;
            SELECTION_MENU->field_5F5 |= 0x80;
        } else {
            SELECTION_MENU->field_5F5 = 0;
        }
    } else if ((v & 0xF) < 4) {
        SELECTION_MENU->field_5F5 = v + 1;
        SELECTION_MENU->field_5F5 &= 0x7F;
    } else {
        SELECTION_MENU->field_5F5 = 0x84;
    }
    func_0004ef18();
}

/* === Occupant focus and result encoding === */
/*
 * Copy the current site occupant count to +0x5D8. Other pages clear it, keeping focus on the
 * main list.
 */
static void func_00157EE8(void)
{
  u8 *o = STATE_BYTES;
  u8 *new_var;
  s8 v = o[0x5E];
  /*
   * Read the low selection byte at cursor offset 1. The site count is byte 4 of the eight
   * byte row at +0x358.
   */
  u8 k = o[0x605 + (v * 10)];
  if (v == 1)
  {
    new_var = &(o + (k * 8))[0x35C];
    o[0x5D8] = *new_var;
  }
  else
  {
    o[0x5D8] = 0;
  }
}

/*
 * Reset the occupant cursor to its first four rows. The low byte of count gives the inclusive
 * limit after subtracting one, including negative one when empty.
 */
void stage_map_init_selection_sublist_cursor(int count, void *cursor, s32 unused_arg)
{
    ScenarioCursor *page = cursor;

    page->field04 = 4;
    page->field00 = 0;
    page->field02 = 0;
    page->field06 = (s16)((count & 0xFF) - 1);
    page->field08 = 0xFF;
}

/*
 * Return the new focus. Right can leave the main list only for a nonempty sublist. Left
 * returns from focus 2. The page argument is unused.
 */
static s8 func_00157F54(s8 cur, s8 page) {
    u16 b = *D_800C4C4C;
    if (b & 0x100) {
        if (cur != 1 || SELECTION_MENU->row_count != 0) {
            if (++cur == 2) {
                func_0015DF10(2);
            }
        }
    } else if (b & 0x200) {
        if (cur >= 2) {
            cur--;
            func_0015DF10(2);
        }
    }
    return cur < 0 ? 0 : (cur < 3 ? cur : 2);
}

/*
 * Commit the selected entry. Output kind 0 denotes a unit, kind 1 a site. Ordinary unit pages
 * return the source slot even when the row has moved during sorting.
 */
static void func_00158024(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data)
{
    u8 *output_mode = &D_80213781;
    SelectionPage *pages = page_data;
    SelectionUnitRow *records = record_data;
    SelectionDisplayRow *rows = row_data;
    u16 selected;
    s32 record_index;
    u8 squad_index;

    *output_mode = mode;
    pages += mode;
    selected = pages->indices.bytes.selected_index;

    switch (mode) {
    case 0:
        D_80213782 = records[(u8)selected].key;
        break;
    case 1:
        if (SELECTION_MENU->focus == 2) {
            u8 base;
            /*
             * Cursor 4 supplies the occupant ordinal. Add the site start byte, then read the
             * unit row index at +0x5D9 before fetching its original slot.
             */
            *output_mode = 0;
            base = D_80213778->mode_one_page_offset;
            base += rows[(u8)selected].source_index;
            record_index = D_80213778->pad5D8[1 + base];
            D_80213782 = records[record_index].key;
        } else {
            /* Main site focus returns the compact site ordinal directly. */
            D_80213782 = (u8)selected;
        }
        break;
    case 2:
        /* Page 2 begins after the first pool but still reports unit kind zero. */
        *output_mode = 0;
        selected = (u8)selected + SELECTION_MENU->first_pool_count;
        D_80213782 = records[selected].key;
        break;
    case 3:
        /*
         * D_800E95AF reads the trailing byte of each compact entry. An appended site returns
         * that kind with result zero. Its identity comes from the map cursor.
         */
        *output_mode = D_800E95AF[(u8)selected][0];
        if (*output_mode) {
            D_80213782 = 0;
        } else {
            u32 squad_limit;

            squad_index = 0;
            /*
             * Search for the first active squad with the low seven number bits, ignoring
             * side. An unmatched number leaves index 50 as the result.
             */
            squad_limit = 50;
            for (; squad_index < squad_limit; squad_index++) {
                if (g_squad_records[squad_index].number ==
                        (D_80213778->mode_three_rows[(u8)selected].source_index & 0x7F) &&
                    (g_squad_records[squad_index].flags & 1)) {
                    break;
                }
            }
            D_80213782 = squad_index;
        }
        break;
    }
}

/*
 * Update D_80213783 without committing. Tag a unit index with 0x40 and a site with 0x80. The
 * page and sublist lookups mirror confirmation.
 */
static void func_001581D8(s8 mode, void *page_data, void *record_data,
                   void *unused, void *row_data)
{
    SelectionPage *pages = page_data;
    SelectionUnitRow *records = record_data;
    SelectionDisplayRow *rows = row_data;
    u16 selected;
    s32 record_index;
    u8 squad_index;

    pages += mode;
    selected = pages->indices.bytes.selected_index;

    switch (mode) {
    case 0:
        D_80213783 = records[(u8)selected].key | 0x40;
        break;
    case 1:
        if (SELECTION_MENU->focus == 2) {
            u8 base = D_80213778->mode_one_page_offset;
            base += rows[(u8)selected].source_index;
            record_index = D_80213778->pad5D8[1 + base];
            D_80213783 = records[record_index].key | 0x40;
        } else {
            D_80213783 = (u8)selected | 0x80;
        }
        break;
    case 2:
        selected = (u8)selected + SELECTION_MENU->first_pool_count;
        D_80213783 = records[selected].key | 0x40;
        break;
    case 3:
        /*
         * For an appended site the preview carries the current site index, while confirmation
         * writes zero.
         */
        if (D_800E95AF[(u8)selected][0]) {
            D_80213783 = D_801F0BA8 | 0x80;
        } else {
            u32 squad_limit;

            squad_index = 0;
            squad_limit = 50;
            for (; squad_index < squad_limit; squad_index++) {
                if (g_squad_records[squad_index].number ==
                        (D_80213778->mode_three_rows[(u8)selected].source_index & 0x7F) &&
                    (g_squad_records[squad_index].flags & 1)) {
                    break;
                }
            }
            D_80213783 = squad_index | 0x40;
        }
        break;
    }
}

/*
 * Resolve an untagged index for a visible line. Start at the page origin plus line so the
 * fatigue pass can query rows other than the current selection.
 */
s32 stage_map_resolve_selection_line(s8 mode, s32 line, void *pages, void *records, void *unused, void *rows)
{
    u8 entry;
    s32 record;
    u8 member;
    s32 result = 0;
    pages = (u8 *)pages + mode * (s32)sizeof(SelectionPage);
    entry = ((SelectionPage *)pages)->indices.bytes.first_index + line;
    switch (mode) {
    case 0:
        result = ((SelectionUnitRow *)records)[entry].key;
        break;
    case 1:
        if (SELECTION_MENU->focus == 2) {
            /* On site sublist focus, the occupant offset still comes from cursor 4. */
            u8 base = D_80213778->mode_one_page_offset;
            base += ((SelectionDisplayRow *)rows)[entry].source_index;
            record = *((u8 *)D_80213778 + base + 0x5D9);
            result = ((SelectionUnitRow *)records)[record].key;
        } else {
            result = entry;
        }
        break;
    case 2:
        record = entry;
        record += SELECTION_MENU->first_pool_count;
        result = ((SelectionUnitRow *)records)[record].key;
        break;
    case 3:
        member = 0;
        if (D_800E95AF[entry][0]) {
            result = D_801F0BA8;
        } else {
            /*
             * Keep the same 50 row search and first active match as the preview and
             * confirmation paths.
             */
            u32 bound = mode == 3 ? 50 : 0;
            for (; member < bound; member++) {
                if (g_squad_records[member].number == (D_80213778->mode_three_rows[entry].source_index & 0x7F) && (g_squad_records[member].flags & 1))
                    break;
            }
            result = member;
        }
        break;
    }
    return result;
}

/* === Rows for the visible window === */
/*
 * Copy count rows from the first pool starting at first. Return zero for the side panel
 * count. The display row separates the lead flag, follower flag and pool override.
 */
u8 stage_map_build_first_pool_display_rows(SelectionDisplayRow *rows, u8 first, u8 count)
{
    u8 i;
    for (i = 0; i < count; i++, first++) {
        rows[i].record = D_80213778->list.units[first].record;
        rows[i].field04 = D_80213778->list.units[first].flags & 0x80;
        rows[i].source_index = D_80213778->list.units[first].index;
        rows[i].field06 = D_80213778->list.units[first].value;
        rows[i].flags = 0;
        /* Followers use a connecting mark and suppress their own status column with 0xFF. */
        if (D_80213778->list.units[first].flags & 1) {
            rows[i].field06 = 255;
            rows[i].flags |= 1;
        }
        /* Role mask 0x02 selects scenario characters for the fatigue scan of a tagged row. */
        if (D_80213778->list.units[first].flags & 2) rows[i].field04 |= 1;
    }
    return 0;
}

/*
 * Project the second pool using its offset into the combined table. The selected argument is
 * unused and the side panel count is zero.
 */
u8 stage_map_build_second_pool_display_rows(SelectionDisplayRow *rows, u8 first, u8 count, u8 selected)
{
    u8 i;
    first += SELECTION_MENU->first_pool_count;
    for (i = 0; i < count; i++, first++) {
        rows[i].record = D_80213778->list.units[first].record;
        rows[i].field04 = D_80213778->list.units[first].flags & 0x80;
        rows[i].source_index = D_80213778->list.units[first].index;
        rows[i].field06 = D_80213778->list.units[first].value;
        rows[i].flags = 0;
        if (D_80213778->list.units[first].flags & 1) {
            rows[i].field06 = 255;
            rows[i].flags |= 1;
        }
    }
    return 0;
}

/*
 * Project the ordered window and return zero for the side panel count. Recompute D_80214E70
 * from tagged units visible in this window.
 */
u8 stage_map_build_ordered_display_rows(SelectionDisplayRow *rows, u8 first, u8 count)
{
    u8 i;
    D_80214E70 = 0;
    for (i = 0; i < count; i++, first++) {
        rows[i].record = D_80213778->mode_three_rows[first].record;
        rows[i].field04 = D_80213778->mode_three_rows[first].marker_flags & 0x80;
        rows[i].source_index = D_80213778->mode_three_rows[first].source_index;
        rows[i].field06 = D_80213778->mode_three_rows[first].field_05;
        rows[i].flags = D_80213778->mode_three_rows[first].marker_flags & 1;
        if ((rows[i].source_index & 0x80) && rows[i].source_index < 0xFE) D_80214E70 = 1;
        if (rows[i].flags) rows[i].field06 = 255;
        /*
         * Change only the display copy of an appended site to 0xFF. Its compact source
         * remains zero.
         */
        if (D_80213778->mode_three_rows[first].label_flags) rows[i].source_index = 255;
        if (D_80213778->mode_three_rows[first].marker_flags & 2) rows[i].field04 |= 1;
    }
    return 0;
}

/* === Ordinary units and army order === */
/*
 * Return the combined unit count and save the first pool boundary. MapUnit.squad_index
 * chooses the squad, the first qualifying leader supplies the name, and the unit table slot
 * is retained for confirmation.
 */
/* Build and sort the display list of eligible units in both record pools. */
u8 stage_map_build_selection_unit_list(MapUnit **units, s32 unit_count, SortRec *entries)
{
    u8 written_slot = 0;
    u8 source_id = 0;
    s8 unit_index;
    s8 slot_index;

    FIRST_POOL_COUNT = 0;
    unit_index = 0;
    /*
     * Rows 0 through 29 are available to the first pool before compaction. The second begins
     * at 30.
     */
    SECOND_POOL_END = 30;

    for (; unit_index < unit_count; unit_index++) {
        MapUnit *unit = units[unit_index];
        u32 flags;
        u8 group_id;
        s8 pinned_slot;
        MapUnit *pinned_unit;

        /*
         * Require all bits in 0x31 and reject either bit in 0x1800. Mask 0x08 selects the
         * pool after admission.
         */
        if ((unit->flags & 0x11) != 0x11) {
            continue;
        }
        if (unit->flags & 0x1000) {
            continue;
        }
        if ((unit->flags & 0x820) != 0x20) {
            continue;
        }

        group_id = UNIT_GROUP(unit);
        /*
         * Find the first of five IDs below 100 with squad leader status 0x02. This scan has
         * no separate test for ID zero, HP or petrification.
         */
        for (slot_index = 0; slot_index < 5; slot_index++) {
            u8 member_index = g_squad_records[group_id].members[slot_index];

            if (member_index >= 100U) {
                continue;
            }

            flags = units[unit_index]->flags;
            if (flags & 8) {
                /*
                 * Use the unit slot for the split at 30. Both branches keep the high bit on
                 * the squad number.
                 */
                if (unit_index < 30) {
                    if (!(g_player_character_records[member_index].record.status_flags & 2)) {
                        continue;
                    }
                    entries[FIRST_POOL_COUNT].c = (s32)&g_player_character_records[member_index].record;
                    if (entries[FIRST_POOL_COUNT].c == 0) {
                        func_00023940(D_80214D30, unit_index);
                    }
                    source_id = g_squad_records[group_id].number | 0x80;
                    written_slot = FIRST_POOL_COUNT++;
                    ENTRY_BYTE(entries[(s8)written_slot], 3) = 0;
                } else {
                    if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                        continue;
                    }
                    entries[FIRST_POOL_COUNT].c = (s32)&g_scenario_character_records[member_index];
                    if (entries[FIRST_POOL_COUNT].c == 0) {
                        func_00023940(D_80214D30, unit_index);
                    }
                    source_id = g_squad_records[group_id].number | 0x80;
                    written_slot = FIRST_POOL_COUNT++;
                    /*
                     * Player slots 30 and up use scenario records. Role 2 records this
                     * exception.
                     */
                    ENTRY_BYTE(entries[(s8)written_slot], 3) = 2;
                }
            } else {
                if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                    continue;
                }
                /*
                 * Only the display pointer changes for stage 0x26, squad 30 and a clear
                 * 0x01000000 bit.
                 */
                if (((D_8018F481 == 0x26) & (group_id == 30)) && !(flags & 0x01000000)) {
                    entries[SECOND_POOL_END].c = (s32)D_801E8564;
                } else {
                    entries[SECOND_POOL_END].c = (s32)&g_scenario_character_records[member_index];
                }
                if (entries[SECOND_POOL_END].c == 0) {
                    func_00023940(D_80214D30, unit_index);
                }
                source_id = g_squad_records[group_id].number & 0x7F;
                written_slot = SECOND_POOL_END++;
                ENTRY_BYTE(entries[(s8)written_slot], 3) = 0;
            }
            break;
        }

        /*
         * Every admitted squad needs a matching leader. Otherwise the scan allocates no row
         * and these writes reuse written_slot and source_id.
         */
        pinned_unit = units[unit_index];
        for (pinned_slot = 0; pinned_slot < 8; pinned_slot++) {
            if (D_801F1039[pinned_slot] == UNIT_GROUP(pinned_unit)) {
                break;
            }
        }
        /*
         * The eight squad IDs at D_801F1039 take precedence over 0x20000, then either flag in
         * 0x2002. This byte selects art and does not participate in sorting.
         */
        if (pinned_slot != 8) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 3;
        } else if (pinned_unit->flags & 0x20000) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 2;
        } else if (pinned_unit->flags & 0x2002) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 1;
        } else {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 0;
        }
        /*
         * Byte 0 keeps the unit slot. Byte 1 lets legion and site lookups match the tagged
         * number.
         */
        ENTRY_BYTE(entries[(s8)written_slot], 0) = unit_index;
        ENTRY_BYTE(entries[(s8)written_slot], 1) = source_id;
        entries[(s8)written_slot].key = g_army_squad_order[group_id];
    }

    /*
     * Sort each side independently by army order, then close the gap before the second pool.
     */
    func_00159A90(entries, FIRST_POOL_COUNT);
    func_00159A90(entries + 30, SECOND_POOL_END - 30);
    slot_index = FIRST_POOL_COUNT;
    for (unit_index = 30; unit_index < SECOND_POOL_END; unit_index++, slot_index++) {
        entries[slot_index] = entries[unit_index];
    }
    SECOND_POOL_END = slot_index;
    return slot_index;
}

/* === Legion membership and ordering === */
/*
 * Return the number of enabled legions whose lead is present. Mark the unit rows, sort the
 * legion tables by side and regroup units behind each lead. A legion entry stores indices
 * into items, including its lead at members[0].
 */
u8 stage_map_build_selection_legion_list(LegionRecord *groups, s32 count, LegionListEntry *entries,
                  LegionListItem *items, s32 item_count)
{
    u8 first_count = 0, second_end = 6;
    u8 group, item, slot;

    for (group = 0; group < count; group++) {
        u8 member, key_mask, written, dest;
        u8 key;
        LegionListEntry *out;

        if (!(groups[group].flags & 1)) {
            continue;
        }
        /*
         * When flag 0x80 is set, start at row 6 and keep the squad number unchanged.
         * Otherwise start at row 0 and set bit 7 on the lookup key.
         */
        if (groups[group].flags & 0x80) {
            key_mask = 0;
            dest = second_end;
        } else {
            key_mask = 0x80;
            dest = first_count;
        }

        member = groups[group].squads[0];
        written = 0;
        /*
         * An enabled legion needs a lead with squad flag 0x02. Failure logs a diagnostic and
         * loops indefinitely before the unit lookup.
         */
        if (!(g_squad_records[member].flags & 2)) {
            func_00023940(D_80214D54);
            for (;;) {}
        }
        key = g_squad_records[member].number | key_mask;
        for (item = 0; item < item_count; ++item) {
            if (items[item].index == key) {
                break;
            }
        }
        /* A valid lead absent from the eligible rows omits the entire legion. */
        if (item >= item_count) {
            continue;
        }

        entries[dest].record = items[item].record;
        entries[dest].members[written] = item;
        ++written;
        /*
         * Bit 7 marks the lead. For slots 1 through 4, ignore 0xFF and missing rows and mark
         * each matched follower with bit 0.
         */
        items[item].flags |= 0x80;
        for (slot = 1; slot < 5; slot++) {
            member = groups[group].squads[slot];
            if (member >= 0xFFU) {
                continue;
            }
            key = g_squad_records[member].number | key_mask;
            for (item = 0; item < item_count; ++item) {
                if (items[item].index == key) {
                    break;
                }
            }
            if (item < item_count) {
                entries[dest].members[written] = item;
                ++written;
                items[item].flags |= 1;
            }
        }
        out = entries + dest;
        /*
         * Keep the lead first. Sort the followers by their row positions in the squad ordered
         * pool.
         */
        func_00159BAC(&out->members[1], written - 1);
        out->group = group | key_mask;
        out->count = written;
        out->key = groups[group].number;
        /*
         * Only the low two bits of field_07 are copied. The legion order comes from a
         * separate table.
         */
        out->field06 = groups[group].field_07 & 3;
        out->sort_key = g_army_legion_order[group];
        if (key_mask) {
            first_count++;
        } else {
            second_end++;
        }
    }

    /* Compact the separately sorted blocks and remember the first side count at +0x5F9. */
    func_00159C4C(entries, first_count);
    func_00159C4C(entries + 6, second_end - 6);
    for (slot = first_count, group = 6; group < second_end; ++group) {
        entries[slot] = entries[group];
        ++slot;
    }
    SELECTION_MENU->field_5F9 = first_count;
    func_00159D54(entries, slot, items, item_count);
    return slot;
}

/* === Sites and occupant lookup === */
/*
 * Return the count of sites with flag 0x01, including sites with no matching occupants. Each
 * output row references a slice of indices into the m reordered unit rows at r. The source
 * Group151 records have a 0x24 byte stride.
 */
u8 stage_map_build_selection_site_list(Group151 *g, s32 n, GroupOut151 *out, Ref151 *r, s32 m) {
    u8 cnt = 0;
    u8 k = 0;
    s8 i;
    s8 j;
    s8 x;
    s8 start;
    u8 id;
    u8 c;
    for (i = 0; i < n; i++) {
        if (!(g[i].flags & 1)) {
            continue;
        }
        /*
         * In the full site view the count is at +0x15, members at +0x18 and flags at +0x1C.
         */
        out[cnt].g = &g[i];
        out[cnt].count = g[i].count;
        out[cnt].start = k;
        start = k;
        /*
         * The bound reads out[i] even though setup writes out[cnt]. Gaps in enabled sites can
         * separate these indices. Page 1 also uses the output ordinal as the site ID.
         */
        for (j = 0; j < out[i].count; j++) {
            id = g[i].members[j];
            /*
             * Each occupant ID indexes both tables directly. Tag its squad number with the
             * player bit convention before matching the first unit row with that number.
             */
            if (g_map_unit_ptrs[id]->flags & 8) {
                c = g_squad_records[id].number | 0x80;
            } else {
                c = g_squad_records[id].number & 0x7F;
            }
            for (x = 0; x < m; x++) {
                if (r[x].id == c) {
                    break;
                }
            }
            if (x != m) {
                SELECTION_MENU->indices[k++] = x;
            }
        }
        /*
         * Replace the source count with the number found and sort only this site's unit row
         * indices.
         */
        out[cnt].count = k - start;
        cnt++;
        func_00159BAC(&STATE_BYTES[0x5D9 + start], (u8)(k - start));
    }
    /*
     * The 26 bytes at +0x5D9 include this final sentinel. Leave room after all site slices.
     */
    SELECTION_MENU->indices[k] = 0xFF;
    return cnt;
}

/* === Ordered units and optional site === */
/*
 * Use the caller list in pointer slot 1 and optional site in slot 0. Return the number of
 * compact rows including separators and the site. The ordinary unit eligibility filter is
 * absent here and primary_pool_count is unused.
 */
/* Build the compact selection entries for the ordered unit indices. */
u8 stage_map_build_ordered_selection_list(SortRec *previous_entries, s32 primary_pool_count,
                 CompactSelectionEntry *entries, MapUnit **units)
{
    s32 *ordered_units = ((s32 **)g_scenario_resource_containers)[1];
    void *extra_record = ((void **)g_scenario_resource_containers)[0];
    u32 separator_state = 0;
    u8 source_id = 0;
    s8 list_index;
    s8 entry_index;
    MapUnit *priority_unit;

    list_index = 0;
    entry_index = 0;
    /*
     * Each nonnegative word consumes a row. Leave space among the 64 entries for inserted
     * separators and the optional final record.
     */
    for (; LIST_VALUE(ordered_units, list_index) >= 0; list_index++, entry_index++) {
        u8 unit_index = LIST_UNIT_INDEX(ordered_units, list_index);
        s8 member_slot = 0;
        /* Keep the unit slot stride first in KMC's address add. */
        MapUnit **initial_slot = (MapUnit **)((u32)unit_index * (u32)sizeof(*units) + (u32)units);
        u8 group_id = (*initial_slot)->squad_index;
        MapUnit **unit_slot = initial_slot;
        const u8 *group_members_base = (const u8 *)D_801971F2;
        u32 group_offset = (u32)group_id * sizeof(DisplayGroupRecord);
        const DisplayGroupRecord *group = (const DisplayGroupRecord *)(group_members_base + group_offset);
        s8 pinned_slot;
        MapUnit *unit;
        /* Keep the indexed record offset first in both alternate-pool address adds. */
        void *record_data = g_scenario_character_records;

        /*
         * As in the ordinary list, require a leader in the proper record pool. The outer loop
         * advances the output even if no member qualifies.
         */
        for (; member_slot < 5; member_slot++) {
            u8 member_index = group->members[member_slot];
            CompactSelectionEntry *entry;

            if (member_index >= 100U) {
                continue;
            }
            if ((*unit_slot)->flags & 8) {
                if (unit_index < 30) {
                    if (!(g_player_character_records[member_index].record.status_flags & 2)) {
                        continue;
                    }
                    entry = (CompactSelectionEntry *)((u32)((s32)entry_index * (s32)(sizeof(*entries))) + (u32)entries);
                    entry->record_or_fallback = &g_player_character_records[member_index].record;
                    {
                        u32 group_source;

                        /* KMC barrier: preserves byte load and kind store scheduling. */
                        do {
                            group_source = ((const u8 *)g_squad_records)[group_offset];
                            entry->record_kind = 0;
                        } while (0);
                        source_id = group_source | 0x80;
                    }
                } else {
                    if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                        continue;
                    }
                    /*
                     * For player slots from 30 up, the stage 0x26 substitution tests primary
                     * class 0x9C and the flags of the unit indexed by group_id.
                     */
                    if (D_8018F481 == 0x26 && g_scenario_character_records[member_index].primary_class_id == 0x9C &&
                        !(g_map_unit_ptrs[group_id]->flags & 0x01000000)) {
                        entries[entry_index].record_or_fallback = D_801E8564;
                    } else {
                        entries[entry_index].record_or_fallback = (CharacterRecord *)((u32)member_index * (u32)(sizeof(CharacterRecord)) + (u32)record_data);
                    }
                    source_id = ((const u8 *)g_squad_records)[group_offset] | 0x80;
                    entries[entry_index].record_kind = 2;
                }
            } else {
                if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                    continue;
                }
                /*
                 * The first nonplayer entry adds a separator only when preceded by other
                 * input. Starting with a nonplayer consumes this one opportunity without
                 * inserting a row.
                 */
                if (list_index == 0) {
                    separator_state |= 1;
                } else if (!(separator_state & 1)) {
                    WRITE_SEPARATOR(&entries[entry_index], 0xFF)
                    entry_index++;
                    separator_state |= 1;
                }
                /*
                 * Here the substitute name depends on squad 30 and unit 30, with no class
                 * test.
                 */
                if (((D_8018F481 == 0x26) & (group_id == 30)) &&
                    !(g_map_unit_ptrs[30]->flags & 0x01000000)) {
                    entries[entry_index].record_or_fallback = D_801E8564;
                } else {
                    entries[entry_index].record_or_fallback = (CharacterRecord *)((u32)member_index * (u32)(sizeof(CharacterRecord)) + (u32)record_data);
                }
                source_id = ((const u8 *)g_squad_records)[group_offset] & 0x7F;
                entries[entry_index].record_kind = 0;
            }
            break;
        }

        unit = units[unit_index];
        /*
         * Within flag 0x40, role 2 becomes 3 to retain the scenario pool and add the follower
         * mark. Other rows get the mark only when the lead appears in the input.
         */
        if (unit->flags & 0x40) {
            if (entries[entry_index].record_kind == 2) {
                entries[entry_index].record_kind = 3;
            } else {
                s32 related_index = func_0012E968(unit);
                s8 search_index;

                /*
                 * Compare full input words to the first squad byte of the 11 byte legion. The
                 * legion lookup must succeed before indexing D_801969BA.
                 */
                for (search_index = 0; LIST_VALUE(ordered_units, search_index) >= 0; search_index++) {
                    if (LIST_VALUE(ordered_units, search_index) == D_801969BA[related_index][0]) {
                        break;
                    }
                }
                if (LIST_VALUE(ordered_units, search_index) >= 0) {
                    entries[entry_index].record_kind = 1;
                } else {
                    entries[entry_index].record_kind = 0;
                }
            }
            /*
             * The anchor test is nested inside 0x40. By this point the earlier role 2 has
             * already become 3, so the equality test below sees the updated value.
             */
            if (units[unit_index]->flags & 0x80) {
                if (entries[entry_index].record_kind == 2) {
                    entries[entry_index].record_kind = 0x82;
                } else {
                    entries[entry_index].record_kind = 0x80;
                }
            }
        }

        entries[entry_index].source_id = source_id;
        record_data = units[unit_index];
        priority_unit = record_data;
        for (pinned_slot = 0; pinned_slot < 8; pinned_slot++) {
            if (D_801F1039[pinned_slot] == RECORD_GROUP(record_data)) {
                break;
            }
        }
        if (pinned_slot != 8) {
            /*
             * This branch writes status 3 to the earlier unit array at the compact output
             * index. It leaves the current compact priority untouched.
             */
            ENTRY_BYTE(previous_entries[entry_index], 2) = 3;
        } else if (priority_unit->flags & 0x20000) {
            entries[entry_index].priority = 2;
        } else if (priority_unit->flags & 0x2002) {
            entries[entry_index].priority = 1;
        } else {
            entries[entry_index].priority = 0;
        }
        entries[entry_index].trailing = 0;
    }

    /*
     * An extra site always gets a separator of its own, followed by a record with trailing
     * set to 1. This tag distinguishes the site from unit number zero.
     */
    if (extra_record != 0) {
        u8 empty_priority = 0xFF;
        CompactSelectionEntry *entry;

        s8 separator_index = entry_index;

        entries[separator_index].source_id = 0xFE;
        entries[separator_index].record_or_fallback = 0;
        entries[separator_index].priority = empty_priority;
        entries[separator_index].record_kind = 0;
        entries[separator_index].trailing = 0;
        entry_index++;
        /* KMC uses the signed record offset as the first address-add operand. */
        entry = (CompactSelectionEntry *)((u32)((s32)(entry_index++) * (s32)sizeof(*entries)) + (u32)entries);
        entry->record_or_fallback = extra_record;
        entry->source_id = 0;
        entry->priority = empty_priority;
        entry->record_kind = 0;
        entry->trailing = 1;
    }
    return entry_index;
}

/* === Sorting and regrouping === */
/* Stable insertion sort by the squad order byte. Equal keys retain unit scan order. */
static void func_00159A90(SortRec *list, s16 n) {
    s16 i;
    s16 j;
    SortRec tmp;
    u8 key;
    for (i = 1; i < n; i++) {
        key = list[i].key;
        tmp = list[i];
        for (j = i - 1; j >= 0 && key < list[j].key; j--) {
            list[j + 1] = list[j];
        }
        list[j + 1] = tmp;
    }
}

/* Sort follower or occupant row indices in ascending order within one slice. */
static void func_00159BAC(u8 *a, s16 n) {
    s16 i;
    s16 j;
    u8 t;
    for (i = 1; i < n; i++) {
        t = a[i];
        for (j = i - 1; j >= 0 && a[j] > t; j--) {
            a[j + 1] = a[j];
        }
        a[j + 1] = t;
    }
}

/* Stable insertion sort of one side by the legion order byte. */
static void func_00159C4C(LegionListEntry *a, s16 n) {
    s16 i;
    s16 j;
    LegionListEntry t;
    u8 k;
    for (i = 1; i < n; i++) {
        k = a[i].sort_key;
        t = a[i];
        for (j = i - 1; j >= 0 && a[j].sort_key > k; j--) {
            a[j + 1] = a[j];
        }
        a[j + 1] = t;
    }
}

/*
 * Walk the sorted unit rows, emitting each lead with its followers and copying independent
 * units in place relative to other leads. Rewrite each legion member index to the new row
 * number before replacing items.
 */
static void func_00159D54(LegionListEntry *sets, s32 nsets, LegionListItem *items, s32 n) {
    LegionListItem *tmp;
    s32 *used;
    u8 out;
    u8 i;
    u8 j;
    u8 k;
    tmp = resource_alloc(n * sizeof(LegionListItem));
    used = resource_alloc(nsets * 4);
    bzero(used, nsets * 4);
    out = 0;
    for (i = 0; i < n; i++) {
        /* Defer follower rows to the lead even if their own army order puts them earlier. */
        if (items[i].flags & 1) {
            continue;
        }
        if (items[i].flags & 0x80) {
            for (j = 0; j < nsets; j++) {
                if (used[j] == 0 && sets[j].members[0] == i) {
                    break;
                }
            }
            /*
             * A lead must match exactly one unused set. The diagnostic does not prevent the
             * following access through j when the search fails.
             */
            if (j >= nsets) {
                func_00023940(D_80214D84);
            }
            used[j] = 1;
            for (k = 0; k < sets[j].count; k++) {
                /*
                 * Accept either role bit and update the index only after reading the old row.
                 */
                if (items[sets[j].members[k]].flags & 0x81) {
                    tmp[out] = items[sets[j].members[k]];
                    sets[j].members[k] = out++;
                } else {
                    func_00023940(D_80214D9C);
                }
            }
        } else {
            tmp[out++] = items[i];
        }
    }
    memcpy_00023884(items, tmp, out * sizeof(LegionListItem));
    resource_free(used);
    resource_free(tmp);
}

/* === Site display rows and clipping === */
/* Keep the quarter pixel coordinate only if its signed low halfword is nonnegative. */
static __inline__ u32 footer_nonnegative_quarters(u32 quarters)
{
    return quarters & (u32)((s32)~(s16)quarters >> 31);
}

/* Pack a clipped y coordinate into the rectangle command word. */
static __inline__ u32 draw_upper_y_word(s32 y)
{
    s16 quarters = (u32)y * 4;
    if (quarters < 0) {
        quarters = 0;
    }
    return ((u32)quarters & 0xFFC) | 0xE4000000;
}

/* Complete image upload following the fatigue palette. */
static __inline__ void emit_fatigue_image_tail(const u8 *image)
{
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x071FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480800, 0x18060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
}

/*
 * Build the visible site rows and return the matched occupant count of the selected line.
 * GroupOut151.count overlaps field04 in the source view.
 */
static __inline__ u8 build_mode_one_rows(SelectionDisplayRow *rows,
        u8 first_source, u8 row_count, u8 selected_row)
{
    u8 selected_status = 0;
    u8 source_index = first_source;
    u8 current_row = 0;
    if (row_count != 0) {
        do {
            u32 row_number;
            u32 source_number;
            u32 source_offset;
            u32 output_offset;
            SelectionDisplayRow *source_rows;
            SelectionDisplayRow *output;
            void *record;
            u8 *status_address;
            row_number = current_row;
            /* KMC barrier: capture state and source ordinal before forming row addresses. */
            do {
                source_rows = (SelectionDisplayRow *)((u8 *)D_80213778 + 0x358);
                source_number = source_index;
            } while (0);
            /* KMC barrier: keep source and output stride multiplies together. */
            do {
                source_offset = source_number * sizeof(SelectionDisplayRow);
                output_offset = row_number * sizeof(SelectionDisplayRow);
            } while (0);
            record = ((SelectionDisplayRow *)(source_offset + (u8 *)source_rows))->record;
            /* Integer addition keeps the offset first in the target address instruction. */
            output = (SelectionDisplayRow *)(output_offset + (u32)rows);
            /* KMC barrier: preserve store ordering for source_index and field04. */
            do {
                /*
                 * Increment before storing so the display number is one based. The lookup
                 * later subtracts one.
                 */
                source_index += 1;
                output->field04 = 0;
                output->source_index = source_index;
            } while (0);
            output->field06 = 0xFF;
            output->flags = 0;
            /* KMC barrier: separate status_address base load from preceding row writes. */
            do {
                status_address = (u8 *)D_80213778;
                status_address += source_offset;
            } while (0);
            output->record = record;
            /*
             * The high bit in flags marks an occupied site. The high bit in source_index tags
             * every site row.
             */
            if (((SelectionDisplayRow *)(status_address + 0x358))->field04 != 0) {
                output->flags = 0x80;
            }
            output->source_index |= 0x80;
            if (row_number == selected_row) {
                status_address = (u8 *)D_80213778;
                status_address += source_offset;
                selected_status = ((SelectionDisplayRow *)(status_address + 0x358))->field04;
            }
            current_row++;
        } while (current_row < row_count);
    }
    return selected_status;
}

/* Emit the full highlight texture, clipped rectangle and original restore. */
static __inline__ void draw_full_highlight_at_row(s32 left_x, s32 row_y,
        s32 style, u32 pipe_sync, u32 lookup_mode,
        u32 load_tile_flags, u32 image_header, s32 site_operation)
{
    s16 signed_left_quarters;
    s32 texture_s;
    s32 bottom_y;
    s32 clipped_texture_s;
    u32 rect_first;
    u32 rect_second;

    COMBAT_DRAW_PAIR(lookup_mode, 0x8000);
    COMBAT_DRAW_PAIR(image_header, (u32)D_80213680);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_802136A0);
    COMBAT_DRAW_PAIR(0xF5500000, load_tile_flags);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0706B2AB);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xF5480600, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    {
        u32 clipped_right;
        u32 clipped_bottom;
        {
            s16 right_quarters = (u32)(left_x + 9) << 2;
            if (right_quarters < 0) {
                right_quarters = 0;
            }
            clipped_right = (right_quarters & 0xFFC) << 12;
        }
        bottom_y = row_y + (site_operation ? 9 : 12);
        clipped_bottom = draw_upper_y_word(bottom_y);
        rect_first = clipped_right | clipped_bottom;
    }
    {
        u32 packed_left;
        s32 top_y;
        s16 clipped_left_quarters;
        s16 clipped_top_quarters;
        signed_left_quarters = left_x * 4;
        clipped_left_quarters = signed_left_quarters;
        if (clipped_left_quarters < 0) {
            clipped_left_quarters = 0;
        }
        packed_left = ((u32)clipped_left_quarters & 0xFFC) << 12;
        top_y = row_y + (site_operation ? 0 : 3);
        clipped_top_quarters = (u32)top_y * 4;
        if (clipped_top_quarters < 0) {
            clipped_top_quarters = 0;
        }
        rect_second = packed_left | ((u32)clipped_top_quarters & 0xFFC);
    }
    COMBAT_DRAW_PAIR(rect_first, rect_second);
    {
        CombatDrawCommand *rdp_half = g_display_list_cursor++;
        rdp_half->first = 0xE1000000;
        /* Each admitted style selects a nine-texel S offset with five fractional bits. */
        texture_s = (s32)(s16)((style - 1) * 0x120);
        if (signed_left_quarters < 0) {
            clipped_texture_s = signed_left_quarters * 8;
            if (clipped_texture_s > 0) {
                clipped_texture_s = 0;
            }
            rdp_half->second = (u32)(texture_s - clipped_texture_s) << 16;
        } else {
            rdp_half->second = (u32)texture_s << 16;
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(lookup_mode, 0x8000);
}

/* Draw the army selection panel for the current page. */
/* Read the signed fade halfword for this slot from the panel array at +0x18. */
static inline s16 panel_slot_fade(Panel *panel, s32 slot)
{
    return *(s16 *)((u8 *)panel + slot * sizeof(s16) + 0x18);
}

/* === Main selection panel === */
/*
 * Draw up to six rows from the active window, spaced 16 pixels apart. Publish the selected
 * occupant count for the next update. The right column switches between status and fatigue
 * outside deployment.
 */
void stage_map_draw_unit_and_site_selection(Panel *panel, s32 slot)
{
    SelectionDrawWork draw_work;
    s8 site_texture_index;
    u8 site_texture_kind;
    s8 detail_texture_index;
    u8 detail_texture_kind;
    Panel *draw_panel;
    s32 panel_slot;
    s32 saved_panel_y;
    u8 header_arrow_flags;
    u8 panel_mode;
    u8 display_row_count;
    SelectionPage *selected_page;
    s32 saved_label_base_y;
    s32 highlight_load_tile_flags;
    SelectionPage *page_ptr;
    float fatigue_fraction;
    s16 footer_left_x_quarters;
    s16 mode_two_first_row;
    s32 bg_left_quarters;
    s16 fill_left_quarters;
    s16 preview_first_index;
    s32 preview_mode_index;
    s32 status_icon_x;
    s32 mode_three_row_index;
    s32 mode_two_first_index;
    s32 mode_two_row_bias;
    u8 *header_icon_data;
    s32 frame_panel_left;
    s32 units_source_index;
    s32 fatigue_fill_height;
    s32 digit_row_y;
    s32 digit_bottom_y;
    s32 status_label_flags;
    s32 frame_bottom;
    s32 header_arrow_bottom_y;
    s32 panel_left_x;
    s32 highlight_index;
    s32 row_draw_x;
    u32 label_pipe_sync;
    u32 label_other_mode;
    MapUnit *fatigue_unit;
    s32 panel_left_anchor;
    s32 first_full_style;
    s32 site_marker_style;
    s32 marker_row_index;
    s32 tens_source_index;
    s32 bg_left_texture_s;
    s32 footer_right_x;
    s32 footer_bottom_y;
    s32 footer_signed_texture_s;
    s32 fill_left_texture_s;
    s32 status_underline_x;
    s32 status_icon_y;
    s32 status_underline_y;
    s32 clamped_row_count;
    s32 status_underline_right;
    s32 status_underline_bottom;
    s32 detail_flag_style;
    s32 status_label_variant;
    s32 member_index_origin;
    s32 draw_y;
    u8 row_selected;
    s32 digit_selected;
    s32 display_row_index;
    s32 fatigue_tile_y;
    s32 status_icon_variant;
    s32 fill_s_word;
    s32 site_flag_style;
    s8 status_panel_mode;
    s8 footer_panel_mode;
    u16 site_record_flags;
    u16 detail_record_flags;
    u8 *plain_label_palette;
    u8 row_icon_index;
    u8 plain_source_index;
    u8 preview_source_tag;
    u8 mode_one_first_source;
    u8 selected_row;
    u8 mode_one_selected_status;
    u8 row_status;

    s32 initial_fade;

    draw_panel = panel;
    panel_slot = slot;
    header_arrow_flags = 0;
    {
    /*
     * Copy per page label settings, ten digit tiles and four status tiles into the draw
     * workspace.
     */
    draw_work.label_x_offsets = D_80214DB4;
    draw_work.label_widths = D_80214DC4;
    draw_work.label_styles = D_80214DD4;
    draw_work.digit_tiles = D_80214DE4;
    draw_work.row_icon_tiles = D_80214E0C;

    if (panel_slot_fade(draw_panel, panel_slot) != 0) {
        panel_mode = D_80213778->mode;
        page_ptr = &D_80213778->pages[panel_mode];
        selected_page = page_ptr;
        row_selected = 0;
        /*
         * last_drawn_row is the inclusive list limit. The local array holds only six entries.
         */
        clamped_row_count = page_ptr->last_drawn_row + 1;
        if (clamped_row_count >= 7) {
            clamped_row_count = 6;
        }
        display_row_count = (u8) clamped_row_count;
        switch (panel_mode) {
        case 0:
            row_status = stage_map_build_first_pool_display_rows(draw_work.rows, selected_page->indices.bytes.first_index, display_row_count);
            D_80214E74 = row_status;
            break;
        case 1:
            mode_one_first_source = selected_page->indices.bytes.first_index;
            selected_row = selected_page->indices.bytes.selected_index - mode_one_first_source;
            mode_one_selected_status = build_mode_one_rows(draw_work.rows, mode_one_first_source, display_row_count, selected_row);
            /* Only the site builder supplies a nonzero count to drive the side panel. */
            D_80214E74 = mode_one_selected_status;
            break;
        case 2:
            mode_two_first_index = selected_page->indices.words.first_index;
            row_status = stage_map_build_second_pool_display_rows(draw_work.rows, (u8)mode_two_first_index, display_row_count, (u8)(selected_page->indices.bytes.selected_index - mode_two_first_index));
            D_80214E74 = row_status;
            break;
        case 3:
            row_status = stage_map_build_ordered_display_rows(draw_work.rows, selected_page->indices.bytes.first_index, display_row_count);
            D_80214E74 = row_status;
            break;
        }
        /* Hide page arrows while the side panel has focus or only one page is available. */
        if (SELECTION_MENU->focus != 1) {
            header_arrow_flags = 0x80;
        } else if (D_80213778->pad00[0x5C] == D_80213778->pad00[0x5D]) {
            header_arrow_flags |= 0x80;
        }
        {
            panel_left_x = draw_panel->field2C;
            saved_panel_y = draw_panel->field30;
            {
                CombatDrawCommand *_g = g_display_list_cursor;
                _g->first = 0xE7000000;
                _g->second = 0;
                initial_fade = panel_slot_fade(draw_panel, panel_slot);
                g_display_list_cursor = _g + 1;
            }
            display_row_index = 0;
            func_000523b4(initial_fade);
            func_000E4BE0(0x02093576U, 2, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            panel_left_anchor = panel_left_x - 0xC;
            draw_y = saved_panel_y + 0xB;
            row_draw_x = panel_left_x + 0x86;
            while (display_row_index < (s32)display_row_count) {
                /*
                 * Skip status backgrounds for suppressed rows, the fatigue view and
                 * deployment state 0x0C.
                 */
                if ((draw_work.rows[display_row_index].field06 != 0xFF) && (func_0005c110(0x23) == 0) && (D_801F0DE0 != 0xC)) {
                    func_0004cb6c(row_draw_x, draw_y, row_draw_x + 0xF, draw_y + 0xF, 0, 0, 0);
                }
                draw_y += 0x10;
                display_row_index += 1;
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
            stage_map_load_icon_texture(D_80213858, D_802137D0, 0x10, 0x10, 2);
            draw_y = saved_panel_y + 0xB;
        }
        {
        u8 *marker_row_address;
        s16 marker_count = display_row_count;
        row_draw_x = panel_left_anchor + 0x30;
        display_row_index = 0;
        while (display_row_index < marker_count) {
            /*
             * Look one row ahead in the source list, even below the visible window. Another
             * follower continues the line with 0x56. The last follower gets 0x57.
             */
            if (draw_work.rows[display_row_index].flags & 1) {
                switch (panel_mode) {
                case 0: {
                    s32 next_marker_row;
                    marker_row_index = (s16) selected_page->indices.words.first_index + display_row_index;
                    if (marker_row_index == selected_page->last_drawn_row) {
                        row_selected = 1;
                        break;
                    }
                    next_marker_row = marker_row_index + 1;
                    marker_row_address = (u8 *)D_80213778;
                    marker_row_address += next_marker_row * (s32)sizeof(SelectionUnitRow);
read_marker_flag:
                    if (((SelectionUnitRow *)(marker_row_address + 0x60))->flags & 1) {
                        row_selected = 0;
                        marker_row_index = 0;
                        break;
                    } else {
                        row_selected = 1;
                        marker_row_index = 0;
                        break;
                    }
                }
                case 2:
                    mode_two_first_row = (s16) selected_page->indices.words.first_index;
                    row_selected = 1;
                    if ((mode_two_first_row + display_row_index) != selected_page->last_drawn_row) {
                        marker_row_address = (u8 *)D_80213778;
                        /*
                         * For page 2, add the first pool count at +0x5F7 to the window
                         * origin.
                         */
                        mode_two_row_bias = ((SelectionState *)marker_row_address)->pad5F6[1];
                        marker_row_address += (mode_two_row_bias + mode_two_first_row + display_row_index + 1) * (s32)sizeof(SelectionUnitRow);
                        goto read_marker_flag;
                    }
                    break;
                case 3: {
                    s32 next_marker_row;
                    u8 *mode_three_row_address;

                    mode_three_row_index = (s16) selected_page->indices.words.first_index + display_row_index;
                    if (mode_three_row_index != selected_page->last_drawn_row) {
                        next_marker_row = mode_three_row_index + 1;
                        row_selected = 0;
                        mode_three_row_address = (u8 *)D_80213778;
                        mode_three_row_address += next_marker_row * (s32)sizeof(SelectionModeThreeRow);
                        if (((SelectionModeThreeRow *)(mode_three_row_address + 0x3D8))->marker_flags & 1) {
                            break;
                        }
                    }
                    row_selected = 1;
                    break;
                }
                }
                if (row_selected != 0) {
                    stage_map_draw_icon(row_draw_x, draw_y, 0x57);
                } else {
                    stage_map_draw_icon(row_draw_x, draw_y, 0x56);
                }
            }
            display_row_index += 1;
            draw_y += 0x10;
            marker_count = display_row_count;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE2001E01, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        }
        /* Keep a muted highlight on the main row while the occupant list has focus. */
        if (SELECTION_MENU->focus == 1) {
            COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x50505090);
        }
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            s32 row_y_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * 0x10 + 0xB;
            draw_y = saved_panel_y + row_y_offset;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            CombatDrawCommand *_g = g_display_list_cursor++;
            u32 upper_x = (((panel_left_anchor + 0xA7) * 4) & 0xFFF) << 0xC;
            u32 upper_y = (((draw_y + 0x10) * 4) & 0xFFF) | 0xE4000000;
            _g->first = (s32) (upper_x | upper_y);
            _g->second = (s32) (((((panel_left_anchor + 0xF) * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
        }
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
        COMBAT_DRAW_PAIR(0xE2001E01, 1);
        func_000523b4((s32) panel_slot_fade(draw_panel, panel_slot));
        {
        s32 label_left = panel_left_anchor;
        saved_label_base_y = saved_panel_y;
        if (SELECTION_MENU->focus == 1) {
            /*
             * Byte 5 is the display source. Skip separators and use C6 for tagged focus text
             * or C7 otherwise.
             */
            u8 *source_bytes = (u8 *)&draw_work.rows + 5;
            s32 row_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * (s32)sizeof(SelectionDisplayRow);
            u8 source_index = source_bytes[row_offset];
            if (source_index != 0xFE) {
                if (source_index & 0x80) {
                    func_0004fe04((u8 *)D_80214E1C);
                } else {
                    func_0004fe04((u8 *)D_80214E24);
                }
                {
                u8 *flag_bytes = (u8 *)&draw_work.rows + 7;
                s32 row_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * (s32)sizeof(SelectionDisplayRow);
                /* Indent follower names ten pixels to leave room for the connecting mark. */
                if (flag_bytes[row_offset] & 1) {
                    row_draw_x = label_left + 0x38;
                } else {
                    row_draw_x = label_left + 0x2E;
                }
                }
                {
                    s32 selected_index = selected_page->indices.words.selected_index;
                    s32 first_index = (s16)selected_page->indices.words.first_index;
                    s32 label_base_y = saved_label_base_y;
                    s32 row_index = selected_index - first_index;
                    void *label_record = draw_work.rows[row_index].record;
                    s32 row_y_offset = row_index * 16 + 11;
                    s32 label_y = label_base_y + row_y_offset;

                    func_0004ef34(label_record, row_draw_x, label_y + 1);
                }
            }
        }
        {
        s16 plain_label_rows;
        display_row_index = 0;
        func_0004fe04((u8 *)D_80214E2C);
        draw_y = saved_label_base_y + 0xC;
        plain_label_rows = display_row_count;
        while (display_row_index < plain_label_rows) {
            SelectionDisplayRow *plain_row = &draw_work.rows[display_row_index];
            /*
             * The ordinary pass uses C0 or C1 and includes the main selection when focus
             * moves to occupants.
             */
            if (((selected_page->indices.words.selected_index - (s16) selected_page->indices.words.first_index) != display_row_index) || (SELECTION_MENU->focus != 1)) {
                plain_source_index = ((const volatile SelectionDisplayRow *)plain_row)->source_index;
                if (plain_source_index != 0xFE) {
                    plain_label_palette = (u8 *)D_80214E34;
                    if (plain_source_index & 0x80) {
                        plain_label_palette = (u8 *)D_80214E2C;
                    }
                    func_0004fe04(plain_label_palette);
                    row_draw_x = label_left + 0x38;
                    if (!(((const volatile SelectionDisplayRow *)plain_row)->flags & 1)) {
                        row_draw_x = label_left + 0x2E;
                    }
                    func_0004ef34(plain_row->record, row_draw_x, draw_y);
                }
            }
            draw_y += 0x10;
            plain_label_rows = display_row_count;
            display_row_index += 1;
        }
        }
        }
        func_0004fe04((u8 *)D_80214E2C);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        func_000E4BE0(0x02093576U, 2, 6);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (SELECTION_MENU->focus == 1) {
            if (draw_work.rows[selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index].source_index & 0x80) {
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80213784);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            } else {
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80213794);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            COMBAT_DRAW_PAIR(0xF5400A00, 0x01180200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x01140020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        {
        u32 highlight_image_header = 0xFD100000;
        s16 label_rows = display_row_count;
        display_row_index = 0;
        while (display_row_index < label_rows) {
            s32 highlight_source_index;
            s32 highlight_source_tag;
            s32 label_detail_y_offset = display_row_index * 0x10 + 0xC;
            s32 label_row_y_offset = display_row_index * 0x10 + 0xB;

            label_pipe_sync = 0xE7000000;
            label_other_mode = 0xE3001001;
            highlight_load_tile_flags = 0x07080200;
            /* Occupy one loop-invariant hoist slot before 0xF3000000 so KMC keeps lui 0xf300 inline. */
            member_index_origin = 0x8000;
            highlight_source_index = draw_work.rows[display_row_index].source_index;
            highlight_source_tag = highlight_source_index & 0xFF;
            /*
             * Display source 0xFF is the extra site on page 3. A negative owner index draws
             * the fallback image here.
             */
            if (highlight_source_tag == 0xFF) {
                s32 label_y;
                stage_site_get_owner_faction(D_801F0BAA, &site_texture_index, &site_texture_kind);
                row_draw_x = panel_left_anchor + 0x19;
                label_y = label_row_y_offset;
                draw_y = saved_panel_y + label_y;
                if (site_texture_index < 0) {
                    func_000E4BE0(0x02093576U, 2, 8);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x28, draw_y + 0xF, 0, 0, 0);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                } else {
                    row_draw_x = panel_left_anchor + 0x18;
                    draw_y += 2;
                    COMBAT_DRAW_PAIR(label_other_mode, 0);
                    COMBAT_DRAW_PAIR(highlight_image_header, (u32)D_801F0B58[site_texture_index]);
                    COMBAT_DRAW_PAIR(0xF5100000, highlight_load_tile_flags);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0710319A);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    COMBAT_DRAW_PAIR(0xF5100A00, 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x4C030);
                    stage_map_draw_icon(row_draw_x, draw_y, 0x6B);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    COMBAT_DRAW_PAIR(label_other_mode, (u32)member_index_origin);
                }
                /*
                 * Use D_801F0BAB for the site flags. Mask 0x100 takes precedence over 0x200
                 * for the marker.
                 */
                site_record_flags = g_stage_site_records[D_801F0BAB].flags;
                site_flag_style = 0;
                if (site_record_flags & 0x100) {
                    site_flag_style = 1;
                } else if (site_record_flags & 0x200) {
                    site_flag_style = 2;
                }
                first_full_style = site_flag_style & 0xFF;
                if (first_full_style != 0) {
                    draw_full_highlight_at_row(row_draw_x - 9, draw_y, first_full_style,
                        label_pipe_sync, label_other_mode,
                        highlight_load_tile_flags, highlight_image_header, 0);
                }
            } else {
                /*
                 * Untagged squad rows and tagged rows using scenario records share icon 24.
                 */
                if (!(highlight_source_index & 0x80)) {
                    stage_map_draw_icon_24(panel_left_anchor + 0x19, saved_panel_y + label_detail_y_offset);
                } else if (draw_work.rows[display_row_index].field04 & 1) {
                    stage_map_draw_icon_24(panel_left_anchor + 0x19, saved_panel_y + label_detail_y_offset);
                } else if (highlight_source_tag != 0xFE) {
                    /* Keep mode_one in  across the else-branch compare without triggering loop hoisting
                     * or combine zero_extend folding on panel_mode. */
                    s32 pm = panel_mode;
                    s32 mode_one = 1;
                    if (pm == mode_one) {
                        s32 highlight_member_index = highlight_source_tag & 0x7F;
                        s32 base_y = saved_panel_y;
                        s32 row_y = label_detail_y_offset;
                        u16 location_lookup_index;

                        draw_y = base_y + row_y + 1;
                        /*
                         * Undo the display numbering to look up the site by ordinal. This
                         * path draws an owner icon only for a nonnegative index.
                         */
                        highlight_index = (s8)highlight_member_index - 1;
                        location_lookup_index = (u16)(highlight_member_index - 1);
                        stage_site_get_owner_faction(location_lookup_index, &detail_texture_index, &detail_texture_kind);
                        mode_one = 0;
                        detail_flag_style = 0;
                        row_draw_x = panel_left_anchor + 0x18;
                        if (detail_texture_index >= 0) {
                            COMBAT_DRAW_PAIR(label_other_mode, 0);
                            COMBAT_DRAW_PAIR(highlight_image_header, (u32)D_801F0B58[detail_texture_index]);
                            COMBAT_DRAW_PAIR(0xF5100000, highlight_load_tile_flags);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF3000000, 0x0710319A);
                            COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                            COMBAT_DRAW_PAIR(0xF5100A00, 0x00080200);
                            COMBAT_DRAW_PAIR(0xF2000000, 0x4C030);
                            stage_map_draw_icon(row_draw_x, draw_y, 0x6B);
                            COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                            COMBAT_DRAW_PAIR(label_other_mode, (u32)member_index_origin);
                        }
                        detail_record_flags = g_stage_site_records[(u8)highlight_index].flags;
                        if (detail_record_flags & 0x100) {
                            detail_flag_style = 1;
                        } else if (detail_record_flags & 0x200) {
                            detail_flag_style = 2;
                        }
                        site_marker_style = detail_flag_style & 0xFF;
                        row_draw_x -= 9;
                        if (site_marker_style != 0) {
                            draw_y += 3;
                            draw_full_highlight_at_row(row_draw_x, draw_y, site_marker_style,
                                label_pipe_sync, label_other_mode,
                                highlight_load_tile_flags, highlight_image_header, 1);
                        }
                    } else {
                        stage_map_load_palette_16((u32)D_8021378C);
                        if (((selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) != display_row_index) ||
                            (SELECTION_MENU->focus != mode_one)) {
                            digit_selected = 0;
                        } else {
                            digit_selected = 1;
                        }
                        row_draw_x = panel_left_anchor + 25;
                        /*
                         * Strip bit 7 before splitting the squad number. Suppress the tens
                         * tile when it is zero.
                         */
                        tens_source_index = draw_work.rows[display_row_index].source_index & ~0x80;
                        digit_row_y = saved_panel_y;
                        digit_row_y += label_row_y_offset;
                        highlight_index = tens_source_index / 10;
                        draw_y = digit_row_y + 4;
                        if (highlight_index != 0) {
                            func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x1F, digit_row_y + 0xC, draw_work.digit_tiles.value[highlight_index], 0, digit_selected);
                        }
                        units_source_index = draw_work.rows[display_row_index].source_index & ~0x80;
                        digit_bottom_y = digit_row_y + 0xC;
                        highlight_index = units_source_index / 10;
                        highlight_index = units_source_index - highlight_index * 10;
                        func_0004cb6c(panel_left_anchor + 0x20, draw_y, panel_left_anchor + 0x26, digit_bottom_y, draw_work.digit_tiles.value[highlight_index], 0, digit_selected);
                        func_0004cb6c(panel_left_anchor + 0x28, draw_y, panel_left_anchor + 0x2A, digit_bottom_y, 0x46, 0, digit_selected);
                        COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    }
                }
            }
            display_row_index += 1;
            label_rows = display_row_count;
        }
        }
        func_000e495c(8);
        D_8018F480 = 0;
        if (func_0005c110(0x23) == 0) {
            func_000E4BE0(0x0218E9B4U, 0x1B, 0);
        }
        row_draw_x = panel_left_anchor + 0x95;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
        u8 *record_member_base = g_squad_records[0].members;
        display_row_index = 0;
        draw_y = saved_panel_y + 0xE;
        while (display_row_index < (s32)display_row_count) {
                /*
                 * A status of 0xFF suppresses both versions of the right column. All rows
                 * skip it in state 12.
                 */
                row_icon_index = draw_work.rows[display_row_index].field06;
                if (row_icon_index != 0xFF) {
                    s32 squad_index = 0xC;

                    if (D_801F0DE0 != squad_index) {
                        if ((func_0005c110(0x23) != 0) && (D_801F0DE0 != squad_index)) {
                            u32 y_sign;
                            u32 y_quarters;
                            s32 group_slot;
                            union {
                                s32 axis;
                                u32 upper_word;
                                CombatDrawCommand *next;
                            } rectangle;
                            u32 background_left_clip;
                            u32 background_lower_word;
                            u32 tile_v;
                            u32 fill_left_clip;

                            /*
                             * Stage flag 0x23 selects a fatigue scan for this visible line.
                             * Here digit_selected accumulates the largest eligible fatigue.
                             */
                            squad_index = stage_map_resolve_selection_line((s8)D_80213778->mode, display_row_index, D_80213778->pages,
                                &D_80213778->list.bytes[0x0], &D_80213778->list.bytes[0x258], &D_80213778->list.bytes[0x2F8]);
                            fatigue_unit = g_map_unit_ptrs[squad_index];
                            /*
                             * An anchor visits all five legion slots. Starting at four gives
                             * a single pass over the resolved squad for other units.
                             */
                            group_slot = ((fatigue_unit->flags & 0x80) == 0) * 4;
                            digit_selected = 0;
                            if (group_slot < 5) {
                                for (; group_slot < 5; ++group_slot) {
                                    u8 *member;
                                    s32 member_slot;
                                    u8 use_other_pool;
                                    s32 group_index_or_source;

                                    if (fatigue_unit->flags & 0x80) {
                                        u8 *group_members;

                                        group_index_or_source = func_0012E968(fatigue_unit);

                                        /*
                                         * The test compares against 255, while func_0012E968
                                         * returns signed negative one on failure. An anchor
                                         * needs a valid legion before this access.
                                         */
                                        if (group_index_or_source == 0xFF) {
                                            continue;
                                        }
                                        group_members = D_801969BA[group_index_or_source];
                                        squad_index = group_members[group_slot];
                                        if (squad_index == 0xFF) {
                                            continue;
                                        }
                                    }
                                    {
                                        /* Keep the 25-byte record stride staged before the row source read.
                                         * KMC moves that read earlier for a single sizeof(record) multiply. */
                                        s32 record_byte_offset = squad_index * 2;
                                        record_byte_offset += squad_index;
                                        record_byte_offset *= 8;
                                        record_byte_offset += squad_index;
                                        group_index_or_source = draw_work.rows[display_row_index].source_index;
                                        use_other_pool = group_index_or_source & 0x80;
                                        member = (u8 *)((u32)record_byte_offset + (u32)record_member_base);
                                    }
                                    for (member_slot = 0; member_slot < 5; ++member_slot) {
                                        u8 member_id = member[member_slot];
                                        u32 fatigue;

                                        /*
                                         * A tagged number without the pool override uses
                                         * player records. Both pools exclude empty slots, IDs
                                         * from 100 up, zero HP and petrified members.
                                         */
                                        if (use_other_pool && !(draw_work.rows[display_row_index].field04 & 1)) {
                                            u32 member_index = (u8)member_id;
                                            if ((member_index == 0) | (member_index >= 100)) {
                                                continue;
                                            }
                                            if (g_player_character_records[member_index].record.hp == 0 ||
                                                (g_player_character_records[member_index].record.status_flags & 4)) {
                                                continue;
                                            }
                                            fatigue = g_player_character_records[member_index].record.fatigue;
                                            if ((u32)digit_selected < fatigue) {
                                                digit_selected = fatigue;
                                            }
                                        } else {
                                            u32 member_index = (u8)member_id;
                                            if ((member_index == 0) | (member_index >= 100)) {
                                                continue;
                                            }
                                            if (g_scenario_character_records[member_index].hp == 0 ||
                                                (g_scenario_character_records[member_index].status_flags & 4)) {
                                                continue;
                                            }
                                            fatigue = g_scenario_character_records[member_index].fatigue;
                                            if ((u32)digit_selected < fatigue) {
                                                digit_selected = fatigue;
                                            }
                                        }
                                    }
                                }
                            }
                            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801EC740);
                            COMBAT_DRAW_PAIR(0xE8000000, 0);
                            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            /*
                             * The selected row uses a separate fatigue image, with the same
                             * palette and threshold.
                             */
                            if ((selected_page->indices.words.selected_index - (s16) selected_page->indices.words.first_index) == display_row_index) {
                                emit_fatigue_image_tail(D_801ECB60);
                            } else {
                                emit_fatigue_image_tail(D_801EC760);
                            }
                            /*
                             * At 70 fatigue the gauge uses the second texture row. This
                             * calculation does not alter fatigue.
                             */
                            fatigue_fraction = (float)(s32)digit_selected / 100.0f;
                            fatigue_tile_y = 0;
                            if (fatigue_fraction >= 0.7f) {
                                fatigue_tile_y = 0x10;
                            }
                            {
                                CombatDrawCommand *p = gTitleCardDisplayListCursor;
                                ((volatile CombatDrawCommand *)p)->first = 0xE7000000;
                                ((volatile CombatDrawCommand *)p)->second = 0;
                                rectangle.next = p + 1;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 2;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = ((((u32)(draw_y + 12) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y + 12) * 4U) >> 31) & 0xFFF) | 0xE4000000U);
                                rectangle.upper_word = ((((panel_left_anchor + 0xA2) * 4) & ((s32) ~(s16) ((panel_left_anchor + 0xA2) * 4) >> 0x1F) & 0xFFC) << 0xC) | rectangle.upper_word;
                                p[1].first = (s32)rectangle.upper_word;
                                rectangle.axis = row_draw_x - 3;
                                background_left_clip = (u32)rectangle.axis * 4U;
                                bg_left_quarters = (s16)background_left_clip;
                                background_left_clip &= (u32)(~bg_left_quarters >> 31);
                                background_left_clip &= 0xFFC;
                                background_left_clip <<= 12;
                                rectangle.upper_word = (((u32)(draw_y - 3) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y - 3) * 4U) >> 31) & 0xFFF);
                                background_lower_word = background_left_clip | rectangle.upper_word;
                                rectangle.next = p + 3;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = 0xE1000000;
                                p[2].first = (s32)rectangle.upper_word;
                                /*
                                 * After truncation, subtract filled pixels from 16 to get the
                                 * unfilled offset. No upper cap is applied to the fatigue
                                 * byte.
                                 */
                                fatigue_fill_height = (s32)(fatigue_fraction * 16.0f);
                                fatigue_fill_height = 0x10 - fatigue_fill_height;
                                tile_v = ((u32)fatigue_tile_y << 5) & 0xFFFF;
                                p[1].second = background_lower_word;
                                if (bg_left_quarters < 0) {
                                    bg_left_texture_s = bg_left_quarters * 8;
                                    p[2].second = (s32) (((0U - (u32)(bg_left_texture_s & (0 - (bg_left_texture_s < 1)))) << 16) | tile_v);
                                } else {
                                    p[2].second = tile_v;
                                }
                            }
                            {
                                CombatDrawCommand *p = gTitleCardDisplayListCursor;
                                u32 fatigue_fill_tile;
                                u32 fill_y_quarters;
                                {
                                    u32 dsdx = 0x04000400;
                                    gTitleCardDisplayListCursor = p + 1;
                                    p[0].first = 0xF1000000;
                                    p[0].second = dsdx;
                                    p[1].first = 0xE7000000;
                                    p[1].second = 0;
                                    p[2].first = 0xE7000000;
                                }
                                /* KMC barrier: prevent hoisting display list cursor stores above pipe sync. */
                                do {
                                } while (0);
                                ((volatile CombatDrawCommand *)p)[2].second = 0;
                                rectangle.next = p + 2;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 3;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 4;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = ((((u32)(draw_y + 12) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y + 12) * 4U) >> 31) & 0xFFF) | 0xE4000000U);
                                rectangle.upper_word = ((((panel_left_anchor + 0xA2) * 4) & ((s32) ~(s16) ((panel_left_anchor + 0xA2) * 4) >> 0x1F) & 0xFFC) << 0xC) | rectangle.upper_word;
                                ((volatile CombatDrawCommand *)p)[3].first = (s32)rectangle.upper_word;
                                rectangle.axis = row_draw_x - 3;
                                fill_left_clip = (u32)rectangle.axis * 4U;
                                fill_left_quarters = (s16)fill_left_clip;
                                fill_left_clip &= (u32)(~(s32)fill_left_quarters >> 31);
                                fill_left_clip &= 0xFFC;
                                fill_left_clip <<= 12;
                                /*
                                 * The low halfword treats 0xFFFD as minus three, aligning the
                                 * fill with the background top plus the unfilled offset.
                                 */
                                rectangle.axis = fatigue_fill_height + 0xFFFD;
                                rectangle.axis = draw_y + rectangle.axis;
                                fill_y_quarters = (u32)rectangle.axis * 4U;
                                rectangle.axis = (s16)fill_y_quarters;
                                fill_left_clip |= fill_y_quarters & (u32)(~rectangle.axis >> 31) & 0xFFC;
                                gTitleCardDisplayListCursor = p + 5;
                                p[4].first = 0xE1000000;
                                fatigue_fill_tile = (((fatigue_fill_height + fatigue_tile_y) << 5) & 0xFFFF);
                                p[3].second = fill_left_clip;
                                if (fill_left_quarters < 0) {
                                    fill_left_texture_s = fill_left_quarters * 8;
                                    fill_s_word = (0x200U - (u32)(fill_left_texture_s & (0 - (fill_left_texture_s < 1)))) << 16;
                                    p[4].second = (s32) (fatigue_fill_tile | fill_s_word);
                                } else {
                                    p[4].second = (s32) (fatigue_fill_tile | 0x02000000);
                                }
                            }
                            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                        } else {
                            /*
                             * With flag 0x23 clear the status byte directly indexes the four
                             * tile offsets.
                             */
                            func_0004cb6c(row_draw_x, draw_y, row_draw_x + 9, draw_y + 9, draw_work.row_icon_tiles.value[row_icon_index], 0, 0);
                        }
                    }
                }
                draw_y += 0x10;
                display_row_index += 1;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4BE0(0x02093576U, 2, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        /*
         * Page 3 chooses header 2 or 3 from the first source and the row above the window. A
         * separator immediately above the window selects 2.
         */
        if (panel_mode == 3) {
            row_selected = 2;
            if (((SelectionModeThreeRow *)((u8 *)D_80213778 + 0x3D8))[0].source_index & 0x80) {
                preview_first_index = (s16)selected_page->indices.words.first_index;
                if (preview_first_index != 0) {
                    s32 previous_row = preview_first_index - 1;
                    SelectionModeThreeRow *rows = (SelectionModeThreeRow *)((u8 *)D_80213778 + 0x3D8);

                    preview_source_tag = rows[previous_row].source_index;
                    if (preview_source_tag & 0x80) {
                        row_selected = 3;
                        if ((preview_source_tag & 0xFF) == 0xFE) {
                            row_selected = 2;
                            preview_mode_index = 0;
                        }
                    }
                } else {
                    row_selected = 3;
                }
            }
        } else {
            row_selected = panel_mode;
        }
        preview_mode_index = row_selected & 0xFF;
        row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[preview_mode_index];
        /* Prevent cse1/cse2 from folding draw_y back into spilled saved_panel_y; combine simplifies
         * this to a single load (lw s3, 212(sp)) scheduled in the table-lookup load-delay slot. */
        draw_y = saved_panel_y + panel_left_anchor;
        draw_y -= panel_left_anchor;
        if (preview_mode_index == 2) {
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                CombatDrawCommand *_g = g_display_list_cursor++;
                u32 upper_x = ((((u32)row_draw_x + 31U) * 4U) & 0xFFFU) << 12;
                u32 upper_y = ((((u32)draw_y + 8U) * 4U) & 0xFFFU) | 0xE4000000;
                _g->first = (s32)(upper_x | upper_y);
                _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
            }
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        } else {
            if (D_801F0DE0 == 0xC) {
                row_draw_x -= 0xC;
            }
            func_0004cb6c(row_draw_x, draw_y, (row_draw_x + draw_work.label_widths.value[preview_mode_index]) - 1, draw_y + 7, 0, draw_work.label_styles.value[preview_mode_index], 0);
        }
        {
            row_draw_x = panel_left_anchor + 0x1B;
            draw_y = saved_panel_y + 3;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (s32) D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
            /*
             * Page 3 shares this header detail with page 0 only while a tagged unit is
             * visible.
             */
            if ((panel_mode == 0) || ((panel_mode == 3) && (D_80214E70 != 0))) {
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    CombatDrawCommand *_g = g_display_list_cursor++;
                    u32 upper_x = ((((u32)panel_left_anchor + 39U) * 4U) & 0xFFFU) << 12;
                    u32 upper_y = ((((u32)saved_panel_y + 11U) * 4U) & 0xFFFU) | 0xE4000000;
                    _g->first = (s32)(upper_x | upper_y);
                    _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
                }
                COMBAT_DRAW_PAIR(0xE1000000, 0x07200000);
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_set_scissor(draw_panel->field2C - 0x10, *(s32 *)&draw_panel->pad5C[0x24] - 2, draw_panel->field34, *(s32 *)&draw_panel->pad5C[0x2C] + 8);
        status_panel_mode = (s8) D_80213778->mode;
        if ((status_panel_mode != 1) && (D_801F0DE0 != 0xC)) {
            if ((((status_panel_mode == 0) | (status_panel_mode == 2)) != 0) || (status_panel_mode == 3)) {
                s32 view_active;
                s32 status_label_y;
                /*
                 * The same flag that changes the right column swaps the upper and lower
                 * labels.
                 */
                if (func_0005c110(0x23) != 0) {
                    s32 status_origin_y = saved_panel_y;
                    status_icon_x = panel_left_anchor + 0x8E;
                    status_icon_y = status_origin_y + 0x6E;
                    row_draw_x = panel_left_anchor + 0x8D;
                    status_icon_variant = 1;
                    status_label_variant = 0;
                    status_label_y = status_origin_y + 3;
                } else {
                    s32 status_origin_y = saved_panel_y;
                    status_icon_x = panel_left_anchor + 0x8E;
                    status_icon_y = status_origin_y + 3;
                    row_draw_x = status_icon_x;
                    status_icon_variant = 0;
                    status_label_variant = 1;
                    status_label_y = status_origin_y + 0x6E;
                }
                {
                    s32 column_offset = (status_icon_variant & 0xFF) - 0x18;
                    s32 row_offset = (status_icon_variant & 0xFF) - 8;
                    s32 right = status_icon_x - column_offset;
                    s32 bottom = status_icon_y - row_offset;
                    func_0004cb6c(status_icon_x, status_icon_y, right, bottom - 1, 0x20, 0, 0);
                }
                D_8018F480 = 0;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_000E4FE4(0x02093576U, 2, 2, 0xBU, 8);
                status_label_flags = status_label_variant & 0xFF;
                {
                    s32 right_inset = status_label_flags - 0x1C;
                    s32 right = row_draw_x - right_inset;
                    func_0004cb6c(row_draw_x, status_label_y, right, status_label_y + 6, 0, 1, 0);
                }
                if (status_label_flags == 0) {
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    func_000E4FE4(0x02093576U, 2, 2, 0xCU, 8);
                    status_underline_x = row_draw_x;
                    status_underline_y = status_label_y + 7;
                    status_underline_right = status_underline_x + 0x1C;
                    status_underline_bottom = status_underline_y;
                    func_0004cb6c(status_underline_x, status_underline_y, status_underline_right, status_underline_bottom, 0, 0, 0);
                }
            } else {
                func_0004cb6c(panel_left_anchor + 0x8E, saved_panel_y + 3, panel_left_anchor + 0xA6, saved_panel_y + 0xA, 0x20, 0, 0);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        if ((s8) D_80213778->mode == 3) {
            s16 mode_three_rows = display_row_count;

            display_row_index = 0;
            draw_y = saved_label_base_y + 0x10;
            while (display_row_index < mode_three_rows) {
                    if (draw_work.rows[display_row_index].source_index == 0xFE) {
                        s32 first_page_row;
                        s32 page_row;
                        const u8 *flag_address;
                        u8 has_label;

                        func_000E4C54(0x02093576U, 3, 0);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        COMBAT_DRAW_PAIR(0xF5400200, 0x01014200);
                        COMBAT_DRAW_PAIR(0xF2000000, 0x0101C01C);
                        frame_bottom = draw_y + 5;
                        frame_panel_left = draw_panel->field2C;
                        row_draw_x = frame_panel_left - 4;
                        func_0004cb6c(row_draw_x, draw_y, frame_panel_left + 0xA3, frame_bottom, 0, 0, 1);
                        row_draw_x += draw_panel->field34 - draw_panel->field2C;
                        func_0004cb6c(row_draw_x, draw_y, row_draw_x + 7, frame_bottom, 8, 0, 0);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        /*
                         * The row after each separator selects the site or unit label. A
                         * terminal separator would have no following entry to inspect.
                         */
                        first_page_row = (s16)selected_page->indices.words.first_index;
                        page_row = first_page_row + display_row_index + 1;
                        has_label = D_80213778->mode_three_rows[page_row].label_flags;
                        if (has_label != 0) {
                            row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[1];
                            func_000E4BE0(0x02093576U, 2, 2);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            func_0004cb6c(row_draw_x, draw_y, (row_draw_x + draw_work.label_widths.value[1]) - 1, draw_y + 7, 0, draw_work.label_styles.value[1], 0);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                        } else {
                            row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[2];
                            COMBAT_DRAW_PAIR(0xE3001001, 0);
                            COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F3654);
                            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
                            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            {
                                CombatDrawCommand *_g = g_display_list_cursor++;
                                u32 upper_x = ((((u32)row_draw_x + 0x1FU) * 4) & 0xFFFU) << 12;
                                u32 upper_y = ((((u32)draw_y + 8U) * 4) & 0xFFFU) | 0xE4000000;
                                _g->first = (s32)(upper_x | upper_y);
                                _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
                            }
                            COMBAT_DRAW_PAIR(0xE1000000, 0);
                            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                        }
                    }
                    display_row_index += 1;
                    draw_y += 0x10;
                    mode_three_rows = display_row_count;
            }
        }
        {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        display_row_index = 0;
        while (display_row_index < (s32)display_row_count) {
                SelectionDisplayRow *row = &draw_work.rows[display_row_index];
                s32 row_y_offset = display_row_index * 0x10 + 0xB;
                /* Bit 7 in field04 draws the legion lead mark on the left. */
                if (row->field04 & 0x80) {
                    s32 row_y;

                    row_draw_x = panel_left_anchor + 0xE;
                    D_8018F480 = 1;
                    row_y = saved_panel_y + row_y_offset;
                    draw_y = row_y + 4;
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F0BCC);
                    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, STATUS_RGBA16_LOAD(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(STATUS_RGBA16_RENDER(24U), 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, STATUS_TILE_BOUNDS(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        u32 rx = (((u32)(panel_left_anchor + 0x18) * 4U) & 0xFFFU) << 12;
                        u32 upper_y_header = ((((u32)(row_y + 0xD) * 4U) & 0xFFFU) | 0xE4000000U);
                        COMBAT_DRAW_PAIR(
                            (s32)(rx | upper_y_header),
                            (s32)(((((u32)row_draw_x * 4U) & 0xFFFU) << 12) | (((u32)draw_y * 4U) & 0xFFFU)));
                    }
                    COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
                    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                }
                /* Bit 7 in flags draws the occupied site mark on the right. */
                if (row->flags & 0x80) {
                    s32 row_y;

                    row_draw_x = panel_left_anchor + 0xA0;
                    D_8018F480 = 1;
                    row_y = saved_panel_y + row_y_offset;
                    draw_y = row_y + 4;
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F0BCC);
                    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, STATUS_RGBA16_LOAD(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(STATUS_RGBA16_RENDER(24U), 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, STATUS_TILE_BOUNDS(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        u32 rx = (((u32)(panel_left_anchor + 0xA6) * 4U) & 0xFFFU) << 12;
                        u32 upper_y_header = ((((u32)(row_y + 0xD) * 4U) & 0xFFFU) | 0xE4000000U);
                        COMBAT_DRAW_PAIR(
                            (s32)(rx | upper_y_header),
                            (s32)(((((u32)row_draw_x * 4U) & 0xFFFU) << 12) | (((u32)draw_y * 4U) & 0xFFFU)));
                    }
                    COMBAT_DRAW_PAIR(0xE1000000, 0x02400000);
                    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                }
                display_row_index += 1;
        }
        }
        }
        stage_map_set_scissor(draw_panel->field2C - 0x10, *(s32 *)&draw_panel->pad5C[0x24] - 2, draw_panel->field34 + 8, *(s32 *)&draw_panel->pad5C[0x2C] + 8);
        if (SELECTION_MENU->focus == 1) {
            /* The animation high bit blinks the arrows while the page icons stay visible. */
            if (!(header_arrow_flags & 0x80)) {
                if (!(D_80213778->flag5F3 & 0x80)) {
                    row_draw_x = panel_left_anchor + 0x28;
                    draw_y = saved_panel_y - 1;
                    func_000E4FE4(0x02093576U, 2, 2, 9U, 8);
                    header_arrow_bottom_y = saved_panel_y + 6;
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x2F, header_arrow_bottom_y, 0, 0, 0);
                    func_0004cb6c(panel_left_anchor + 0x83, draw_y, panel_left_anchor + 0x89, header_arrow_bottom_y, 8, 0, 0);
                }
                header_icon_data = SELECTION_MENU->header_icon_data;
                row_draw_x = panel_left_anchor + 0x2F;
                draw_y = saved_panel_y - 1;
                stage_map_load_icon_texture(header_icon_data + 0x20, header_icon_data + 0x2E0, 0x30, 8, 2);
                stage_map_draw_icon(row_draw_x, draw_y, 0x60);
                stage_map_draw_icon(panel_left_anchor + 0x72, draw_y, 0x61);
            }
            footer_panel_mode = (s8) D_80213778->mode;
            /* Offer the footer on the same pages that accept the status toggle. */
            if ((((footer_panel_mode == 0) | (footer_panel_mode == 2)) != 0) || ((footer_panel_mode == 3) && (D_801F0DE0 != 0xC))) {
                row_draw_x = panel_left_anchor + 0x83;
                if (!(D_80213778->flag5F3 & 0x80)) {
                    draw_y = saved_panel_y + 0x6E;
                    func_000E4FE4(0x02093576U, 2, 2, 0xBU, 8);
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x89, saved_panel_y + 0x75, 0x1D, 1, 0);
                }
                row_draw_x = panel_left_anchor + 0x60;
                draw_y = saved_panel_y + 0x6E;
                stage_map_load_palette_256((u32)D_802139C8);
                {
                    u32 render_or_right;
                    u32 clipped_right;
                    u32 rect_first;
                    u32 rect_second;

                    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80213880);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0709F19A);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5480A00, 0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x9C01C);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    footer_right_x = panel_left_anchor + 0x81;
                    render_or_right = (u32)footer_right_x * 4;
                    clipped_right = footer_nonnegative_quarters(render_or_right);
                    footer_bottom_y = saved_panel_y + 0x76;
                    footer_left_x_quarters = row_draw_x * 4;
                    rect_first = ((clipped_right & 0xFFC) << 12) | draw_upper_y_word(footer_bottom_y);
                    rect_second = (u32) ((((row_draw_x * 4) & ((s32) ~footer_left_x_quarters >> 0x1F) & 0xFFC) << 0xC) | ((draw_y * 4) & ((s32) ~(s16) (draw_y * 4) >> 0x1F) & 0xFFC));
                    COMBAT_DRAW_PAIR(rect_first, rect_second);
                    {
                        CombatDrawCommand *rdp_foot_half = g_display_list_cursor++;
                        rdp_foot_half->first = 0xE1000000;
                        if (footer_left_x_quarters < 0) {
                            footer_signed_texture_s = footer_left_x_quarters * 8;
                            rdp_foot_half->second = (s32) ((0U - (u32)(footer_signed_texture_s & (0 - (footer_signed_texture_s < 1)))) << 16);
                        } else {
                            rdp_foot_half->second = 0;
                        }
                    }
                }
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            func_000E4DC8(0x02093576U, 2, 5);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                /*
                 * Remove the direction bit and translate the four pixel cycle into a
                 * horizontal cursor offset.
                 */
                s32 horizontal_offset = (D_80213778->field5F5 & 0x7F) - 4;
                s32 vertical_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * 0x10 + 0xB;
                s32 marker_y = saved_panel_y + vertical_offset;
                stage_map_draw_icon(panel_left_anchor - horizontal_offset, marker_y + 2, 0x6C);
            }
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            /*
             * Show the scroll indicator when the visible count is at most the inclusive last
             * index.
             */
            if (selected_page->first_drawn_row <= selected_page->last_drawn_row) {
                func_000535d0(draw_panel, (u32) selected_page->indices.bytes.first_index, (u8)selected_page->first_drawn_row, (u8)selected_page->last_drawn_row, draw_panel->field34 - 4, draw_panel->field30 + 0xC, draw_panel->field38 - 0xC);
            }
        }
    }
    }
}

/* === Occupant panel === */
/* Extract the side tag from a unit row for the name color lookup. */
static inline u32 unit_index_flag(s32 index) {
    u32 flag;

    /* The loop note keeps KMC's mask before the style address load. */
    do {
        flag = D_80213778->list.units[index].index & 0x80;
    } while (0);
    return flag;
}

/*
 * Draw up to four names using cursor 4. Site entries use the selected site slice, while the
 * alternate legion branch skips the lead. Focus 2 adds the highlight and pointer.
 */
void stage_map_draw_selection_sublist(Panel *panel, s32 slot) {
    s32 x, y;
    GroupOut151 *group;
    LegionListEntry *legion;
    s32 row;
    s32 draw_x, draw_y;
    u8 visible;
    ScenarioCursor *page;
    s32 count;

    if (!PANEL_ALPHA(panel, slot)) {
        return;
    }

    page = &SELECTION_MENU->pages[4];
    count = page->field06 + 1;
    group = 0;
    legion = 0;
    visible = count < 5 ? count : 4;
    x = panel->field2C;
    y = panel->field30;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, slot));
    if (SELECTION_MENU->focus == 2) {
        COMBAT_DRAW_PAIR(0xE2001E01, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);

        /* Keep draw_x distinct from the saved panel X through KMC's CSE passes.
         * Combine cancels both XORs, leaving one reload for the rectangle. */
        draw_x = x ^ page->field00;
        draw_x ^= page->field00;
        draw_y = y + 6;
        draw_y += (page->field00 - page->field02) * 16;

        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD((draw_x + 91) * 4, 12, 12) |
                             COMBAT_DRAW_FIELD((draw_y + 16) * 4, 0, 12),
                         XY_WORD((draw_x + 1) * 4, draw_y * 4));
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
        COMBAT_DRAW_PAIR(0xE2001E01, 1);
    }

    func_000523b4(PANEL_ALPHA(panel, slot));
    /* Use the selection cached when the subpanel was created to locate its source record. */
    if ((s8)D_80213778->mode == 1) {
        group = &((GroupOut151 *)(STATE_BYTES + 0x358))[SELECTION_MENU->previous_selection];
    } else {
        legion = &((LegionListEntry *)(STATE_BYTES + 0x2B8))[SELECTION_MENU->previous_selection];
    }

    draw_x = x + 2;
    draw_y = y + 6;
    for (row = 0; row < visible; row++) {
        s32 index;
        u8 *style;

        if ((s8)D_80213778->mode == 1) {
            /* Resolve the scrolled line through the shared occupant indices at +0x5D9. */
            index = group->start + page->field02 + row;
            index = D_80213778->pad5D8[1 + index];
        } else {
            /*
             * The alternate path indexes followers directly, without adding the cursor
             * origin.
             */
            index = legion->members[row + 1];
        }

        if (SELECTION_MENU->focus == 2 && page->field00 - page->field02 == row) {
            style = unit_index_flag(index) ? (u8 *)D_80214E1C : (u8 *)D_80214E24;
        } else {
            style = unit_index_flag(index) ? (u8 *)D_80214E2C : (u8 *)D_80214E34;
        }
        func_0004fe04(style);
        func_0004ef34(D_80213778->list.units[index].record, draw_x, draw_y);
        draw_y += 16;
    }

    func_0004fe04((u8 *)D_80214E2C);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    stage_map_set_scissor(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34 + 8, PANEL_RECT(panel, 3));
    if (SELECTION_MENU->focus == 2) {
        s32 distance;

        func_000E4DC8(0x02093576, 2, 5);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        distance = (D_80213778->field5F5 & 0x7F) + 12;
        stage_map_draw_icon(x - distance, y + (page->field00 - page->field02) * 16 + 9, 0x6C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }

    {
        s16 shown = page->field04;
        if (shown <= page->field06) {
            func_000535d0(panel, (u8)page->field02, (u8)shown, (u8)page->field06,
                          panel->field34 - 4, panel->field30 + 6, panel->field38 - 12);
        }
    }
}

/* === Deployment legion preview === */
/*
 * Draw the four follower positions for a cached legion anchor when textures and a live
 * preview are present. The first member of each occupied player squad supplies its class
 * icon.
 */
void func_0015D964(void)
{
    s32 legion_index;
    s32 squad_slot, origin_x, origin_y;
    MapUnit *unit;
    u8 **textures;

    /*
     * Count updates where the live and cached tags differ. Copy at counter 2, then increment
     * even after resetting. Equal tags leave the counter unchanged.
     */
    if (D_80213783 != D_80213BC9) {
        if (D_80213BC8 == 2) {
            D_80213BC9 = D_80213783;
            D_80213BC8 = 0;
        }
        D_80213BC8++;
    }

    /* Strip the preview tag before indexing units. The live byte only gates drawing here. */
    unit = g_map_unit_ptrs[D_80213BC9 & 63];
    if ((unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) && D_801ED5C0 && D_80213783) {
        legion_index = func_0012E968(unit);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)D_801F3678);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)((u8 **)D_801ED5C0)[0x94 / sizeof(*textures)]);
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400400, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);

        origin_x = 202;
        origin_y = 90;
        /*
         * Reserve slot zero for the lead. Empty follower positions use a different palette
         * for the frame.
         */
        for (squad_slot = 1; squad_slot < 5; squad_slot++) {
            u8 *palette;

            if (g_legion_records[legion_index].squads[squad_slot] != 0xFF) {
                palette = (u8 *)D_80212768;
            } else {
                palette = D_801F39B0;
            }
            stage_map_load_palette_16((u32)palette);
            stage_map_draw_icon(origin_x + D_80213BCC[squad_slot - 1][0] + 1,
                          origin_y + D_80213BCC[squad_slot - 1][1] + 1, 0x5C);
        }

        textures = ((u8 **)D_801ED5C0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        for (squad_slot = 1; squad_slot < 5; squad_slot++) {
            u8 squad_index = g_legion_records[legion_index].squads[squad_slot];

            if (squad_index != 0xFF) {
                s32 primary, secondary, display_class;
                s32 input_class, fallback_class;
                s32 x, y;
                u8 tile;
                u8 *texture;
                u8 leader_index = g_squad_records[squad_index].members[0];

                x = origin_x + D_80213BCC[squad_slot - 1][0] + 8;
                y = origin_y + D_80213BCC[squad_slot - 1][1] + 14;
                primary = g_player_character_records[leader_index].record.primary_class_id;
                secondary = g_player_character_records[leader_index].record.secondary_class_id;
                display_class = primary;
                input_class = (u8)primary;
                fallback_class = (u8)secondary;
                /*
                 * Look up the icon with both class IDs. The primary class selects the texture
                 * bank only when its related class matches the secondary ID.
                 */
                tile = class_get_icon_index(input_class, fallback_class);
                if (g_class_records[input_class].related_class_id != fallback_class) {
                    primary = secondary;
                } else {
                    primary = display_class;
                }
                display_class = primary;
                /*
                 * Bit 7 chooses bank 2 over bank 0. The palette starts at +512 and each tile
                 * occupies 384 bytes from +1024.
                 */
                texture = (g_class_sprite_table[display_class].flags & 0x80) ? textures[2] : textures[0];
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                stage_map_load_palette_256((u32)(texture + 512));
                COMBAT_DRAW_PAIR(0xFD500000, (u32)(texture + (tile * 384 + 1024)));
                COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
                COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
                stage_map_draw_icon(x, y - 24, 0x5E);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
