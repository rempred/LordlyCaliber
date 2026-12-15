/*
 * Waypoint editing keeps one rollback copy for the map unit being edited.
 * Unit105 views the 0xC0 byte MapUnit as 48 words. D_801F38D8 holds the
 * whole record, including pointer values, with no per unit index.
 *
 * Keep the flag clear before the copy and the live list exception on
 * restore when changing which parts of an edit can be undone.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/stage_map_commands.h"
#include "game/stage_map_selection.h"

Unit105 D_801F38D8;


/* === Waypoint edit rollback === */

/*
 * Save the unit at source before the editor clears its route. A second
 * save replaces the only snapshot, including the original waypoint count.
 */
void stage_map_save_unit_for_waypoint_edit(void *source)
{
    Unit105 *unit = source;
    /* Clear bit 0x80000 on the live unit so cancel also leaves it clear. */
    unit->w[0] &= ~0x80000;
    D_801F38D8 = *unit;
}

/*
 * Restore the saved record to unit when cancel reaches an empty preview.
 * The route editor handles restoring the original legion selection separately.
 */
void func_00105C78(Unit105 *unit)
{
    /*
     * Word 0x2A is the target list at +0xA8. func_0010A128 can free and
     * rebuild it, so the saved pointer may no longer identify a live list.
     */
    u32 saved_word = unit->w[0x2A];
    bcopy(&D_801F38D8, unit, sizeof(*unit));
    unit->w[0x2A] = saved_word;
}
