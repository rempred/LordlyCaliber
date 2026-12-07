#include "game/loader_scene.h"
#include "game/cutscene_panels.h"

extern s8 D_80238AA0[][0x29];
typedef struct { s8 *text; u32 field04; } MenuOption;
extern MenuOption D_80239064[];
#include "game/ovl14_names.h"
s32 strlen(const s8 *text);
void *resource_alloc(u32 bytes);
void bzero(void *memory, s32 size);

PanelContent *func_002A4F78(Panel *panel, s32 key)
{
    PanelContent *content;
    s8 *cursor;
    s32 preset;
    u8 row;
    panel->content = resource_alloc(sizeof(*content));
    bzero(panel->content, sizeof(*content));
    content = panel->content;
    preset = (u16)key;
    cursor = (s8 *)content->text;
    if (preset != 32) {
        for (row = 0; row < 6; row++) {
            s8 *text = D_80238AA0[(preset - 25) * 6 + row];
            content->rows[row] = (u8 *)cursor;
            strcpy_0002c950(cursor, text);
            cursor = cursor + strlen(text);
            cursor++;
        }
        content->field5F5 = 6;
    } else {
        for (row = 0; row < 4; row++) {
            content->rows[row] = (u8 *)cursor;
            strcpy_0002c950(cursor, D_80239064[row].text);
            cursor = cursor + strlen(D_80239064[row].text);
            cursor++;
        }
        content->field5F5 = 4;
    }
    content->field5F3 = 0x17;
    content->field5FE = 2;
    content->field5F0 = 6;
    content->field5F6 = 16;
    content->key = key;
    panel->field25 = 1;
    content->field5F4 = preset - 25;
    panel->field23 = 0;
    panel->field22 = 0;
    panel->field24 = 0;
    return content;
}
