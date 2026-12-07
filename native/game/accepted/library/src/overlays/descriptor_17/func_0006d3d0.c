#include "game/ovl_17_records.h"
#include "game/character_record.h"

typedef struct { u8 rows[3][6]; } ByteRows;
typedef struct { u8 rows[8][6]; } PackedRows;
extern const ByteRows D_8019C880;
extern const PackedRows D_8019C894;
extern u8 D_801939D0, D_801939D1;
extern u8 D_80196A58[], D_80196AA7[], D_80193AC0[];
extern u8 D_801971F0[], D_801969B8[], D_80190F80[], D_80196B00[];
extern u8 D_80193AB0[], D_801977D8[], D_80197710[];
void bzero(void *destination, unsigned int size);

void func_0006d3d0(void)
{
    ByteRows bytes;
    PackedRows packed;
    s32 row, col, output;

    D_801939D0 = 0;
    D_801939D1 = 0;
    bzero(D_80196A58, 0x94);
    bytes = D_8019C880;
    output = 0;
    for (row = 0; row < 3; row++) {
        for (col = 0; col < 6; col++) {
            D_80196A58[0x7f + output++] = bytes.rows[row][col];
        }
    }

    {
        s32 row, col, output;
        packed = D_8019C894;
        output = 0;
        for (row = 0; row < 8; row++) {
            for (col = 0; col < 6; col += 2) {
                D_80196AA7[output++] = packed.rows[row][col] | (packed.rows[row][col + 1] << 4);
            }
        }
    }
    bzero(D_80193BC0, 0x15e0);
    bzero(D_801971F0, 0x4e2);
    bzero(D_801969B8, 0x6e);
    bzero(D_80190F80, 0x16c);
    bzero(D_80196B00, 0x458);
    bzero(D_80193AC0, 0xa0);
    bzero(D_80193AB0, 10);
    bzero(D_801977D8, 0x1e);
    bzero(D_80197710, 0x64);
}
