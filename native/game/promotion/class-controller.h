/* The controller and the renderer share the Army organization allocation.
 * Transient window state is outside the packed roster in army_org.h. */
#include "game/army_org_selection_list.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_motion.h"

typedef union {
    u16 value;
    s16 signed_value;
    struct { u8 high, low; } bytes;
} MenuIndex;

typedef struct {
    s32 action;
    u8 flags, visible;
    u8 reserved[2];
    s32 message, timer;
} MenuPrompt;

typedef struct {
    s32 frame;
    u8 reserved[6];
    u8 phase, unused[2];
    s8 timer;
    u8 padding, visible;
} ClassEffect;

typedef struct {
    u8 prefix[0x64];
    void *preview;
    u8 before_cost[0x78 - 0x68];
    s32 cost;
    u8 before_requirements[4];
    void *requirements;
    u8 before_open[4];
    s8 open;
    u8 before_mode[0x97 - 0x89];
    u8 slot, source, page, unused, answer, lock, category, cursor_enabled, reserved, purchase;
    u8 before_input[0x122 - 0xa1];
    s16 phase, step;
    u8 before_request[6];
    u16 request, progress, display;
    u8 before_cursors[2];
    ArmyOrgSelectionCursor cursors[2];
    u8 before_list[0x182 - 0x174];
    u16 list, row, column;
    u8 before_member[2];
    MenuIndex member;
    u8 before_slot[0x198 - 0x18c];
    u16 legion_slot, formation_slot;
    u8 before_saved[4];
    u16 saved_legion_slot, saved_formation_slot;
    u8 before_position[0x2b0 - 0x1a4];
    s32 position[2];
    u8 before_order[0x2c8 - 0x2b8];
    u8 order[65];
    u8 before_selected[0x5e0 - 0x309];
    s32 selection;
    u8 reserved_5e4, repeat;
    u16 level;
    MenuIndex selected;
    s16 cursor;
    u8 current, error;
    u8 before_motion[2];
    float motion[6];
    u8 reserved_608;
    s8 speed, transition, delay, enabled, cancel;
    u8 before_points[2];
    u8 points[0x40];
    u8 before_prompts[0x10a4 - 0x650];
    MenuPrompt prompt[2];
    s16 prompt_mode;
    u8 before_action[0x1bd4 - 0x10c6];
    s32 action;
    u8 before_scroll[2];
    ArmyOrgListCursor scroll;
    u8 before_saved_scroll[2];
    ArmyOrgListCursor saved_scroll;
    u8 before_count[0x1ded - 0x1bec];
    u8 category_count;
    u8 before_tabs[0x1dff - 0x1dee];
    u8 tab_count;
    u8 before_effects[0x30];
    ClassEffect effects[10];
    void *animation;
    ArmyOrgMotion movement[4];
    u8 before_scale[0x24f8 - 0x1f24];
    float scale;
} ClassController;

#define CONTROLLER(base) ((ClassController *)(base))
#define ROSTER_CURSOR(base) ((ArmyOrgSelection *)(base))
typedef char ClassController_layout[
    ARMY_ORG_OFFSETOF(ClassController, cursors) == 0x134 &&
    ARMY_ORG_OFFSETOF(ClassController, selected) == 0x5e8 &&
    ARMY_ORG_OFFSETOF(ClassController, prompt) == 0x10a4 &&
    ARMY_ORG_OFFSETOF(ClassController, scroll) == 0x1bda &&
    ARMY_ORG_OFFSETOF(ClassController, effects) == 0x1e30 &&
    ARMY_ORG_OFFSETOF(ClassController, scale) == 0x24f8 ? 1 : -1];

/* Window coordinates are signed words. The slide service accepts their
 * low halfwords and rewrites the horizontal bounds as complete words. */
typedef union {
    s32 value;
    struct { s16 high, low; } parts;
} WindowCoordinate;
typedef struct {
    u8 callbacks[8];
    s32 pending;
    WindowCoordinate bounds[4];
} ClassWindow;

static inline void reset_class_selection(ArmyOrgSelection *selection)
{
    selection->member = selection->member_indices[0];
    selection->squad = selection->squad_indices[0];
    selection->legion = selection->legion_indices[0];
}
