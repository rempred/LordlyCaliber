/*
 * Army organization window slots, frame geometry and callback transitions.
 *
 * ArmyOrgWindowList starts its ten 0x108 byte rows at workspace +0x650. Each row holds
 * current, target and start edges in left, top, right, bottom order. The roster renderer
 * draws callback on layer zero and pending on layer one, then compacts the occupied rows.
 * Look up an ID again if a draw may have moved its slot.
 *
 * For timing changes, follow type through army_org_update_window_transitions. Mode bit
 * 0x8000 initializes a transition, bit 0x0001 advances the edges and 0x4000 requests
 * release once motion ends. Fade tests run before the shared movement step.
 */

#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_window.h"
#include "game/army_org_window_calls.h"


typedef struct {
    u8 order[16];
    s32 indices[10];
} WindowSort;

extern void *resource_free(void *pointer);

static void func_000b92ac(s16 index);
static void func_000b9768(ArmyOrgWindowVertex *v, s16 x0, s16 y0, s16 x1, s16 y1);

/* === Window lookup and release === */

/* Reset all ten flag bytes and the shared count without freeing any window data. */
void func_000B8DE0(void)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ARMY_ORG_WINDOWS->windows[index].flags = 0;
    }
    ARMY_ORG_WINDOWS->count = 0;
}

/* Return the first active index matching the low halfword of id, or -1 on a miss. */
s32 army_org_find_window_index(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return (s16)index;
        }
    }
    return -1;
}

/* Return the first active row for the low halfword of id, or null if absent. */
u8 *army_org_find_window(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return (u8 *)window;
        }
    }
    return 0;
}

/*
 * Return the highest physical slot with any flags set, or null. Its bit 0x10 supplies the
 * roster renderer's dimming test.
 */
u8 *army_org_find_last_occupied_window(void)
{
    s32 index;
    ArmyOrgWindow *active = 0;
    for (index = 9; index >= 0; index--) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if (window->flags) {
            active = window;
            break;
        }
    }
    return (u8 *)active;
}

/*
 * Release slot immediately and decrement the count. Only message ID 0x100 and help ID 5
 * free their data here. The caller supplies a counted row.
 */
void army_org_release_window(u8 *slot)
{
    ArmyOrgWindowList *windows;
    u16 id = ((ArmyOrgWindow *)slot)->id;
    if ((id == 0x100) | (id == 5)) {
        resource_free(((ArmyOrgWindow *)slot)->data);
    }
    ((ArmyOrgWindow *)slot)->flags = 0;
    windows = ARMY_ORG_WINDOWS;
    ((ArmyOrgWindow *)slot)->pending = 0;
    ((ArmyOrgWindow *)slot)->callback = 0;
    windows->count--;
}

/* Return the first slot whose entire flags byte is zero, or -1 if none is free. */
static inline s32 find_unused_window(void)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if (!window->flags) {
            return index;
        }
    }
    return -1;
}

/*
 * Copy source into an unused slot and close the copy as ID 1. Do nothing if no slot is
 * free. The copy does not increment the window count.
 */
void army_org_copy_window_for_close(const void *source)
{
    s16 index = find_unused_window();
    if (index >= 0) {
        /*
         * This project's memcpy takes the source first. The copy includes the data pointer.
         */
        memcpy(source, &ARMY_ORG_WINDOWS->windows[index], sizeof(ArmyOrgWindow));
        ARMY_ORG_WINDOWS->windows[index].id = 1;
        func_000b92ac(index);
    }
}

/* === Bounds and callback requests === */

/* Replace only the saved start edges, narrowing each input to a signed halfword. */
void army_org_set_window_start_bounds(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->start[0] = (s16)left;
    window->start[1] = (s16)top;
    window->start[2] = (s16)right;
    window->start[3] = (s16)bottom;
}

