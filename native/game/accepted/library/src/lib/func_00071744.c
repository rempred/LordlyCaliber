#include "common/types.h"
#include "common/bcopy.h"
#include "game/character_record.h"

#include "game/sound_channel.h"
#include "game/cold_boot_071280.h"

extern SoundChannel g_bgm_sound_channel;
extern void func_0003fd74(SoundChannel *, s32);
extern u8 *D_801951AC;
extern u8 D_801939D1, D_801939D4, D_801936AB, D_80196AE9;
extern s8 D_80196A58[], *D_801A1904[], *D_801A1910[];
extern void bzero(void *, u32);
extern s8 *strcpy_0002c950(s8 *, s8 *);
extern s32 strlen(const s8 *);
extern s32 memcmp_0002cc90(void *, void *, s32);
extern s32 func_00046694(s32);
extern void func_0005c090(s32, s32);
extern void func_00019e10(void);
extern void *resource_free(void *);

static inline void trim_name(s32 length, u8 *text)
{
    s8 buffer[24];
    s32 seen, i;
    u8 *start;
    bzero(buffer, sizeof(buffer));
    seen = 0;
    /* The separate end tests keep the backwards scan indexed in KMC. */
    i = length - 1;
    if (i >= 0) {
        for (;;) {
            u8 *at = text + i;
            if (!seen && *at == ' ') {
                *at = 0;
                if (--i >= 0) {
                    continue;
                }
                break;
            }
            seen++;
            if (--i < 0) {
                break;
            }
        }
    }
    if (text[0] == 0) {
        bcopy(D_801951AC + 0x34, text, length + 1);
    } else {
        u8 *cursor = text;
        start = text;
        seen = 0;
        for (i = 0; i < length; i++, cursor++) {
            if (seen == 0 && *cursor != ' ') {
                start = cursor;
                seen = 1;
            }
        }
        strcpy_0002c950(buffer, (s8 *)start);
        strcpy_0002c950((s8 *)(D_801951AC + 0x5C), buffer);
    }
    text[length] = 0;
}

static inline s32 select_exit(void)
{
    s32 i, found, selection;
    selection = 1;
    if (D_801939D1 == 1 && D_801936AB == 0) {
        found = 0;
        for (i = 0; i < 2; i++) {
            if (!memcmp_0002cc90(D_801A1910[i], D_801951AC + 0x5C, 8)) {
                found++;
                break;
            }
        }
        if (found) {
            selection = i + 2;
        }
    }
    return selection;
}

s32 func_00071744(void)
{
    s32 selection;
    (D_801951AC + D_801951AC[0x76])[0x5C] = 0;
    trim_name(D_801951AC[0x76], D_801951AC + 0x5C);
    switch (D_801939D1) {
    case 0:
        bcopy(D_801951AC + 0x5C, D_80196A58, D_801951AC[0x76] + 1);
        break;
    case 1:
    case 3:
        bcopy(D_801951AC + 0x5C, g_player_character_records[D_801939D4].record.name, D_801951AC[0x76] + 1);
        break;
    case 2:
        break;
    }
    if (func_00046694(0x20)) {
        s32 option, i, found;
        option = 0;
        if (D_801939D1 == 3) {
            found = 0;
            for (i = 0; i < 3; i++) {
                if (!memcmp_0002cc90(D_801A1904[i], D_801951AC + 0x5C, strlen(D_801A1904[i]) + 1)) {
                    found++;
                    break;
                }
            }
            if (found) {
                option = i + 1;
            }
        }

        if (option) {
            switch (option) {
            case 1:
                func_0005c090(0x1C, 1);
                func_0005c090(0x1F, 1);
                func_0005c090(0x20, 1);
                break;
            case 2:
                func_0005c090(0x1C, 1);
                D_80196AE9 = 1;
                break;
            case 3:
                func_0005c090(0x1C, 0);
                func_0005c090(0x1F, 0);
                func_0005c090(0x20, 0);
                break;
            }
        }
    }
    selection = select_exit();
    if (selection == 3) {
        *(s16 *)D_801951AC = 101;
        selection = 0;
    } else {
        if (selection != 1) {
            func_0003fd74(&g_bgm_sound_channel, 1);
        }
        func_00019e10();
        resource_free(*(void **)(D_801951AC + 0x30));
        resource_free(*(void **)(D_801951AC + 0x2C));
        resource_free(*(void **)(D_801951AC + 0x28));
        resource_free(*(void **)(D_801951AC + 0x24));
        resource_free(D_801951AC);
        D_801951AC = 0;
    }
    return selection;
}
