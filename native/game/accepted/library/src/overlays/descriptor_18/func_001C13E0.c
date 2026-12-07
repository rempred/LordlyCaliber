#include "overlays/descriptor_18_script_text.h"

void func_001C13E0(void) {
    ScriptResource *n = D_8022A650;
    ScriptResource *last = ((void *)0);
    s32 i;
    if (n != ((void *)0)) {
        while (n->next != ((void *)0)) {
            n = n->next;
        }
        last = n;
    }
    if (last != ((void *)0)) {
        func_001C0344(last);
    }
    for (i = 0; i < 4; i++) {
        if (D_8022A4E0[i].panel != 0) {
            func_001BFF9C(&D_8022A4E0[i]);
        }
    }
}
