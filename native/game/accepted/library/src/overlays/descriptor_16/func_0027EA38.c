#include "game/ovl16_list.h"

typedef struct Ovl16Label4 {
    char text[4];
} Ovl16Label4;

typedef struct Ovl16Label3 {
    char text[3];
} Ovl16Label3;

extern const Ovl16Label4 D_8022D090;
extern const Ovl16Label3 D_8022D094;

void func_0027EA38(Obj27 *object)
{
    Ovl16Label4 yes = D_8022D090;
    Ovl16Label3 no = D_8022D094;
    Panel *panel = object->w24;
    s32 x = panel->field2C;
    s32 y = panel->field30;

    ovl16_emit(0xDE000000, (u32)D_8022CAB8);
    func_0004ef34(yes.text, x + 26, y + 1);
    func_0004ef34(no.text, x + 26, y + 19);
    ovl16_draw_cursor(x, y + 2 + (1 - D_8022CB2A) * 18, 2);
}
