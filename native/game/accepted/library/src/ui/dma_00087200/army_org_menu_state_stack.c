/*
 * Army organization menu return stack. This view of g_army_org_workspace places the depth
 * at +0xA6, twenty saved triples at +0xA8 and the live mode, phase and step at +0x120,
 * +0x122 and +0x124.
 *
 * Each nested dialog or wait needs a free entry before saving and a matching pop. These
 * helpers do no bounds checks. Review the parallel stack macros in
 * army_org_menu_controller.c when changing the layout. List cursors and roster edits live
 * outside the saved triples.
 */

#include "game/army_org.h"
#include "game/menu_cursor_stack.h"

typedef struct {
    u8 reserved_000[0xA6];
    u16 depth;
    u16 saved[20][3];
    u16 current[3];
} ArmyOrgCursorStack;

/* === Save and switch menu states === */

/* Save the current triple and advance depth without changing the active state. */
void func_000AE2A0(void)
{
    ArmyOrgCursorStack *cursor = (ArmyOrgCursorStack *)g_army_org_workspace;

    cursor->saved[cursor->depth][0] = cursor->current[0];
    cursor->saved[cursor->depth][1] = cursor->current[1];
    cursor->saved[cursor->depth][2] = cursor->current[2];
    cursor->depth++;
}

/*
 * Save the caller, then install first as mode, second as phase and third as step. The
 * controller's PUSH_STATE macro always starts a new step at zero.
 */
void army_org_push_menu_state(u16 first, u16 second, u16 third) {
    ArmyOrgCursorStack *cursor = (ArmyOrgCursorStack *)g_army_org_workspace;

    cursor->saved[cursor->depth][0] = cursor->current[0];
    cursor->saved[cursor->depth][1] = cursor->current[1];
    cursor->saved[cursor->depth][2] = cursor->current[2];
    cursor->current[0] = first;
    cursor->current[1] = second;
    cursor->current[2] = third;
    cursor->depth++;
}

/* === Resume the caller === */

/* Restore the most recently saved mode, phase and step. Requires nonzero depth. */
void army_org_pop_menu_state(void) {
    ArmyOrgCursorStack *cursor = (ArmyOrgCursorStack *)g_army_org_workspace;

    /* Depth points to the next free row, so step back before reading the saved state. */
    cursor->depth--;
    cursor->current[0] = cursor->saved[cursor->depth][0];
    cursor->current[1] = cursor->saved[cursor->depth][1];
    cursor->current[2] = cursor->saved[cursor->depth][2];
}
