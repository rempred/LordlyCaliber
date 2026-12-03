#include "common/types.h"

/* Field suffixes are byte offsets within each layout. */

typedef struct {
    u32 word_00;
    u32 word_04;
    u32 word_08;
    u32 word_0c;
    u32 word_10;
    u32 word_14;
    u32 word_18;
    u32 word_1c;
    u32 word_20;
    u32 word_24;
    u32 word_28;
    u32 word_2c;
    u32 word_30;
    u32 word_34;
    u32 word_38;
    u32 word_3c;
    float float_40;
    float float_44;
    float float_48;
    float float_4c;
    float float_50;
    float float_54;
    float float_58;
    float float_5c;
    float float_60;
    float float_64;
    float float_68;
    float float_6c;
    float float_70;
    float float_74;
    float float_78;
    float float_7c;
    float float_80;
    float float_84;
    float float_88;
    float float_8c;
    float float_90;
    u16 half_94;
    u8 byte_96;
    u8 byte_97;
    u8 byte_98;
    u8 byte_99;
    u8 byte_9a;
    u8 byte_9b;
    u8 byte_9c;
    u8 byte_9d;
    u8 byte_9e;
    u8 byte_9f;
    u8 byte_a0;
    u8 byte_a1;
    u8 byte_a2;
    u8 byte_a3;
    u8 byte_a4;
    u8 byte_a5;
    u8 pad_a6[2];
} SuspendRecord;

typedef struct {
    u32 word_00;
    u8 byte_04;
    u8 pad_05[3];
    float float_08;
    float float_0c;
    float float_10;
    u32 word_14;
    float float_18;
    float float_1c;
    u8 byte_20;
    u8 pad_21[3];
    u32 word_24;
    float float_28;
    float float_2c;
    float float_30;
    float float_34;
    float float_38;
    float float_3c;
    float float_40;
    float float_44;
    float float_48;
    float float_4c;
    float float_50;
    float float_54;
    u32 word_58;
    u32 word_5c;
    u32 word_60;
    u32 word_64;
    u32 word_68;
    u32 word_6c;
    u32 word_70;
    u32 word_74;
    u32 word_78;
    u32 word_7c;
    u32 word_80;
    u32 word_84;
    u32 word_88;
    u32 word_8c;
    u8 byte_90;
    u8 byte_91;
    u8 byte_92;
    u8 pad_93[1];
    float float_94;
    u8 byte_98;
    u8 pad_99[3];
    float float_9c;
    u32 word_a0;
    u32 word_a4;
    u32 word_a8;
    float float_ac;
    float float_b0;
    u8 byte_b4;
    u8 byte_b5;
    u16 half_b6;
    u8 byte_b8;
    u8 byte_b9;
    u8 byte_ba;
    u8 byte_bb;
    u8 byte_bc;
    u8 byte_bd;
    u8 byte_be;
    u8 byte_bf;
} ResidentRecord;

typedef struct {
    u8 byte_00;
    u8 pad_01[3];
    float float_04;
    float float_08;
    float float_0c;
    float float_10;
    float float_14;
    u32 word_18;
    u32 word_1c;
    u32 word_20;
    u32 word_24;
    float float_28;
    float float_2c;
    float float_30;
    float float_34;
    float float_38;
    float float_3c;
    float float_40;
    float float_44;
    float float_48;
    float float_4c;
    u32 word_50;
    u32 word_54;
    u32 word_58;
    u32 word_5c;
    u32 word_60;
    u32 word_64;
    u32 word_68;
    u32 word_6c;
    u32 word_70;
    u32 word_74;
    u8 byte_78;
    u8 byte_79;
    u8 byte_7a;
    u8 byte_7b;
    u8 byte_7c;
    u8 byte_7d;
    u8 byte_7e;
    u8 byte_7f;
    u8 byte_80;
    u8 byte_81;
    u8 byte_82;
    u8 byte_83;
    u8 byte_84;
    u8 byte_85;
    u8 byte_86;
    u8 byte_87;
    u8 byte_88;
    u8 rows_89[16][10];
    u8 pad_129[1];
} State36E8;
/* The resident bulk-copy view also starts at 0x801936E8. */
extern State36E8 suspend_state_801936E8;

typedef struct {
    u16 half_00;
    u16 half_02;
    u8 rows_04[16][18];
} State3812;
extern State3812 D_80193812;

