#ifndef OB64_GAME_ARMY_RECORDS_H
#define OB64_GAME_ARMY_RECORDS_H

#include "common/types.h"

#define SQUAD_RECORD_COUNT      30
#define SQUAD_MEMBER_SLOT_COUNT 5

typedef struct SquadRecord {
    u8 number;
    u8 flags;
    u8 members[5];
    u8 positions[5];
    u8 field_0C;
    u8 items[10];
    u8 field_17;
    u8 field_18;
} SquadRecord;

typedef struct LegionRecord {
    u8 number;
    u8 flags;
    u8 squads[5];
    u8 field_07;
    u8 formation;
    u8 move_type;
    u8 field_0A;
} LegionRecord;

typedef char SquadRecord_size[(sizeof(SquadRecord) == 0x19) ? 1 : -1];
typedef char LegionRecord_size[(sizeof(LegionRecord) == 0x0B) ? 1 : -1];

extern SquadRecord g_squad_records[];
extern LegionRecord g_legion_records[];
extern u8 g_army_squad_order[];
extern u8 g_army_legion_order[];

#endif