/* Set current and start from the first rectangle and open slot toward the end edges. */
void army_org_start_window_open(u8 *slot, s16 left, s16 top, s16 right, s16 bottom,
                   s16 end_left, s16 end_top, s16 end_right, s16 end_bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->current[0] = window->start[0] = left;
    window->current[1] = window->start[1] = top;
    window->current[2] = window->start[2] = right;
    window->current[3] = window->start[3] = bottom;
    window->target[0] = end_left;
    window->target[1] = end_top;
    window->target[2] = end_right;
    window->target[3] = end_bottom;
    window->type = 1;
    window->mode = 0x8000;
}

/* Request type 3 at the given target edges. Promote pending after the crossfade. */
void army_org_transition_window_callback(u8 *slot, ArmyOrgWindowCallback pending, s32 left, s32 top, volatile s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->pending = pending;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom;
    window->type = 3;
    window->mode = 0x8000;
}

/*
 * Request type 4 with pending on the second layer during the fade. The alternate callback
 * becomes the main callback on completion.
 */
void army_org_fade_in_alternate_window_callback(u8 *slot, ArmyOrgWindowCallback alternate, ArmyOrgWindowCallback pending, s32 left, volatile s32 top, volatile s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->alternate = alternate;
    window->pending = pending;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom;
    window->type = 4;
    window->mode = 0x8000;
}

/* Install callback immediately and request type 5 to fade away the pending layer. */
void army_org_fade_out_pending_window_callback(u8 *slot, ArmyOrgWindowCallback callback, ArmyOrgWindowCallback pending, s32 left, volatile s32 top, volatile s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->callback = callback;
    window->pending = pending;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom;
    window->type = 5;
    window->mode = 0x8000;
}

/* Request type 6 at the new edges, drawing the same callback on both layers. */
void army_org_crossfade_current_window_callback(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    s32 bottom_word;

    bottom_word = bottom;
    window->pending = window->callback;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom_word;
    window->type = 6;
    /*
     * Bit 0x02 lets army_org_draw_selection_summary use the previous selection on the
     * secondary layer during refresh.
     */
    window->mode = 0x8002;
}

/* === Closing a window === */

/* Find the active slot for the close request, returning -1 if absent. */
static inline s32 find_window_index(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return index;
        }
    }
    return -1;
}

/* Start closing the first active window matching id. Ignore a missing ID. */
void army_org_close_window_by_id(s32 id)
{
    s16 index = find_window_index(id);
    if (index >= 0) {
        func_000b92ac(index);
    }
}

/*
 * Close slot index toward its saved start bounds. If already there, shrink toward an eight
 * pixel square at the corner farthest from (160, 120).
 */
static void func_000b92ac(s16 index) {
    ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
    if (window->current[0] == window->start[0] &&
        window->current[1] == window->start[1] &&
        window->current[2] == window->start[2] &&
        window->current[3] == window->start[3]) {
        s32 first_distance;
        s32 second_distance;
        s32 top;
        s32 bottom;
        first_distance = window->current[0] - 160;
        if (first_distance < 0) {
            first_distance = -first_distance;
        }
        second_distance = window->current[2] - 160;
        if (second_distance < 0) {
            second_distance = -second_distance;
        }
        /*
         * A horizontal tie selects the right edge. The vertical test below favors the
         * bottom on a tie.
         */
        if (second_distance < first_distance) {
            window->target[0] = window->current[0];
            window->target[2] = window->current[0] + 8;
        } else {
            window->target[0] = window->current[2] - 8;
            window->target[2] = window->current[2];
        }
        top = window->current[1];
        bottom = window->current[3];
        first_distance = top - 120;
        if (first_distance < 0) {
            first_distance = -first_distance;
        }
        second_distance = bottom - 120;
        if (second_distance < 0) {
            second_distance = -second_distance;
        }
        if (second_distance < first_distance) {
            window->target[1] = window->current[1];
            window->target[3] = window->current[1] + 8;
        } else {
            window->target[1] = window->current[3] - 8;
            window->target[3] = window->current[3];
        }
    } else {
        window->target[0] = window->start[0];
        window->target[1] = window->start[1];
        window->target[2] = window->start[2];
        window->target[3] = window->start[3];
    }
    window->type = 2;
    window->mode = 0x8000;
}

