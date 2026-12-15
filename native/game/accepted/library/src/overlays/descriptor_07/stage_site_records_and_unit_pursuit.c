/*
 * Stronghold records, victory rewards and route pursuit on the stage map. SiteEntry
 * covers a full 0x24 byte row at D_801951B0. The g_stage_site_records view starts at
 * its flags (+0x1C), so metadata and size are the reward rate and base. D_801F1070
 * bounds both reward scans.
 *
 * To change soldier yield, tune the per site calculation below. For a different
 * reaction to capture, see func_0012FBB8 in stage_unit_and_site_services.c. Pursuit
 * uses the moving MapUnit's waypoint cursor and terrain row. Idle pursuit has a
 * separate range test in map_unit_avoidance_and_idle_pursuit.c.
 */

#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/map_unit.h"
#include "game/stage_map_command_data.h"
#include "game/stage_map_events.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"

typedef struct {
    u8 text[21];
    u8 count;
    u8 unk_16[2];
    u8 *members;
    u16 flags;
    u8 metadata;
    u8 unk_1F;
    u16 size;
    u16 unk_22;
} SiteEntry;

typedef float f32;

typedef struct RuntimeUnit RuntimeUnit;

extern u8 D_800E7AC5;
extern u8 D_8018F481;
extern u8 D_801F1038;
#include "game/stage_map_parameters.h"
extern u8 D_80196A38[];
static const u8 D_801EE7D0[32];
extern s32 D_801F1070;
static const double D_801EE7F0;
/* Selector byte at +0x33 and four-byte pointer entries share this bank.
 * Their observed addressing assigns no entry capacity. */
extern u8 g_scenario_resource_containers[];
extern u16 D_801F36D8[];

extern char *strncpy(char *, const char *, u32);
extern void *resource_alloc(u32);
extern void *resource_free(void *);
extern s32 func_0005c110(s32);
extern s32 stage_is_id_3f_to_42(void);
extern void func_001070F4(RuntimeUnit *unit);

#define SITE_AT(offset) ((SiteEntry *)((u32)D_801951B0 + (offset)))
#define SITE_MEMBERS(offset) (((volatile SiteEntry *)SITE_AT(offset))->members)
#define SITE_FROM_TAIL(tail) ((SiteEntry *)((tail) - 0x20))

/* === Stronghold records and occupants === */

/*
 * Read the site count on both paths. A zero refresh loads stage descriptors and site
 * data. A nonzero refresh replaces only the occupant lists and counts using the current
 * MapUnit locations.
 */
