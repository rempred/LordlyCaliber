#ifndef LC_CLASS_MENU_CONFIG_H
#define LC_CLASS_MENU_CONFIG_H
#include "game/army_org.h"
#include "game/character_record.h"
#include "game/class_entry.h"

/* Retail class roster and Army overlay layout (US Rev 0).
 * Expanded rosters require a separately validated layout and consumer format.
 */
#define LC_CLASS_COUNT 81
#define LC_RECORD_COUNT 165
/* The retail discovery walk also visits the terminal row. */
#define LC_DISCOVERY_SCAN_COUNT 82
#define LC_LIST_CAPACITY 82
#define LC_DISABLED_FLAG 128
#define LC_FAMILY_OFFSET 648
#define LC_LIST_OFFSET 0x1C0E
/* Four-byte draw records precede the count at owner+0x5C8. */
#define LC_DRAW_ROW_CAPACITY 167
#define LC_MASK_RESOURCE_OFFSET -1
#define LC_FLAGS_RESOURCE_OFFSET -1
#define LC_CATEGORY_CLASSES_OFFSET 0x1BEE
#define LC_CATEGORY_CURRENT_OFFSET 0x1C2E
#define LC_CATEGORY_ELIGIBLE_OFFSET 0x1C6E
#define LC_CATEGORY_CAPACITY 32

#define LC_FAMILY_TABS 0
#define LC_CATEGORY_TABS_OFFSET 0x1E00

#define LC_ARMY_BYTES 0x2528
#define LC_CLASS_MASK (LC_DISABLED_FLAG == 128 ? 127 : 255)
#define LC_PROMOTION_KEY 0x0223BD80U

typedef struct {
    u8 gates[LC_CLASS_COUNT][8];
    u32 family[LC_CLASS_COUNT];
    u8 masks[LC_CLASS_COUNT];
    u8 flags[LC_CLASS_COUNT];
} ClassChangeData;

typedef struct {
    u8 header[8];
    u8 category[256];
    u8 icons[264];
    u8 pixels[256][224];
} ClassTabArt;

typedef struct {
    u8 reserved[23496];
    ClassTabArt tabs;
} ClassMenuImages;

/* A view of the class screens within the shared ArmyOrgWorkspace. The
 * purchase list and category panels reuse the same retail work area. */
typedef struct {
    u32 reserved;
    ClassMenuImages *images;
    u8 *palette;
    u8 before_data[0x80 - 12];
    ClassChangeData *data;
    u8 before_category[0x9d - 0x84];
    u8 category;
    u8 before_mode[0x130 - 0x9e];
    u16 mode;
    u8 before_member[0x18b - 0x132];
    u8 member;
    u8 before_selection[0x5e8 - 0x18c];
    u16 selected, cursor;
    u8 current;
    u8 before_change[0x60c - 0x5ed];
    u8 can_change;
    u8 before_counts[0x1bf6 - 0x60d];
    u16 current_count, stock, eligible_count, count, equipment[4];
    u8 before_tab_count[0x1dff - 0x1c06];
    u8 tab_count;
} ClassMenu;

typedef union {
    ArmyOrgWorkspace army;
    ClassMenu menu;
    struct { u8 pad[LC_LIST_OFFSET]; u16 values[LC_LIST_CAPACITY]; } choices;
    struct { u8 pad[LC_CATEGORY_CLASSES_OFFSET]; u16 ids[LC_CATEGORY_CAPACITY]; } classes;
    struct { u8 pad[LC_CATEGORY_CURRENT_OFFSET]; u16 counts[LC_CATEGORY_CAPACITY]; } current;
    struct { u8 pad[LC_CATEGORY_ELIGIBLE_OFFSET]; u16 counts[LC_CATEGORY_CAPACITY]; } eligible;
    struct { u8 pad[LC_CATEGORY_TABS_OFFSET]; u8 ids[256]; } tabs;
} ClassWorkspace;

typedef char ClassMenu_layout[(ARMY_ORG_OFFSETOF(ClassMenu, count) == 0x1bfc &&
                              ARMY_ORG_OFFSETOF(ClassMenu, tab_count) == 0x1dff &&
                              ARMY_ORG_OFFSETOF(ClassChangeData, family) == LC_FAMILY_OFFSET) ? 1 : -1];

#define CLASS_WORK ((ClassWorkspace *)g_army_org_workspace)
static inline u16 first_purchase_class(void)
{
    return CLASS_WORK->choices.values[0] & LC_CLASS_MASK;
}

typedef struct { u8 flags, mask; } ClassLine;
extern const ClassLine lc_class_lines[];
extern u8 lc_discovery_flags[];
extern u8 lc_named_class_map[];
extern const u8 lc_bit_masks[];
#define CLASS_DISCOVERED(id) (lc_discovery_flags[(id) >> 3] & lc_bit_masks[(id) & 7])
#if LC_MASK_RESOURCE_OFFSET >= 0
#define CLASS_MASKS(work) ((work)->menu.data->masks)
#define CLASS_FLAGS(work) ((work)->menu.data->flags)
#define LINE_MASK(lines, id) ((lines)[id])
#define LINE_FLAGS(lines, id) ((lines)[id])
#else
#define CLASS_MASKS(work) lc_class_lines
#define CLASS_FLAGS(work) lc_class_lines
#define LINE_MASK(lines, id) ((lines)[id].mask)
#define LINE_FLAGS(lines, id) ((lines)[id].flags)
#endif
#endif