/* === Window allocation and frame geometry === */

/*
 * Create kind at the first rectangle and open it toward the second. Both w and h pairs are
 * right and bottom edges. The returned index is used unconditionally, so a full list
 * redirects this request to slot zero.
 */
s32 army_org_open_animated_window(u16 kind, u8 flags, ArmyOrgWindowCallback callback,
                  s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2)
{
    s32 index = army_org_create_window(kind, flags, callback, x, y, w, h);
    ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
    window->type = 1;
    window->target[0] = x2;
    window->target[1] = y2;
    window->target[2] = w2;
    window->target[3] = h2;
    window->mode = 0x8000;
    return index;
}

/*
 * Initialize an active row with the given callback, current and start edges, opaque main
 * layer and transparent alternate layer.
 */
static inline void initialize_window(u8 flags, u16 id, ArmyOrgWindowCallback callback,
                                     ArmyOrgWindow *window, u16 order, s16 left, s16 right, s16 top,
                                     s16 bottom)
{
    u8 opaque = 255;
    window->field_F0 = 15;
    window->id = id;
    window->callback = callback;
    window->alternate = 0;
    window->pending = 0;
    window->type = 0;
    window->mode = 0;
    window->alpha = opaque;
    window->alternate_alpha = 0;

    window->current[0] = window->start[0] = left;
    window->current[1] = window->start[1] = top;
    window->current[2] = window->start[2] = right;
    window->current[3] = window->start[3] = bottom;

    /*
     * Preserve the caller's flags and add the active bit. The renderer tests 0x02 for the
     * frame.
     */
    window->flags = flags | 1;
    window->vertices[0].flag = window->vertices[0].z = 0;
    window->vertices[0].rgba[3] = window->vertices[0].rgba[2] = window->vertices[0].rgba[1] =
        window->vertices[0].rgba[0] = opaque;
    window->vertices[1].flag = window->vertices[1].z = 0;
    window->vertices[1].rgba[3] = window->vertices[1].rgba[2] = window->vertices[1].rgba[1] =
        window->vertices[1].rgba[0] = opaque;
    window->order = order;
    window->vertices[2].flag = window->vertices[2].z = 0;
    window->vertices[2].rgba[3] = window->vertices[2].rgba[2] = window->vertices[2].rgba[1] =
        window->vertices[2].rgba[0] = opaque;
    window->vertices[3].flag = window->vertices[3].z = 0;
    window->vertices[3].rgba[3] = window->vertices[3].rgba[2] = window->vertices[3].rgba[1] =
        window->vertices[3].rgba[0] = opaque;
    func_000b9768((ArmyOrgWindowVertex *)window, left, top, right, bottom);
}

/* Pair the order byte with its physical slot in the temporary sort arrays. */
static inline void append_window(u8 value, WindowSort *entries, s32 count, s32 window_slot)
{
    entries->order[count] = value;
    entries->indices[count] = window_slot;
}

/*
 * Renumber the active rows and place id in the first slot with bit 0x01 clear. Return the
 * slot index. Zero is also returned on exhaustion, so it cannot distinguish failure from a
 * successful allocation in slot zero.
 */
s32 army_org_create_window(u16 id, u8 flags, ArmyOrgWindowCallback callback, s16 left, s16 top, s16 right,
                  s16 bottom)
{
    WindowSort entries;
    s32 index, other;
    s32 count = 0;
    ArmyOrgWindow *scan_window;

    for (index = 0; index < 10; index++) {
        scan_window = &ARMY_ORG_WINDOWS->windows[index];
        if (scan_window->flags & 1) {
            append_window(scan_window->order, &entries, count, index);
            count++;
        }
    }
    {
        u8 *left_order = entries.order;
        /*
         * Sort the temporary pairs by order. Only the order bytes are rewritten in the live
         * rows.
         */
        for (index = 0; index < count - 1; left_order++, index++) {
            s32 next = index + 1;
            u8 *right_order = entries.order + next;
            for (other = next; other < count; other++) {
                u8 left = *left_order, right = *right_order;
                if (right < left) {
                    s32 saved_slot;
                    *left_order = right;
                    *right_order = left;
                    saved_slot = entries.indices[index];
                    entries.indices[index] = entries.indices[other];
                    entries.indices[other] = saved_slot;
                }
            }
        }
    }
    for (index = 0, other = 0; index < count; other++, index++) {
        scan_window = &ARMY_ORG_WINDOWS->windows[entries.indices[index]];
        scan_window->order = other;
    }
    for (index = 0; index < 10; index++) {
        scan_window = &ARMY_ORG_WINDOWS->windows[index];
        if (!(scan_window->flags & 1)) {
            /* The new order uses the shared count before incrementing it. */
            initialize_window(flags, id, callback, scan_window, ARMY_ORG_WINDOWS->count, left,
                              right, top, bottom);
            ARMY_ORG_WINDOWS->count++;
            return index;
        }
    }
    return 0;
}

