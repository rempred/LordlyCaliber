#include "game/loader_scene.h"
#include "common/types.h"

typedef struct ResolutionRecord {
    u8 bytes[5];
} ResolutionRecord;

typedef int (*Comparator)(const void *, const void *);
void func_002101DC(void *base, int count, int size, Comparator compare);
int func_00239B84(const void *left, const void *right);
int func_00239B74(const void *left, const void *right);
int func_001F0F5C(const void *left, const void *right);
u8 func_00201538(int id);
int func_00210820(u8 *keys, int count);
int func_00210730(u8 *keys, int count);
int func_0021079C(u8 *keys, int count, u8 *mode);
void func_00023780(void *destination, u32 bytes);

/* Each mask routine takes a three-byte key buffer and its active count. */
static inline u8 *gather_eligible(ResolutionRecord *eligible, u8 *keys)
{
    keys[0] = eligible[0].bytes[2];
    keys[1] = eligible[1].bytes[2];
    keys[2] = eligible[2].bytes[2];
    return keys;
}

static inline u8 *gather_selected(ResolutionRecord *selected, u8 *keys)
{
    keys[0] = selected[0].bytes[1];
    keys[1] = selected[1].bytes[1];
    keys[2] = selected[2].bytes[1];
    return keys;
}

u8 func_002397D4(ResolutionRecord *records, u32 count, u8 *out_mode)
{
    ResolutionRecord eligible[3], selected[3];
    u8 keys[3], mode;
    u32 index, stage_count;
    u8 kept, mask, result, second_mask;

    for (index = 0; index < count; index++) {
        records[index].bytes[1] = func_0025FD00(records[index].bytes[0]);
        records[index].bytes[2] = func_00201538(records[index].bytes[0]);
        records[index].bytes[3] = 0;
        records[index].bytes[4] = index;
    }
    stage_count = 0;
    for (index = 0; index < count; index++) {
        u8 kind = records[index].bytes[2];
        if (((kind == 1) | (kind == 3)) || kind == 5) {
            eligible[stage_count++] = records[index];
        }
    }
    if (stage_count < 2) {
        return 0xFF;
    }
    func_002101DC(eligible, stage_count, sizeof(ResolutionRecord), func_00239B84);
    mask = func_00210820(gather_eligible(eligible, keys), stage_count);
    kept = 0;
    func_00023780(selected, sizeof(selected));
    for (index = 0; index < stage_count; index++) {
        if ((mask >> index) & 1) {
            selected[kept++] = eligible[index];
        }
    }
    if (kept < 2) {
        return 0xFF;
    }
    stage_count = kept;
    func_002101DC(selected, kept, sizeof(ResolutionRecord), func_00239B74);
    second_mask = func_00210730(gather_selected(selected, keys), stage_count);
    kept = 0;
    for (index = 0; index < stage_count; index++, second_mask >>= 1) {
        if (second_mask & 1) {
            keys[kept++] = selected[index].bytes[0];
            records[selected[index].bytes[4]].bytes[3] = 1;
        }
    }
    if (kept < 2) {
        return 0xFF;
    }
    func_002101DC(keys, kept, 1, func_001F0F5C);
    result = func_0021079C(keys, kept, &mode);
    if (out_mode) {
        *out_mode = mode;
    }
    return result;
}
