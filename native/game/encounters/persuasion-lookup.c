/* Compiled C replacement for func_00214750 (persuasion starting-score lookup).
 * Reads the resource key from the LCPERS02 footer at ownerAddress + 300,
 * loads the relocated persuasion table via resource_dma_read, and looks up
 * table[leaderRow[leader] + memberGroup[target]]. */
#include "common/types.h"

extern void *resource_dma_read(void *buffer, u32 key);
extern void *resource_free(void *pointer);
extern const u32 lc_persuasion_key;

typedef struct {
    u32 header[4];
    u8 member_group[256];
    u16 leader_row[256];
} PersuasionTable;

int func_00214750(int leader, int target)
{
    PersuasionTable *data;
    int group;
    int row;
    int score;

    if (!leader || (u32)leader >= 256 || (u32)target >= 256) {
        return 0;
    }
    data = resource_dma_read(0, lc_persuasion_key);
    if (!data) {
        return 0;
    }
    group = data->member_group[target];
    row = data->leader_row[leader];
    score = ((const u8 *)data)[row + group];
    resource_free(data);
    return score;
}
