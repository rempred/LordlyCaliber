#include "common/types.h"

extern u8 *D_801B989C;
extern u16 D_801BA6C0;
extern s16 D_801B98A8, *D_801BA6C4;
extern s32 D_801B98AC;
extern u8 D_801B98B0[];
s32 func_001EB4D8(void);

typedef struct { u8 *text; s16 x, y, alpha; u8 shown, flags; } Caption;

s32 func_001EBD5C(void)
{
    if (D_801BA6C0 & 1) {
        D_801BA6C4 = &D_801B98A8;
        switch (*D_801BA6C4) {
        case 0: {
            Caption *caption;
            D_801B989C[0x13B] &= ~1;
            caption = (Caption *)(D_801B989C + 0x130);
            caption->shown = 1;
            caption->flags |= 1;
            caption->alpha = 0;
            caption->text = D_801B98B0;
            caption->x = 120;
            caption->y = 112;
            *D_801BA6C4 = 2;
            D_801B98AC = 90;
            break;
        }
        case 2:
            if (--D_801B98AC < 0) *D_801BA6C4 = 3;
            break;
        case 3: {
            u8 *state = D_801B989C;
            *(s16 **)state = (s16 *)(state + 0x138);
            *(s16 *)(state + 4) = 255;
            *(s16 *)(state + 6) = 60;
            if ((s16)func_001EB4D8()) {
                D_801B98AC = 60;
                *D_801BA6C4 = 4;
            }
            break;
        }
        case 4:
            if (--D_801B98AC < 0) *D_801BA6C4 = 5;
            break;
        case 5: {
            u8 *state = D_801B989C;
            *(s16 **)state = (s16 *)(state + 0x138);
            *(s16 *)(state + 4) = 0;
            *(s16 *)(state + 6) = 60;
            if ((s16)func_001EB4D8()) {
                *D_801BA6C4 = 6;
                D_801B98AC = 0;
            }
            break;
        }
        case 6:
            D_801BA6C0 = (D_801BA6C0 & ~1) | 2;
            break;
        }
    }
    return 0;
}