typedef struct {
    u8 byte_00;
    u8 byte_01;
    u8 byte_02;
    u8 byte_03;
    u8 byte_04;
    u8 pad_05[1];
    u16 halves_06[16];
    u8 bytes_26[16];
    u8 bytes_36[16];
    u8 bytes_46[16];
} State3936;
extern State3936 D_80193936;

typedef struct {
    u8 byte_00;
    u8 byte_01;
    u8 byte_02;
    u8 byte_03;
    u8 byte_04;
    u8 bytes_05[8];
    u8 pad_0d[1];
    u16 halves_0e[8];
    u8 bytes_1e[8];
    u8 byte_26;
    u8 pad_27[1];
    u16 half_28;
    u8 byte_2a;
    u8 byte_2b;
} State398C;
extern State398C D_8019398C;

typedef struct {
    u16 halves_00[6];
    u8 byte_0c;
    u8 pad_0d[3];
} State39B8;
extern State39B8 D_801939B8;

typedef struct {
    u16 header[20];
    SuspendRecord records[50];
    u8 byte_20f8;
    u8 pad_20f9[3];
    float float_20fc;
    float float_2100;
    float float_2104;
    float float_2108;
    float float_210c;
    u32 word_2110;
    u32 word_2114;
    float float_2118;
    float float_211c;
    float float_2120;
    float float_2124;
    float float_2128;
    float float_212c;
    float float_2130;
    float float_2134;
    float float_2138;
    float float_213c;
    u32 word_2140;
    u32 word_2144;
    u32 word_2148;
    u32 word_214c;
    u32 word_2150;
    u32 word_2154;
    u32 word_2158;
    u32 word_215c;
    u32 word_2160;
    u32 word_2164;
    u8 byte_2168;
    u8 byte_2169;
    u8 byte_216a;
    u8 byte_216b;
    u8 byte_216c;
    u8 byte_216d;
    u8 byte_216e;
    u8 byte_216f;
    u8 byte_2170;
    u8 byte_2171;
    u8 byte_2172;
    u8 byte_2173;
    u8 byte_2174;
    u8 byte_2175;
    u8 byte_2176;
    u8 byte_2177;
    u8 byte_2178;
    u8 rows_2179[16][10];
    u8 pad_2219[1];
    u16 half_221a;
    u16 half_221c;
    u8 rows_221e[16][18];
    u8 byte_233e;
    u8 byte_233f;
    u8 byte_2340;
    u8 byte_2341;
    u8 byte_2342;
    u8 pad_2343[1];
    u16 halves_2344[16];
    u8 bytes_2364[16];
    u8 bytes_2374[16];
    u8 bytes_2384[16];
    u8 byte_2394;
    u8 byte_2395;
    u8 byte_2396;
    u8 byte_2397;
    u8 bytes_2398[8];
    u16 halves_23a0[8];
    u8 bytes_23b0[8];
    u8 byte_23b8;
    u8 pad_23b9[1];
    u16 half_23ba;
    u8 byte_23bc;
    u8 byte_23bd;
    u8 byte_23be;
    u8 pad_23bf[1];
    u16 halves_23c0[6];
} SuspendPayload;

/* The 0x2580-byte bulk-copy view covers these same 50 records. */
extern ResidentRecord suspend_records_801910F0[50];

extern u16 D_801936B8[20];

extern s32 D_80186FF0;
extern s32 D_801951A8;

