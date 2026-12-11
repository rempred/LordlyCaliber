#include "game/cold_boot_071280.h"
#include "common/types.h"
#include "common/bcopy.h"
#include "game/character_record.h"

typedef struct {
    u16 year;
    u8 month, day;
} CalendarDate;
typedef struct {
    u16 *text;
    s32 last_row;
} TextPage;
extern TextPage D_801A2C50[];
extern const u16 D_801A1B68[];
extern u16 D_80193BF8[];
extern u8 *D_801951AC;
extern u8 D_801936AB, D_801939D4, D_801939D1;
extern s8 D_80196A58[];
extern void *__builtin_memcpy(void *, const void *, u32);
extern void func_00051cc0(void);
extern void *resource_alloc(u32);
extern void *resource_load_decompressed(u32);
extern s32 strlen(const s8 *);
extern s8 *strcpy_0002c950(s8 *, s8 *);
extern void calendar_gregorian_to_game_date(CalendarDate *);

typedef struct {
    u8 pad[0x70];
    u8 page, pad71[5], length, byte77, byte78, pad79[3];
    s32 word7C, pad80[2], word88;
    s8 delta;
    u8 pad8D[3];
    s32 word90, word94, word98, word9C, wordA0, wordA4;
} PageState;

#define STATE(type, offset) (*(type *)(D_801951AC + (offset)))

static inline u16 *page_text(u16 *cursor, s32 page)
{
    u16 code = *cursor;
    u8 remaining = page - 1;
    while (code != 0x8197) {
        if (code == 0) {
            cursor++;
            remaining--;
        }
        if (remaining == 0) {
            return cursor;
        }
        code = *++cursor;
    }
    return STATE(u16 *, 0x2C);
}

void func_00071344(void)
{
    s32 i, padding;

    func_00051cc0();
    D_801951AC = resource_alloc(0xB0);
    {
        s16 *fields = (s16 *)D_801951AC;
        fields[0] = 0;
        fields[13] = 0;
    }
    STATE(void *, 0x24) = resource_load_decompressed(0x01DEDD82);
    STATE(void *, 0x28) = resource_load_decompressed(0x01E355F4);
    STATE(void *, 0x2C) = resource_load_decompressed(0x01E382D2);
    STATE(void *, 0x30) = resource_load_decompressed(0x01E399EC);
    for (i = 0; i < 6; i++) {
        D_801A2C50[i].text = page_text(STATE(u16 *, 0x30), i + 1);
        D_801A2C50[i].last_row = (u32)strlen((s8 *)D_801A2C50[i].text) / 20 - 1;
    }
    D_801A2C50[2].last_row = 8;
    D_801951AC[0x70] = 2;
    D_801951AC[0x72] = D_801951AC[0x73] = 0;
    D_801951AC[0x74] = 0;
    {
        PageState *state = (PageState *)D_801951AC;
        state->word7C = 0;
        state->word94 = 5;
        state->word98 = D_801A2C50[state->page].last_row;
        state->length = 11;
    }
    {
        PageState *state = (PageState *)D_801951AC;
        state->byte78 = state->byte77 = 1;
        state->word90 = -1;
        state->wordA0 = state->word9C = 5;
    }
    D_801951AC[4] = 0;
    D_801951AC[0x75] = 0;
    {
        PageState *state = (PageState *)D_801951AC;
        state->delta = -8;
        state->wordA4 = 0;
    }
    STATE(s32, 0x88) = 255 + STATE(s8, 0x8C);
    switch (D_801939D1) {
    case 0:
        D_801951AC[0x76] = 12;
        strcpy_0002c950((s8 *)(D_801951AC + 0x5C), D_80196A58);
        bcopy(D_80196A58, D_801951AC + 0x34, D_801951AC[0x76] + 1);
        break;
    case 1:
        if (!D_801936AB) {
            D_801939D4 = 1;
            __builtin_memcpy(D_80193BF8, D_801A1B68, 7);
        }
        /* Fall through to the selected character. */
    case 3:
        bcopy(g_player_character_records[D_801939D4].record.name, D_801951AC + 0x5C, 17);
        bcopy(D_801951AC + 0x5C, D_801951AC + 0x34, D_801951AC[0x76] + 1);
        break;
    case 2:
        D_801951AC[0xAA] = 7;
        D_801951AC[0xAB] = 25;
        bcopy(D_801951AC + 0xA8, D_801951AC + 0xAC, 4);
        calendar_gregorian_to_game_date((CalendarDate *)(D_801951AC + 0xAC));
        D_801951AC[0x75] = 1;
        STATE(s16, 0) = 10;
        break;
    }
    padding = 0;
    for (i = 0; i < D_801951AC[0x76]; i++) {
        padding += (D_801951AC + i)[0x5C] == 0;
        if (padding) {
            (D_801951AC + i)[0x5C] = ' ';
        }
    }
    (D_801951AC + D_801951AC[0x76])[0x5C] = 0;
}