void stage_site_load_records_or_refresh_occupants(s32 refresh)
{
    u8 members[80];
    s32 index;
    s32 count;
    s32 unit_index;
    s32 offset;
    u32 copy_offset;
    u8 *descriptor_resource;
    volatile u8 *descriptor;
    u8 *records;
    u8 *destination;
    u8 *tail;
    u16 *flags;
    u8 *scan, *copy;
    MapUnit **units, **unit_table;
    u8 *buffer_start, *buffer_last;
    s32 record_id;
    u32 record_offset;
    s32 addend;
    s32 scenario, special;
    s32 limit;
    u32 context_offset;
    u8 *context, *record1, *record2, *old, *allocation, *end, *terminator_slot;
    s32 lo, hi, add_lo, add_hi;
    u32 high;
    u32 field_value;
    u8 member, metadata;

    /* The separate negation folds away after CSE, preserving the retail
     * base-first addition in KMC 2.7.2. Address sums below use target-width
     * integers for the same operand-order requirement. */
    context = &D_800E7AC5;
    context_offset = *context;
    context_offset <<= 2;
    context_offset = -context_offset;
    context = (u8 *)((u32)context - context_offset);
    /*
     * The selected resource holds its site count at +0x18. Six stages override that
     * word.
     */
    D_801F1070 = *(s32 *)(*(u8 **)(context - 0x35) + 0x18);
    scenario = D_8018F481;
    if ((scenario & 0xFF) == 0x27) {
        D_801F1070 = 3;
    } else if ((u32)(scenario - 0x2F) < 2 || (u32)(scenario - 0x3C) < 2) {
        D_801F1070 = 6;
    } else if ((scenario & 0xFF) == 0x33) {
        D_801F1070 = 4;
    }

    if (!refresh) {
        /*
         * The stage row selects a site descriptor. Selector zero
         * supplies the common bank of 28 byte records.
         */
        special = D_801E7E10[D_8018F481].site_descriptor;
        descriptor_resource = boot_command_stream_dispatch(0x021AF9F8, 2, -3, special);
        index = 0;
        destination = (u8 *)D_801951B0;
        records = boot_command_stream_dispatch(0x021AF9F8, 2, -3, 0);
        /* Skip one leading byte before the four byte entries. */
        descriptor_resource++;

        if (D_801F1070 > 0) {
            flags = &D_801951B0[0].flags;
            descriptor = descriptor_resource;
            /* Keep the tail cursor at the size field for KMC scheduling. */
            do {
                tail = (u8 *)D_801951B0 + 0x20;
record_loop:
                /* The high-byte qualifiers and ordinary low-byte reads keep
                 * KMC's retail load widening and addition forms. */
                /*
                 * Read two big endian halfwords. The first is a one based record ID,
                 * the second an addend for that record's flags.
                 */
                hi = descriptor[0];
                lo = ((u8 *)descriptor)[1];
                add_hi = descriptor[2];
                add_lo = ((u8 *)descriptor)[3];
                hi <<= 8;
                hi += lo;
                record_id = hi - 1;
                record_offset = (record_id & 0xFFFF) * 28;
                add_hi <<= 8;
                addend = add_hi + add_lo;
                strncpy((char *)destination,
                        (const char *)(records + (record_offset + 1)), 21);
                /*
                 * Preserve existing flags when D_801F1038 is set. Otherwise add the
                 * descriptor value to bytes 25 and 26 before testing flag 0x11.
                 */
                if (!D_801F1038 &&
                    (record1 = (u8 *)(record_offset + (u32)records),
                     high = record1[25],
                     SITE_FROM_TAIL(tail)->flags = high,
                     SITE_FROM_TAIL(tail)->flags = record1[26] + (high << 8) + addend,
                     func_0005c110(0x11))) {
                    /* Clear both side bits and give this site bit 0x02. */
                    *flags = (*flags & 0xFFF9) | 2;
                }
                destination += sizeof(SiteEntry);
                flags = (u16 *)((u8 *)flags + sizeof(SiteEntry));
                {
                    record2 = (u8 *)(((record_id & 0xFFFF) * 28) + (u32)records);
                    SITE_FROM_TAIL(tail)->count = 0;
                    SITE_FROM_TAIL(tail)->members = 0;
                    /*
                     * Read the raw rate from byte 24. For a rate other than 0xFF and a
                     * squad index below 30, func_0012FBB8 compares the low seven bits
                     * with the integer mean alignment of member IDs 1 through 98,
                     * defaulting to 50. The score adds a remainder from 0 through 7 and
                     * the high bit adjustment to the absolute gap.
                     */
                    metadata = record2[24];
                    descriptor += 4;
                    index++;
                    SITE_FROM_TAIL(tail)->metadata = metadata;
                    /*
                     * Bytes 22 and 23 form the unsigned base used by both reward
                     * functions.
                     */
                    field_value = record2[23] | (record2[22] << 8);
                    limit = D_801F1070;
                    SITE_FROM_TAIL(tail)->size = field_value;
                }
                tail += sizeof(SiteEntry);
                if (index < limit) {
                    goto record_loop;
                }
            } while (0);
        }
        boot_command_stream_resource_node_dispatch(0x021AF9F8, 2, -17);
        if (stage_is_id_3f_to_42()) {
            bzero(D_80196A38, 32);
        }
    } else {
        index = 0;
        if (D_801F1070 > 0) {
            unit_table = g_map_unit_ptrs;
            buffer_start = members;
            buffer_last = (u8 *)((u32)members - 1);
            offset = 0;
site_loop:
            {
                unit_index = 0;
                count = 0;
                /*
                 * Collect unit table indices in ascending order. Location alone selects
                 * each entry within the scan bound.
                 */
                if (g_map_unit_active_count > 0) {
                    units = unit_table;
                    scan = buffer_start;
                    do {
                        if ((*units)->location == index) {
                            /* KMC barrier: preserves counter/cursor register allocation. */
                            do {
                                *scan++ = unit_index;
                                count++;
                            } while (0);
                        }
                        unit_index++;
                        units++;
                    } while (unit_index < g_map_unit_active_count);
                }
                old = SITE_MEMBERS(offset);
                if (old) {
                    resource_free(old);
                    SITE_MEMBERS(offset) = 0;
                }
                /*
                 * Empty sites keep a null pointer. Nonempty lists need an extra byte
                 * for the 0xFF terminator, excluded from the stored count.
                 */
                if (count) {
                    SITE_AT(offset)->count = count;
                    allocation = resource_alloc(count + 1);
                    SITE_MEMBERS(offset) = allocation;
                    if (!allocation) {
                        /* The diagnostic does not skip the subsequent writes. */
                        func_00023940((const char *)D_801EE7D0);
                    }
                    /* A separate pointer keeps the terminator's lifetime out
                     * of the reverse-copy loop's pointer quantity. */
                    terminator_slot = SITE_MEMBERS(offset);
                    copy_offset = offset;
                    copy = (u8 *)((u32)count + (u32)buffer_last);
                    terminator_slot += count;
                    *terminator_slot = 0xFF;
                    /* Both cursors move backward, preserving the original order. */
                    do {
                        member = *copy;
                        copy = (u8 *)((u32)copy - 1);
                        end = (u8 *)((u32)count + (u32)SITE_MEMBERS(copy_offset));
                        count--;
                        end[-1] = member;
                    } while (count);
                    goto site_next;
                }
                /* KMC barrier: preserves site_loop register allocation weights. */
                do {
                    SITE_AT(offset)->count = 0;
                    SITE_MEMBERS(offset) = 0;
site_next:
                    index++;
                    offset += sizeof(SiteEntry);
                    if (index < D_801F1070) {
                        goto site_loop;
                    }
                } while (0);
            }
        }
    }
}

