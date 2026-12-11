#include "game/army_org_window_calls.h"

void func_000b9768(ArmyOrgWindowVertex *vertices, s16 left, s16 top, s16 right, s16 bottom);

typedef struct {
    u8 order[16];
    s32 indices[10];
} WindowSort;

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

static inline void append_window(u8 value, WindowSort *entries, s32 count, s32 window_slot)
{
    entries->order[count] = value;
    entries->indices[count] = window_slot;
}

s32 func_000b94b0(u16 id, u8 flags, ArmyOrgWindowCallback callback, s16 left, s16 top, s16 right,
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
            initialize_window(flags, id, callback, scan_window, ARMY_ORG_WINDOWS->count, left,
                              right, top, bottom);
            ARMY_ORG_WINDOWS->count++;
            return index;
        }
    }
    return 0;
}
