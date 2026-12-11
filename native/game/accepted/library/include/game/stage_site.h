#ifndef OB64_GAME_STAGE_SITE_H
#define OB64_GAME_STAGE_SITE_H

#include "common/types.h"

/* Stage map site / stronghold record (0x24 bytes each at g_stage_site_records). */
typedef struct StageSiteRecord {
    u16 flags;       /* +0x00: bit 1 (0x02) liberated/active, bit 2 (0x04), bit 4 (0x10) */
    u8 rate;         /* +0x02: tax/preference byte (0xFF = default/unset) */
    u8 field_03;     /* +0x03 */
    u16 base;        /* +0x04: base value used in liberation income calculation */
    u8 field_06[0x1E]; /* +0x06..+0x23 */
} StageSiteRecord;

extern StageSiteRecord g_stage_site_records[];

#endif