/* === Liberation and victory rewards === */

/*
 * Return the sum of unsigned bases for sites with bit 0x02 set. The victory code in
 * stage_map_events_and_outcomes.c multiplies this sum by the absolute gap between Chaos
 * Frame and 50. It divides the product by 25 below 50 or by 50 otherwise, then adds the
 * stage amount.
 */
s32 stage_site_sum_liberated_base(void) {
    s32 i;
    s32 sum = 0;
    for (i = 0; i < D_801F1070; i++) {
        /*
         * Both player takeover results set 0x02. In func_0012FBB8 a score of 31 or more
         * costs Chaos Frame. The penalty rises from 1 to 2, 3, 4 and 5 at scores 51,
         * 81, 111 and 141. Recapture clears 0x02 and calls
         * stage_site_penalize_chaos_frame for a separate loss of 2 unless rate is 0xFF.
         * Both adjustments clamp to 0 through 100.
         */
        if (((SiteEntry *)D_801951B0)[i].flags & 2) {
            sum += ((SiteEntry *)D_801951B0)[i].size;
        }
    }
    return sum;
}

/*
 * Return the low byte of the soldier total. Each site with 0x02 contributes at least
 * one, even with zero base or rate. No qualifying sites gives zero. Victory sets 0x02
 * on a found boss site before both sums and applies the pool limit of 200 later. Stage
 * 0x36 skips the grant.
 */
u8 stage_site_calc_bonus_soldiers(void)
{
    s32 site;
    s32 total = 0;

    for (site = 0; site < D_801F1070; site++) {
        if (g_stage_site_records[site].flags & 2) {
            float base, fraction;
            s32 rate, amount;

            base = g_stage_site_records[site].base;
            rate = g_stage_site_records[site].rate;
            /*
             * A raw 0xFF selects 50 here and bypasses capture scoring in func_0012FBB8.
             * Other rates use all seven low bits, including values above 100. The high
             * bit adds 40 to the capture score but has no weight in this reward.
             */
            if (rate == 0xFF) {
                fraction = 50.0f;
            } else {
                fraction = rate & 0x7F;
            }
            /*
             * Keep the float percentage step before multiplying by the double 0.01 and
             * truncating. A base of 600 at the default 50 gives 3.
             */
            fraction = base * (fraction / 100.0f);
            amount = (s32)(fraction * D_801EE7F0);
            /*
             * Apply the minimum per site before summing. The final byte conversion can
             * still wrap.
             */
            if (amount == 0) {
                amount = 1;
            }
            total += amount;
        }
    }
    return total;
}

/* === Pursuit during a route === */

/*
 * Search record's list at +0xA8, terminated by a signed index of -1. Return a list
 * position or -1. The terrain test covers the candidate's cell only. Path construction
 * happens separately.
 */
