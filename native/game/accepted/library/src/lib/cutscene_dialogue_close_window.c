#include "game/cutscene_dialogue_handlers.h"
#include "game/cutscene_scene.h"

typedef struct DialogueTrackingEntry {
    u8 pad00[2];
    s16 windowId;
} DialogueTrackingEntry;

extern void *resource_free(void *pointer);
/* Window close entry in dialogue overlay 4. */
#include "game/ovl04_window.h"

void cutscene_dialogue_close_window(s32 operand)
{
    s16 index = 0;

    do {
        DialogueTrackingEntry *entry = (DialogueTrackingEntry *)(&g_cutscene_scene_manager->field_0168[28])[index];

        if (entry != 0 && entry->windowId == operand) {
            resource_free((u8 *)entry);
            (&g_cutscene_scene_manager->field_0168[28])[index] = 0;
            break;
        }
        ++index;
    } while (index < 28);

    func_000fa4f4((u8)operand);
}
