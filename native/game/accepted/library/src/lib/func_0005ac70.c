#include "game/character_record.h"

typedef struct { u8 rows[8][6]; } PackedRows;
typedef struct { u8 rows[3][6]; } ByteRows;
extern const PackedRows D_80190EB8;
extern const ByteRows D_80190EE8;
extern const u32 D_80190EFC[];
extern u32 D_80196A58[];
extern u8 D_80196AA7[];
extern u8 D_801939D0, D_801939D1, D_801939D7, D_80196A9A;
extern u8 D_80196AA5, D_80196AA6, D_801936AB, D_801936A7;
extern u8 D_80190F80[], D_80190F81, D_80193C09, D_80193C0A, D_80193C2C, D_80197711;
extern u8 D_801971F0[], D_801969B8[], D_80196B00[], D_80193AB0[], D_801977D8[], D_80197710[];
extern u16 D_80196A9C[4], D_80196A9E, D_80196AA0, D_80196AA2, D_80196A70, D_80190F82;
extern u8 *D_80193A8C;
extern u32 D_80196A6C;
extern void func_80093380(void *destination, u32 bytes);
extern void *__builtin_memcpy(void *, const void *, u32);

void func_0005ac70(void)
{
    PackedRows packed = D_80190EB8;
    ByteRows bytes = D_80190EE8;
    s32 row, col, output;
    D_801939D0 = 0;
    D_801939D1 = 1;
    D_801939D7 = 0;
    D_80193A8C = 0;
    func_80093380(D_80196A58, 0x94);
    __builtin_memcpy(D_80196A58, D_80190EFC, 13);
    D_80196A6C = 1000;
    D_80196A9C[0] = 0xa4;
    D_80196A9E = 0x46;
    D_80196AA0 = 0xbc;
    D_80196A70 = 0;
    D_80196A9A = 0;
    D_80196AA2 = 0xa6;
    D_80196AA5 = 0;
    D_80196AA6 = 0;
    D_801936AB = 0;
    D_801936A7 = 0;
    output = 0;
    for (row = 0; row < 3; row++) {
        for (col = 0; col < 6; col++) {
            ((u8 *)D_80196A58)[0x7f + output++] = bytes.rows[row][col];
        }
    }
    output = 0;
    for (row = 0; row < 8; row++) {
        for (col = 0; col < 6; col += 2) {
            D_80196AA7[output++] = packed.rows[row][col] | (packed.rows[row][col + 1] << 4);
        }
    }
    func_80093380(D_80193BC0, 0x15e0);
    func_80093380(D_801971F0, 0x4e2);
    func_80093380(D_801969B8, 0x6e);
    func_80093380(D_80190F80, 0x16c);
    func_80093380(D_80196B00, 0x458);
    func_80093380(D_80193AB0, 10);
    func_80093380(D_801977D8, 0x1e);
    func_80093380(D_80197710, 0x64);
    D_80193BC0[0].record.secondary_class_id = 1;
    D_80193BC0[0].record.primary_class_id = 1;
    func_0004501C(&D_80193BC0[0].record, 3);
    D_80190F81 = 60;
    D_80190F80[0] = 60;
    D_80193C09 = 81;
    D_80193C0A = 81;
    D_80193C2C = 1;
    D_80197711 = 1;
    D_80190F82 = D_80193BC0[0].record.max_hp;
}