s32 map_unit_find_nearest_reachable_target(RuntimeUnit *record)
{
    MapUnit *unit = (MapUnit *)record;
    /* Keep the actual bank address calculation before the single list-base
       load. KMC schedules these genuine single-set inputs differently from
       the loop's walking pointer. */
    u32 selector = g_scenario_resource_containers[0x33];
    s32 field24 = ((s32)unit->word_24);
    u8 **entry = (u8 **)(g_scenario_resource_containers + selector * 4);
    s32 *list = ((s32 *)unit->runtime_a0[2]);
    u8 *lookup = *entry;
    u32 byte20 = unit->field_20;

    f32 minimum;
    s32 best;
    s32 position;
    s32 index;

    /*
     * Before the final waypoint, bound the search by squared XZ distance to the current
     * point. The cursor is one based and each XYZ spans 12 bytes.
     */
    if (field24 != byte20) {
        u32 offset = ((u32)field24 - 1) * 12;
        f32 dx = *(f32 *)((u32)unit + offset + 0x28) - unit->pos[0];
        f32 dz = *(f32 *)((u32)unit + offset + 0x30) - unit->pos[2];

        minimum = dx * dx + dz * dz;
    } else {
        /* This is already a squared distance. */
        minimum = 4050.0f;
    }

    best = -1;
    position = 0;

    /* The returned list position also indexes its actual candidate. A separate
       explicit walking pointer adds a move at the common loop entry in KMC. */
    for (index = list[position]; index != -1; index = list[position]) {
        MapUnit *target = g_map_unit_ptrs[index];

        /*
         * With 0x04 set and 0x200 clear, skip the explicit target until the final
         * point. There it wins immediately, bypassing all ordinary filters.
         */
        if ((unit->flags & 0x204) == 4 && ((s32)unit->words_7c[1]) == index) {
            if (unit->field_20 == ((s32)unit->word_24)) {
                best = position;
                break;
            }
        } else if ((target->flags & 0x31) == 0x31) {
            /*
             * Active, wakeable and bit 0x20 are required here. Index the pursuer's 32
             * entry cost row by the terrain under the target.
             */
            u32 column = lookup[target->map_cell];
            u16 *row = D_801F36D8 + ((u32)unit->unit_kind << 5);
            u16 value = row[column];

            if (value != 0xFFFF) {
                f32 dx = unit->pos[0] - target->pos[0];
                f32 dz = unit->pos[2] - target->pos[2];
                f32 distance = dx * dx + dz * dz;

                /* Later candidates win equal distances, including the initial bound. */
                if (distance <= minimum) {
                    minimum = distance;
                    best = position;
                }
            }
        }
        position++;
    }
    return best;
}

/*
 * Select route mode 1 on record and clear the acquired index at +0x84. The explicit
 * index at +0x80 is independent.
 */
void map_unit_init_pursuit_mode(void *record)
{
    MapUnit *unit = record;

    unit->bytes_90[1] = 1;
    unit->words_7c[2] = -1;
}

/*
 * Acquire only if record has a list and no current pursuit target. On success discard
 * the old path and snapshot the selected unit's position and cell.
 */
void map_unit_acquire_pursuit_target(RuntimeUnit *record)
{
    MapUnit *unit = (MapUnit *)record;
    s32 prior_index = ((s32)unit->words_7c[2]);

    if (prior_index == -1 && ((s32 *)unit->runtime_a0[2]) != 0) {
        s32 position = map_unit_find_nearest_reachable_target(record);

        /* The original preserves the prior -1 value across the selector call. */
        if (position != prior_index) {
            MapUnit *target;

            /* Convert the list position to an index into g_map_unit_ptrs. */
            unit->words_7c[2] = ((s32 *)unit->runtime_a0[2])[position];
            func_001072B8(unit);
            target = g_map_unit_ptrs[((s32)unit->words_7c[2])];
            unit->dest_pos[0] = target->pos[0];
            unit->dest_pos[2] = target->pos[2];
            unit->dest_pos[1] = target->pos[1];
            unit->home_tile = target->map_cell;
            /* A blocked home tile may move to a passable neighbor without changing XYZ. */
            func_001070F4(record);
        }
    }
}

/* Define these after use so KMC loads the named constants directly. */
const double D_801EE780 = 6.283185307179586;
const double D_801EE788 = 0.25;
const double D_801EE790 = 0.75;
const double D_801EE798 = 0.5;
const double D_801EE7A0 = 1.0;
const double D_801EE7A8 = 0.5;
const double D_801EE7B0 = 0.25;
const double D_801EE7B8 = 0.75;
const double D_801EE7C0 = 0.5;
const double D_801EE7C8 = 1.0;
static const u8 D_801EE7D0[32] = "MEM Error2. (UpdataKyotenData)\n";
static const double D_801EE7F0 = 0.01;
static const u32 s_padding_801EE7F8[2] = { 0 };
const double D_801EE800 = 0.5;
const double D_801EE808 = 0.5;
const double D_801EE810 = 6.283185307179586;
const double D_801EE818 = 0.5;
const double D_801EE820 = 3.141592653589793;
static const u32 s_padding_801EE828[2] = { 0 };
const double D_801EE830 = 3.141592653589793;
const double D_801EE838 = 6.283185307179586;
const double D_801EE840 = 1.0;
const double D_801EE848 = 0.5;
const double D_801EE850 = 3.141592653589793;
const double D_801EE858 = 3.141592653589793;
const double D_801EE860 = 3.141592653589793;
const double D_801EE868 = 6.283185307179586;
const double D_801EE870 = 1.0;
static const u32 s_padding_801EE878[2] = { 0 };
