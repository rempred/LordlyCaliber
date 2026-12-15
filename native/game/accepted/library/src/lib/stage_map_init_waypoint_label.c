/*
 * Allocate PanelContent for a waypoint and copy the label text and length.
 * In map state 0x2A, adjust the key to number the remaining route points.
 */
#include "game/scenario_loader_165fc0.h"
#include "game/cutscene_panels.h"
#include "game/ovl14_names.h"
#include "common/bcopy.h"
#include "game/map_unit.h"

extern void *resource_alloc(u32 bytes);
extern s32 strlen(const s8 *text);
extern s32 D_801F0DE0, D_801F3658;

void func_00167AC0(Panel *panel, s8 *text, s32 key)
{
    s8 buffer[0x500];
    PanelContent *content;

    bzero(buffer, sizeof(buffer));
    panel->content = resource_alloc(sizeof(*content));
    content = panel->content;
    strcpy_0002c950((unsigned char *)buffer, (const unsigned char *)text);
    bcopy(buffer, content, sizeof(buffer));
    if (D_801F0DE0 == 0x2A) {
        s32 value = (s32)g_map_unit_ptrs[D_801F3658]->word_24;
        s32 adjusted = value - 1;
        content->key = key - adjusted;
    } else {
        content->key = key;
    }
    content->field5F0 = 0xFF;
    content->field5F3 = strlen(text);
}
