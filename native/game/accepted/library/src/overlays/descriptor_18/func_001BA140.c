#include "game/cutscene_panels.h"

typedef struct { u8 used, order; u16 id; } ScriptSlot;
typedef struct { s32 order; Panel *panel; } Entry;
extern ScriptSlot D_8022A1F0[8];
extern void *resource_alloc(u32);
extern void *resource_free(void *);

static __inline__ void detach(Panel *panel) {
    Panel *previous = panel->link00;
    if (!previous) previous = (Panel *)g_panel_list;
    previous->link04 = panel->link04;
    if (panel->link04) panel->link04->link00 = panel->link00;
    panel->link04 = 0;
    panel->link00 = 0;
}

static __inline__ void append_sorted(Entry **entries, s32 count) {
    s32 left, right;
    s32 next;
    Panel *tail;
    if (count <= 0) return;
    for (left = 0; left < count - 1; left++) {
        for (right = left + 1; right < count; right++) {
            if (entries[right]->order < entries[left]->order) {
                Entry *swap = entries[left];
                entries[left] = entries[right];
                entries[right] = swap;
            }
        }
    }
    tail = g_panel_list->link04;
    if (tail) {
        while (tail->link04) tail = tail->link04;
        next = 0;
    } else {
        g_panel_list->link04 = entries[0]->panel;
        tail = entries[0]->panel;
        next = 1;
    }
    for (; next < count; next++) {
        tail->link04 = entries[next]->panel;
        entries[next]->panel->link00 = tail;
        tail = entries[next]->panel;
    }
}

static __inline__ s32 collect(Entry *pool, Entry **entries) {
    s32 count = 0, slot;
    for (slot = 0; slot < 8; slot++) {
        if (D_8022A1F0[slot].used) {
            Panel *panel = panel_find_by_id(D_8022A1F0[slot].id);
            if (panel) {
                detach(panel);
                pool[count].order = D_8022A1F0[slot].order;
                pool[count].panel = panel;
                entries[count] = &pool[count];
                count++;
            } else {
                D_8022A1F0[slot].used = 0;
            }
        }
    }
    entries[count] = 0;
    return count;
}

void func_001BA140(void) {
    Entry *pool = resource_alloc(9 * sizeof(*pool));
    Entry **entries = resource_alloc(9 * sizeof(*entries));
    s32 count = collect(pool, entries);
    append_sorted(entries, count);
    resource_free(entries);
    resource_free(pool);
}