/* With v based at the row start, v[6] through v[9] are the four frame vertices. */
static void func_000b9768(ArmyOrgWindowVertex *v, s16 x0, s16 y0, s16 x1, s16 y1) {
    s16 sw = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 sh = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;
    v[6].x = 160 - x1;
    v[6].y = 120 - y1;
    v[6].s = 0;
    v[6].t = sh << 6;
    v[7].x = 160 - x1;
    v[7].y = 120 - y0;
    v[7].s = 0;
    v[7].t = 0;
    v[8].x = 160 - x0;
    v[8].y = 120 - y0;
    v[8].s = sw << 6;
    v[8].t = 0;
    v[9].x = 160 - x0;
    v[9].y = 120 - y1;
    v[9].s = sw << 6;
    v[9].t = sh << 6;
}

/* Center edges at (160, 120) and use (absolute span minus one) * 64 for texture extents. */
static inline void update_vertices(ArmyOrgWindow *window, s16 x0, s16 y0, s16 x1, s16 y1)
{
    s16 texture_width = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 texture_height = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;

    window->vertices[0].x = 160 - x1;
    window->vertices[0].y = 120 - y1;
    window->vertices[0].s = 0;
    window->vertices[0].t = (u16)texture_height << 6;
    window->vertices[1].x = 160 - x1;
    window->vertices[1].y = 120 - y0;
    window->vertices[1].s = 0;
    window->vertices[1].t = 0;
    window->vertices[2].x = 160 - x0;
    window->vertices[2].y = 120 - y0;
    window->vertices[2].s = (u16)texture_width << 6;
    window->vertices[2].t = 0;
    window->vertices[3].x = 160 - x0;
    window->vertices[3].y = 120 - y1;
    window->vertices[3].s = (u16)texture_width << 6;
    window->vertices[3].t = (u16)texture_height << 6;
}

/* === Fades and transition updates === */

/* Add one fade step, saturating at 255. */
static inline s16 fade_add(s16 alpha, s16 step)
{
    if (alpha + step < 256) {
        return alpha + step;
    }
    return 255;
}

/* Subtract one fade step, saturating at zero. */
static inline s16 fade_sub(s16 alpha, s16 step)
{
    if (alpha - step >= 0) {
        return alpha - step;
    }
    return 0;
}

/*
 * Advance each flagged row once. Each type initializes four floating point edge deltas as
 * (target minus current) / 8. The type controls when to start motion and which alpha to
 * change. A zero fade counter is tested before its decrement.
 */
