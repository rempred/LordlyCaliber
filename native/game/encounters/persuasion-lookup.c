/* Compiled C replacement for func_00214750 (persuasion starting-score lookup).
 * Reads the resource key from the LCPERS02 footer at ownerAddress + 300,
 * loads the relocated persuasion table via func_0002dfb8, and looks up
 * table[leaderRow[leader] + memberGroup[target]]. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

extern void *func_0002dfb8(void *buffer, u32 key);
extern void *resource_free(void *pointer);
extern const u32 lc_persuasion_key;

int func_00214750(int leader, int target)
{
    u8 *data;
    int group;
    int row;
    int score;

    if (!leader || (u32)leader >= 256 || (u32)target >= 256) {
        return 0;
    }
    data = (u8 *)func_0002dfb8(0, lc_persuasion_key);
    if (!data) {
        return 0;
    }
    group = data[16 + target];
    row = ((u16 *)(data + 272))[leader];
    score = data[row + group];
    resource_free(data);
    return score;
}
