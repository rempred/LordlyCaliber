#ifndef OB64_GAME_MAP_UNIT_H
#define OB64_GAME_MAP_UNIT_H

#include "common/types.h"

#define MAP_UNIT_FLAG_ACTIVE          0x00000001U
#define MAP_UNIT_FLAG_PLAYER          0x00000008U
#define MAP_UNIT_FLAG_WAKEABLE        0x00000010U
#define MAP_UNIT_FLAG_LEGION_FOLLOWER 0x00000040U
#define MAP_UNIT_FLAG_LEGION_ANCHOR   0x00000080U
#define MAP_UNIT_FLAG_NO_DORMANT      0x00001000U
#define MAP_UNIT_FLAG_FORCE_PATTERN_0 0x00004000U
#define MAP_UNIT_FLAG_CLASH_ALT       0x00020000U
#define MAP_UNIT_FLAG_MOVING          0x00040000U
#define MAP_UNIT_FLAG_HAS_DEST        0x00800000U
#define MAP_UNIT_FLAG_CLASH_MARK_LO   0x01000000U
#define MAP_UNIT_FLAG_PATH_B_SKIP     0x08000000U
#define MAP_UNIT_FLAG_WAKE_REQUEST    0x20000000U
#define MAP_UNIT_FLAG_CLASH_MARK_HI   0x80000000U

typedef struct MapUnit {
    u32 flags;              /* +0x00 */
    u8 squad_index;         /* +0x04 */
    u8 pad_05[3];           /* +0x05 */
    float pos[3];           /* +0x08 */
    s32 map_cell;           /* +0x14 */
    float angle;            /* +0x18 */
    float target_angle;     /* +0x1C */
    u8 field_20;            /* +0x20 */
    u8 pad_21[3];           /* +0x21 */
    u32 word_24;            /* +0x24 */
    float waypoint_pos[3];  /* +0x28 */
    float floats_34[6];     /* +0x34 */
    float dest_pos[3];      /* +0x4C */
    u32 words_58[3];        /* +0x58 */
    s32 home_tile;          /* +0x64 */
    u32 runtime_68;         /* +0x68 */
    u32 word_6c;            /* +0x6C */
    s32 unit_kind;          /* +0x70 */
    s32 location;           /* +0x74: site/location or selector index (-1 = none) */
    u32 word_78;            /* +0x78 */
    u32 words_7c[5];        /* +0x7C */
    u8 bytes_90[3];         /* +0x90 */
    u8 pad_93;              /* +0x93 */
    float float_94;         /* +0x94 */
    u8 byte_98;             /* +0x98 */
    u8 pad_99[3];           /* +0x99 */
    float float_9c;         /* +0x9C */
    u32 runtime_a0[3];      /* +0xA0 */
    float floats_ac[2];     /* +0xAC */
    u8 bytes_b4[2];         /* +0xB4 */
    u16 half_b6;            /* +0xB6 */
    u8 bytes_b8[2];         /* +0xB8 */
    u8 eset_node_id;        /* +0xBA */
    u8 bytes_bb[5];         /* +0xBB */
} MapUnit;

typedef char MapUnit_size[(sizeof(MapUnit) == 0xC0) ? 1 : -1];

extern MapUnit *g_map_unit_ptrs[];
extern s32 g_map_unit_active_count;

int stage_check_active_legion_support(MapUnit *unit, float *separation);

#endif
