#ifndef OB64_DESCRIPTOR_18_TEXT_TOKENS_H
#define OB64_DESCRIPTOR_18_TEXT_TOKENS_H

#include "common/types.h"

extern const u8 D_8022A098, D_8022A099, D_8022A09C, D_8022A09D, D_8022A0A0, D_8022A0A1, D_8022A0A4;
extern s32 func_00051450(u8);
extern s32 func_001BF59C(u8 *);

static __inline__ s32 token_kind(u8 *text) {
    s32 kind = 0;
    if (!text[0]) return 0;
    if (func_00051450(text[0])) {
        if (text[0] == D_8022A098 && text[1] == D_8022A099) {
            kind = 2;
            if (text[2] == D_8022A09C && text[3] == D_8022A09D) kind = 3;
        } else if (text[0] == D_8022A0A0 && text[1] == D_8022A0A1 && !text[2]) kind = 4;
        else kind = 1;
    } else if (text[0] == D_8022A0A4) kind = 5;
    else kind = 1;
    return kind;
}

#endif
