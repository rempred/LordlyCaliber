#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    void *field00;
    u8 pad04[0x2C];
    u16 left, top;
    s16 right, bottom;
} SpriteRect;

extern u8 D_8020F390[];
extern s32 D_80239160[2];

void func_002A7C4C(u16 message, u8 *context)
{
    u32 index;
    switch (message) {
    case 0:
        for (index = 0; index < 2; index++) {
            (*(SpriteRect ***)(context + 0x58))[D_80239160[index]]->field00 = D_8020F390;
            {
            SpriteRect *rect = (*(SpriteRect ***)(context + 0x58))[D_80239160[index]];
            rect->left = 0;
            rect->top = 0;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
            }
        }
        break;
    case 1:
        break;
    case 2:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect = (*(SpriteRect ***)(context + 0x58))[D_80239160[index]];
            rect->left -= 1;
            rect->top += 1;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    }
}
