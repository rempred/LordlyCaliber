/*
 * Read a roster template and match gear overrides to class equipment slots.
 * Create the staged members and optionally form a player squad.
 */
#include "common/bcopy.h"
#include "game/boot_archive_record.h"


/* Offsets describe the observed scratch storage. Record walks use the
 * complete object view so they preserve overlap with adjacent temporary fields. */
typedef struct ScenarioRecordScratch {
    u8 staged[0x28];
    u16 selected[4];
    u8 source_record[0x23];
    u8 gap_53[5];
    ResourceArchiveInput first;
    ResourceArchiveRequest second;
    u8 gap_78[7];
    u8 apply_flag;
} ScenarioRecordScratch;

extern ResourceArchiveTemplate D_801D7C78;
extern u16 D_80187C42[][36];
extern u16 D_80187C44[][36];
extern u16 D_80187C46[][36];
extern u16 D_80187C48[][36];
extern void *resource_dma_read(void *destination, u32 key);
extern u32 resource_read_header_size(u32 key);
extern void *resource_free(void *resource);
#include "game/boot_memory_copy.h"
extern u8 equipment_get_category(s32 selector);
extern u32 func_00249290(u16 class_id, u16 *equipment_overrides, s8 level_offset, u8 apply_extra_setup);
extern s32 func_002488D0(u8 *staged, u32 selector);

/* Stage character-template members and build each persistent row. */
s32 func_00249A14(s32 record_index, s32 option, u8 apply_flag)
{
    ScenarioRecordScratch scratch;
    u32 *link;
    u32 inner_key;
    s32 group, member;
    s32 retained_option;
    u8 slot_count;

    scratch.first = D_801D7C78.input;
    scratch.second = D_801D7C78.request;
    scratch.apply_flag = apply_flag;
    retained_option = option;

    link = (u32 *)resource_dma_read(0, 0x021AE74C);
    inner_key = *link;
    resource_free(link);
    scratch.first.size = resource_read_header_size(inner_key);
    scratch.first.buffer = (u8 *)resource_dma_read(0, inner_key);
    scratch.second.record_index = 0;
    boot_resource_archive_load_many(&scratch.first, &scratch.second, 1);
    group = 0;
    resource_free(scratch.first.buffer);

    memcpy_aligned(scratch.source_record,
                   scratch.second.buffer + record_index * 0x23, 0x23);
    slot_count = 1;
    resource_free(scratch.second.buffer);
    bzero(scratch.staged, 0x28);

    scratch.staged[0] = scratch.source_record[0];
    scratch.staged[2] = scratch.source_record[1];
    *(u16 *)(scratch.staged + 4) =
        (scratch.source_record[2] << 8) + scratch.source_record[3];
    *(u16 *)(scratch.staged + 6) =
        (scratch.source_record[4] << 8) + scratch.source_record[5];
    scratch.staged[1] = scratch.source_record[6];

    for (; (u8)group < 2; group++) {
        member = 0;
        while ((u8)member < 3) {
            if (scratch.source_record[13 + (u8)group * 9 + (u8)member] != 0) {
                u8 *slot = (u8 *)&scratch + ((u8)slot_count * 8);
                slot[0] = scratch.source_record[7 + (u8)group * 9];
                slot[2] = scratch.source_record[8 + (u8)group * 9];
                *(u16 *)(slot + 4) =
                    (scratch.source_record[9 + (u8)group * 9] << 8) +
                    scratch.source_record[10 + (u8)group * 9];
                *(u16 *)(slot + 6) =
                    (scratch.source_record[11 + (u8)group * 9] << 8) +
                    scratch.source_record[12 + (u8)group * 9];
                slot_count++;
                slot[1] = scratch.source_record[13 + (u8)group * 9 + (u8)member];
            }
            member++;
        }
    }

    /* Crossed reuse retains the two real counter lifetimes and loop layout. */
    member = 0;
    if ((u8)slot_count != 0) {
        do {
            bzero(scratch.selected, 8);
            group = 0;
            while ((u8)group < 2) {
                u8 *slot = (u8 *)&scratch + ((u8)member * 8);
                u8 equipment_category = equipment_get_category(*(u16 *)(slot + 4 + (u8)group * 2));
                u8 class_id = slot[0];
                s32 match;
                u8 index;
                if (equipment_get_category(D_80187C42[class_id][0]) == equipment_category) {
                    match = 1;
                } else if (equipment_get_category(D_80187C44[class_id][0]) == equipment_category) {
                    match = 2;
                } else if (equipment_get_category(D_80187C46[class_id][0]) == equipment_category) {
                    match = 3;
                } else {
                    /* Keep the final probe in the word-sized result before
                     * narrowing the selected index. This preserves the pinned
                     * compiler's branch and delay-slot ordering. */
                    match = equipment_get_category(D_80187C48[class_id][0]);
                    if (match == equipment_category) {
                        match = 4;
                    } else {
                        match = 0;
                    }
                }
                index = match;
                if (index != 0) {
                    scratch.selected[index - 1] = *(u16 *)(slot + 4 + (u8)group * 2);
                }
                group++;
            }
            {
                u8 *slot = (u8 *)&scratch + ((u8)member * 8);
                slot[0] = func_00249290(slot[0], scratch.selected,
                                      (s8)slot[2], (u8)retained_option);
            }
            member++;
        } while ((u8)member < (u8)slot_count);
    }

    if (scratch.apply_flag != 0) {
        func_002488D0(scratch.staged, 0xFF);
    }
    return 0;
}