void army_org_update_window_transitions(void)
{
    u16 frames_remaining;
    s16 window_index;
    u16 type;
    u16 mode;
    u16 frames;
    u16 window_id;
    u16 mode_after_update;
    ArmyOrgWindow *window;
    ArmyOrgWindowList *list;

    for (window_index = 0; window_index < 10; window_index++) {
        window = &ARMY_ORG_WINDOWS->windows[window_index];
        if (window->flags != 0) {
            type = window->type;
            switch (type) {
            /*
             * Open immediately. Begin the eight alpha steps with fewer than four movement
             * steps remaining.
             */
            case 1:
                if (window->mode & 0x8000) {
                    s16 opening_frames = 8;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)opening_frames;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)opening_frames;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)opening_frames;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)opening_frames;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->move_frames = opening_frames;
                    window->position[3] = (float)window->current[3];
                    window->alpha = 0;
                    window->fade_step = 32;
                    window->fade_frames = opening_frames;
                    window->mode = (u16) (window->mode | 1);
                }
                if (window->move_frames < 4) {
                    if (window->fade_frames) {
                        window->alpha = fade_add(window->alpha, window->fade_step);
                    } else {
                        window->alpha = 255;
                        window->type = 0;
                    }
                    window->fade_frames--;
                }
                break;
            /*
             * Close from full opacity. When four fade steps remain, start motion and arm
             * release together.
             */
            case 2:
                if (window->mode & 0x8000) {
                    s16 duration = 8;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->position[3] = (float)window->current[3];
                    window->alpha = 255;
                    window->fade_step = 32;
                    window->move_frames = duration;
                    window->fade_frames = duration;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)duration;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)duration;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)duration;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)duration;
                }
                frames_remaining = window->fade_frames;
                if (frames_remaining) {
                    if (frames_remaining == 4) {
                        window->mode |= 0x4001;
                    }
                    window->alpha = fade_sub(window->alpha, window->fade_step);
                } else {
                    window->alpha = 0;
                }
                window->fade_frames--;
                break;
            /*
             * Crossfade callbacks over a counter starting at 14. At 10, start eight
             * movement steps and begin raising the second alpha.
             */
            case 3:
                if (window->mode & 0x8000) {
                    s16 duration = 8;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)duration;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)duration;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)duration;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)duration;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->position[3] = (float)window->current[3];
                    window->alpha = 255;
                    window->alternate_alpha = 0;
                    window->fade_step = 32;
                    window->move_frames = duration;
                    window->fade_frames = duration + 6;
                }
                if (window->fade_frames) {
                    if (window->fade_frames == 10) {
                        window->move_frames = 8;
                        window->mode |= 1;
                    }
                    window->alpha = fade_sub(window->alpha, window->fade_step);
                    if (window->fade_frames < 11) {
                        window->alternate_alpha = fade_add(window->alternate_alpha, window->fade_step);
                    }
                } else {
                    /* Promote the pending callback and restore full main opacity. */
                    ArmyOrgWindowCallback next = window->pending;
                    window->pending = 0;
                    window->alpha = 255;
                    window->type = 0;
                    window->callback = next;
                }
                window->fade_frames--;
                break;
            /*
             * Move immediately with the main layer opaque. Delay the alternate fade as for
             * opening, then promote alternate and clear both temporary callbacks.
             */
            case 4:
                if (window->mode & 0x8000) {
                    frames_remaining = 8;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)frames_remaining;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)frames_remaining;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)frames_remaining;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)frames_remaining;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->position[3] = (float)window->current[3];
                    window->alpha = 255;
                    window->alternate_alpha = 0;
                    window->fade_step = 32;
                    window->mode = (u16) (window->mode | 1);
                    window->move_frames = frames_remaining;
                    window->fade_frames = frames_remaining;
                }
                if (window->move_frames < 4) {
                    if (window->fade_frames) {
                        window->alternate_alpha = fade_add(window->alternate_alpha, window->fade_step);
                    } else {
                        ArmyOrgWindowCallback next = window->alternate;
                        window->pending = 0;
                        window->alternate = 0;
                        window->callback = next;
                        window->type = 0;
                    }
                    window->fade_frames--;
                }
                break;
            /*
             * Fade only the pending layer from 255. Begin moving when the counter reaches
             * 10 and clear pending at zero.
             */
            case 5:
                if (window->mode & 0x8000) {
                    s16 duration = 8;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)duration;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)duration;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)duration;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)duration;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->position[3] = (float)window->current[3];
                    window->alpha = 255;
                    window->alternate_alpha = 255;
                    window->fade_step = 32;
                    window->move_frames = duration;
                    window->fade_frames = duration + 6;
                }
                if (window->fade_frames) {
                    if (window->fade_frames == 10) {
                        window->move_frames = 8;
                        window->mode |= 1;
                    }
                    window->alternate_alpha = fade_sub(window->alternate_alpha, window->fade_step);
                } else {
                    window->pending = 0;
                    window->type = 0;
                }
                window->fade_frames--;
                break;
            /*
             * Refresh the same callback on both layers. The old layer starts opaque and
             * fades while the new layer waits.
             */
            case 6:
                if (window->mode & 0x8000) {
                    s16 duration = 8;
                    window->delta[0] = (float)(window->target[0] - window->current[0]) / (float)duration;
                    window->delta[1] = (float)(window->target[1] - window->current[1]) / (float)duration;
                    window->delta[2] = (float)(window->target[2] - window->current[2]) / (float)duration;
                    window->delta[3] = (float)(window->target[3] - window->current[3]) / (float)duration;
                    window->position[0] = (float)window->current[0];
                    window->position[1] = (float)window->current[1];
                    window->position[2] = (float)window->current[2];
                    window->position[3] = (float)window->current[3];
                    window->alpha = 0;
                    window->alternate_alpha = 255;
                    window->fade_step = 32;
                    window->move_frames = duration;
                    window->fade_frames = duration + 6;
                }
                if (window->fade_frames) {
                    if (window->fade_frames == 10) {
                        window->move_frames = 8;
                        window->mode |= 1;
                    }
                    window->alternate_alpha = fade_sub(window->alternate_alpha, window->fade_step);
                    /*
                     * Counts 7 through 1 give seven additions of 32. Completion clears bit
                     * 0x02 without forcing the main alpha from 224 to 255.
                     */
                    if (window->fade_frames < 8) {
                        window->alpha = fade_add(window->alpha, window->fade_step);
                    }
                } else {
                    window->pending = 0;
                    window->type = 0;
                    window->mode &= ~2;
                }
                window->fade_frames--;
                break;
            }
            mode = window->mode;
            if (mode != 0) {
                /*
                 * A type can set the motion bit above and take its first movement step in
                 * this same update.
                 */
                if (mode & 1) {
                    if (window->move_frames != 0) {
                        window->position[0] += window->delta[0];
                        window->position[1] += window->delta[1];
                        window->position[2] += window->delta[2];
                        window->position[3] += window->delta[3];
                        /*
                         * Keep fractions in position and truncate only the edges used for
                         * drawing.
                         */
                        window->current[0] = (s32) window->position[0];
                        window->current[1] = (s32) window->position[1];
                        window->current[2] = (s32) window->position[2];
                        window->current[3] = (s32) window->position[3];
                    } else {
                        /*
                         * The first moving update with no steps left snaps all four edges
                         * and clears bit 0x01.
                         */
                        window->current[0] = (s32) window->target[0];
                        window->current[1] = (s32) window->target[1];
                        window->current[2] = (s32) window->target[2];
                        window->current[3] = (s32) window->target[3];
                        window->mode = (u16) (window->mode & 0xFFFE);
                    }
                    update_vertices(window, window->current[0], window->current[1], window->current[2], window->current[3]);
                }
                mode_after_update = window->mode;
                if (mode_after_update & 0x8000) {
                    window->mode = (u16) (mode_after_update & 0x7FFF);
                }
                /*
                 * This decrement is gated by the earlier nonzero mode, even on
                 * initialization. Closing uses one count here before bit 0x01 is set.
                 */
                frames = window->move_frames;
                if (frames != 0) {
                    window->move_frames = (u16) (frames - 1);
                }
                /*
                 * Release only when 0x4000 stands alone. As in army_org_release_window,
                 * only IDs 0x100 and 5 free data.
                 */
                if (window->mode == 0x4000) {
                    window_id = window->id;
                    if (((window_id == 0x100) | (window_id == 5)) != 0) {
                        resource_free(window->data);
                    }
                    window->flags = 0U;
                    list = ARMY_ORG_WINDOWS;
                    window->pending = 0;
                    window->callback = 0;
                    list->count--;
                }
            }
        }
    }
}
