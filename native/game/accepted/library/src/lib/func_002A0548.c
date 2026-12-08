#include "game/cutscene_dialogue_handlers.h"

typedef struct DialogueTrackingEntry {
    u8 pad00[2];
    s16 windowId;
} DialogueTrackingEntry;

typedef struct DialogueTrackingScene {
    u8 pad000[0x1D8];
    DialogueTrackingEntry *entries[28];
} DialogueTrackingScene;

extern DialogueTrackingScene *g_cutscene_scene_manager;
extern void *resource_free(void *pointer);
/* Window close entry in dialogue overlay 4. */
#include "game/ovl04_window.h"

void func_002A0548(s32 operand)
{
    s16 index = 0;

    do {
        DialogueTrackingEntry *entry = g_cutscene_scene_manager->entries[index];

        if (entry != 0 && entry->windowId == operand) {
            resource_free((u8 *)entry);
            g_cutscene_scene_manager->entries[index] = 0;
            break;
        }
        ++index;
    } while (index < 28);

    func_000fa4f4((u8)operand);
}