void func_0005b008(void *buffer)
{
    SuspendPayload *payload = buffer;
    s32 i;
    s32 j;

    D_80186FF0 = -1;
    D_801951A8 = 50;
    D_8019398C.byte_04 = 1;

    for (i = 0; i < 20; ++i)
        D_801936B8[i] = payload->header[i];

    for (i = 0; i < 50; ++i) {
        suspend_records_801910F0[i].word_00 = payload->records[i].word_00;
        suspend_records_801910F0[i].word_78 = payload->records[i].word_04;
        suspend_records_801910F0[i].word_14 = payload->records[i].word_08;
        suspend_records_801910F0[i].word_24 = payload->records[i].word_0c;
        suspend_records_801910F0[i].word_58 = payload->records[i].word_10;
        suspend_records_801910F0[i].word_5c = payload->records[i].word_14;
        suspend_records_801910F0[i].word_60 = payload->records[i].word_18;
        suspend_records_801910F0[i].word_64 = payload->records[i].word_1c;
        suspend_records_801910F0[i].word_6c = payload->records[i].word_20;
        suspend_records_801910F0[i].word_70 = payload->records[i].word_24;
        suspend_records_801910F0[i].word_74 = payload->records[i].word_28;
        suspend_records_801910F0[i].word_7c = payload->records[i].word_2c;
        suspend_records_801910F0[i].word_80 = payload->records[i].word_30;
        suspend_records_801910F0[i].word_84 = payload->records[i].word_34;
        suspend_records_801910F0[i].word_88 = payload->records[i].word_38;
        suspend_records_801910F0[i].word_8c = payload->records[i].word_3c;
        suspend_records_801910F0[i].float_08 = payload->records[i].float_40;
        suspend_records_801910F0[i].float_0c = payload->records[i].float_44;
        suspend_records_801910F0[i].float_10 = payload->records[i].float_48;
        suspend_records_801910F0[i].float_18 = payload->records[i].float_4c;
        suspend_records_801910F0[i].float_1c = payload->records[i].float_50;
        suspend_records_801910F0[i].float_28 = payload->records[i].float_54;
        suspend_records_801910F0[i].float_2c = payload->records[i].float_58;
        suspend_records_801910F0[i].float_30 = payload->records[i].float_5c;
        suspend_records_801910F0[i].float_34 = payload->records[i].float_60;
        suspend_records_801910F0[i].float_38 = payload->records[i].float_64;
        suspend_records_801910F0[i].float_3c = payload->records[i].float_68;
        suspend_records_801910F0[i].float_40 = payload->records[i].float_6c;
        suspend_records_801910F0[i].float_44 = payload->records[i].float_70;
        suspend_records_801910F0[i].float_48 = payload->records[i].float_74;
        suspend_records_801910F0[i].float_4c = payload->records[i].float_78;
        suspend_records_801910F0[i].float_50 = payload->records[i].float_7c;
        suspend_records_801910F0[i].float_54 = payload->records[i].float_80;
        suspend_records_801910F0[i].float_94 = payload->records[i].float_84;
        suspend_records_801910F0[i].float_9c = payload->records[i].float_88;
        suspend_records_801910F0[i].float_ac = payload->records[i].float_8c;
        suspend_records_801910F0[i].float_b0 = payload->records[i].float_90;
        suspend_records_801910F0[i].half_b6 = payload->records[i].half_94;
        suspend_records_801910F0[i].byte_04 = payload->records[i].byte_96;
        suspend_records_801910F0[i].byte_20 = payload->records[i].byte_97;
        suspend_records_801910F0[i].byte_90 = payload->records[i].byte_98;
        suspend_records_801910F0[i].byte_91 = payload->records[i].byte_99;
        suspend_records_801910F0[i].byte_92 = payload->records[i].byte_9a;
        suspend_records_801910F0[i].byte_98 = payload->records[i].byte_9b;
        suspend_records_801910F0[i].byte_b4 = payload->records[i].byte_9c;
        suspend_records_801910F0[i].byte_b5 = payload->records[i].byte_9d;
        suspend_records_801910F0[i].byte_b8 = payload->records[i].byte_9e;
        suspend_records_801910F0[i].byte_b9 = payload->records[i].byte_9f;
        suspend_records_801910F0[i].byte_ba = payload->records[i].byte_a0;
        suspend_records_801910F0[i].byte_bb = payload->records[i].byte_a1;
        suspend_records_801910F0[i].byte_bc = payload->records[i].byte_a2;
        suspend_records_801910F0[i].byte_bd = payload->records[i].byte_a3;
        suspend_records_801910F0[i].byte_be = payload->records[i].byte_a4;
        suspend_records_801910F0[i].byte_bf = payload->records[i].byte_a5;
        suspend_records_801910F0[i].word_68 = 0;
        suspend_records_801910F0[i].word_a0 = 0;
        suspend_records_801910F0[i].word_a4 = 0;
        suspend_records_801910F0[i].word_a8 = 0;
    }

    suspend_state_801936E8.byte_00 = payload->byte_20f8;
    suspend_state_801936E8.float_04 = payload->float_20fc;
    suspend_state_801936E8.float_08 = payload->float_2100;
    suspend_state_801936E8.float_0c = payload->float_2104;
    suspend_state_801936E8.float_10 = payload->float_2108;
    suspend_state_801936E8.float_14 = payload->float_210c;
    suspend_state_801936E8.word_18 = payload->word_2110;
    suspend_state_801936E8.word_1c = payload->word_2114;
    suspend_state_801936E8.word_20 = 0;
    suspend_state_801936E8.word_24 = 0;
    suspend_state_801936E8.float_28 = payload->float_2118;
    suspend_state_801936E8.float_2c = payload->float_211c;
    suspend_state_801936E8.float_30 = payload->float_2120;
    suspend_state_801936E8.float_34 = payload->float_2124;
    suspend_state_801936E8.float_38 = payload->float_2128;
    suspend_state_801936E8.float_3c = payload->float_212c;
    suspend_state_801936E8.float_40 = payload->float_2130;
    suspend_state_801936E8.float_44 = payload->float_2134;
    suspend_state_801936E8.float_48 = payload->float_2138;
    suspend_state_801936E8.float_4c = payload->float_213c;
    suspend_state_801936E8.word_50 = payload->word_2140;
    suspend_state_801936E8.word_54 = payload->word_2144;
    suspend_state_801936E8.word_58 = payload->word_2148;
    suspend_state_801936E8.word_5c = payload->word_214c;
    suspend_state_801936E8.word_60 = payload->word_2150;
    suspend_state_801936E8.word_64 = payload->word_2154;
    suspend_state_801936E8.word_68 = payload->word_2158;
    suspend_state_801936E8.word_6c = payload->word_215c;
    suspend_state_801936E8.word_70 = payload->word_2160;
    suspend_state_801936E8.word_74 = payload->word_2164;
    suspend_state_801936E8.byte_78 = payload->byte_2168;
    suspend_state_801936E8.byte_79 = payload->byte_2169;
    suspend_state_801936E8.byte_7a = payload->byte_216a;
    suspend_state_801936E8.byte_7b = payload->byte_216b;
    suspend_state_801936E8.byte_7c = payload->byte_216c;
    suspend_state_801936E8.byte_7d = payload->byte_216d;
    suspend_state_801936E8.byte_7e = payload->byte_216e;
    suspend_state_801936E8.byte_7f = payload->byte_216f;
    suspend_state_801936E8.byte_80 = payload->byte_2170;
    suspend_state_801936E8.byte_81 = payload->byte_2171;
    suspend_state_801936E8.byte_82 = payload->byte_2172;
    suspend_state_801936E8.byte_83 = payload->byte_2173;
    suspend_state_801936E8.byte_84 = payload->byte_2174;
    suspend_state_801936E8.byte_85 = payload->byte_2175;
    suspend_state_801936E8.byte_86 = payload->byte_2176;
    suspend_state_801936E8.byte_87 = payload->byte_2177;
    suspend_state_801936E8.byte_88 = payload->byte_2178;

    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 10; ++j)
            suspend_state_801936E8.rows_89[i][j] = payload->rows_2179[i][j];
    }

    D_80193812.half_00 = payload->half_221a;
    D_80193812.half_02 = payload->half_221c;

    for (i = 0; i < 16; ++i) {
        for (j = 0; j < 18; ++j)
            D_80193812.rows_04[i][j] = payload->rows_221e[i][j];
    }

    D_80193936.byte_00 = payload->byte_233e;
    D_80193936.byte_01 = payload->byte_233f;
    D_80193936.byte_02 = payload->byte_2340;
    D_80193936.byte_03 = payload->byte_2341;
    D_80193936.byte_04 = payload->byte_2342;

    for (i = 0; i < 16; ++i) {
        D_80193936.halves_06[i] = payload->halves_2344[i];
        D_80193936.bytes_26[i] = payload->bytes_2364[i];
        D_80193936.bytes_36[i] = payload->bytes_2374[i];
        D_80193936.bytes_46[i] = payload->bytes_2384[i];
    }

    D_8019398C.byte_00 = payload->byte_2394;
    D_8019398C.byte_01 = payload->byte_2395;
    D_8019398C.byte_02 = payload->byte_2396;
    D_8019398C.byte_03 = payload->byte_2397;
    D_8019398C.byte_26 = payload->byte_23b8;
    D_8019398C.half_28 = payload->half_23ba;
    D_8019398C.byte_2a = payload->byte_23bc;
    D_8019398C.byte_2b = payload->byte_23bd;
    D_801939B8.byte_0c = payload->byte_23be;

    for (i = 0; i < 8; ++i) {
        D_8019398C.bytes_05[i] = payload->bytes_2398[i];
        D_8019398C.halves_0e[i] = payload->halves_23a0[i];
        D_8019398C.bytes_1e[i] = payload->bytes_23b0[i];
    }

    for (i = 0; i < 6; ++i) {
        D_801939B8.halves_00[i] = payload->halves_23c0[i];
    }

}
