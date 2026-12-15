/*
 * Caption task pool, fade arithmetic and caption assets for descriptor 15.
 *
 * D_801B94BC owns the three tasks. D_801BA6E4 indexes them, and D_801BA5D8 holds the
 * first free index. The scene at D_801B94B8 supplies one interpolation record for both
 * caption and slide callbacks, plus four image slots.
 *
 * The scene also builds and scans the pool in cutscene_caption_sequence.c. Keep both
 * paths in sync when changing capacity or delay handling. For fade timing, choose a
 * divisor from the desired integer step.
 */

#include "game/boot_archive_record.h"
#include "game/descriptor_15_tasks.h"

typedef struct {
    s16 *values;
    u16 key;
} Descriptor15KeyList;

enum {
    TASK_COUNT = 3,
    TASK_LIST_END = 0xFFFF,
    SLOT_ARCHIVE = 0x3745DE
};

static const ResourceArchiveTemplate D_801BA434 = {{ 0 }};
static const u8 s_pad_801BA444[4] = { 0 };

u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);

/* === Task allocation and dispatch === */

/*
 * Link the three slots in ascending order. This leaves the free head D_801BA5D8
 * unchanged, so starting at slot zero depends on its entry value.
 */
void cutscene_caption_init_task_pool(void)
{
    Descriptor15Task *task;
    s32 index;

    D_801BA5DA = TASK_COUNT;
    D_801B94BC = resource_alloc(TASK_COUNT * sizeof(Descriptor15Task));
    D_801BA6E4 = D_801B94BC;
    for (index = 0; index < D_801BA5DA; index++) {
        D_801BA6E4[index].callback = 0;
    }
    task = D_801BA6E4;
    for (index = 1; index < D_801BA5DA; index++) {
        task->next = index;
        task++;
    }
    task->next = TASK_LIST_END;
}

/* Free the owning pointer. The array alias and task count remain set. */
void cutscene_caption_free_task_pool(void)
{
    if (D_801B94BC != 0) {
        resource_free(D_801B94BC);
        D_801B94BC = 0;
    }
}

/*
 * Scan slots in index order. A callback can start a later slot that still gets a turn
 * in this scan. Only states at least 0x10 dispatch callbacks.
 */
void cutscene_caption_update_tasks(void)
{
    Descriptor15Task *task = D_801BA6E4;
    s32 index;

    for (index = 0; index < D_801BA5DA; index++) {
        if (task->callback != 0) {
            if (task->state >= 0x10) {
                task->callback(task->state, task);
            } else if (task->state == 0 && task->delay != -1) {
                /*
                 * Delay -1 parks state zero. Other delays count down independently of
                 * waiting.
                 */
                if (--task->delay <= 0) {
                    /* Restoring the state defers execution until another scan. */
                    task->state = task->resume_state;
                }
            }
        }
        task++;
    }
}

/*
 * Pop a slot and call its callback immediately with 0x10. Return null if the head is
 * 0xFFFF.
 */
Descriptor15Task *cutscene_caption_start_task(Descriptor15TaskCallback callback)
{
    return start_task(callback);
}

/* Disable the callback and push this slot's array index onto the free list. */
static void func_001E0938(Descriptor15Task *task)
{
    task->callback = 0;
    task->waiting = 0;
    task->next = D_801BA5D8;
    D_801BA5D8 = task - D_801BA6E4;
}

/* Park the task indefinitely, retaining the state to resume after a wakeup. */
static void func_001E0994(Descriptor15Task *task, u16 resume_state)
{
    task->delay = -1;
    task->resume_state = resume_state;
    task->state = 0;
    task->waiting = 1;
}

/* Make a parked task eligible to recover its saved state on the next scan. */
static void func_001E09B0(Descriptor15Task *task)
{
    task->delay = 0;
    task->waiting = 0;
}

/*
 * Return the matching key in a zero terminated list, or zero for a miss or absent list.
 */
static s16 func_001E09BC(Descriptor15KeyList *list)
{
    s16 index;

    if (list == 0 || list->values == 0) {
        return 0;
    }
    for (index = 0; list->values[index] != 0; index++) {
        if (list->values[index] == list->key) {
            return list->key;
        }
    }
    return 0;
}

/* === Shared fade step === */

/*
 * Advance the selected halfword. Return 1 at the target, including a clamped crossing,
 * or 0 while in progress or without a destination. Use a positive frames value.
 */
s16 cutscene_caption_step_fade(void)
{
    s16 *value = D_801B94B8->interpolation.value;
    s16 target = D_801B94B8->interpolation.target;
    s32 frames = D_801B94B8->interpolation.frames;
    s16 difference;
    s16 step;

    if (value == 0) {
        return 0;
    }
    difference = target - *value;
    if (difference == 0) {
        return 1;
    }
    /*
     * The step uses distance from the endpoint 0 or 255. With divisor 34 a full fade
     * takes 37 calls at 7 units each, including the final clamp.
     */
    if (difference > 0) {
        step = target / frames;
    } else {
        step = -((255 - target) / frames);
    }
    *value += step;
    /* A zero step stalls below target but takes the clamp branch from above. */
    if (step < 0) {
        if (*value <= target) {
            *value = target;
            return 1;
        }
    } else if (*value >= target) {
        *value = target;
        return 1;
    }
    return 0;
}

/* === Caption images and record font === */

/* Read one archive record into its matching scene slot and release the input buffer. */
static inline void load_slot(s32 index)
{
    Descriptor15TaskScene *scene = D_801B94B8;
    ResourceArchiveInput input = D_801BA434.input;
    ResourceArchiveRequest request = D_801BA434.request;
    u32 size;
    u8 *source;

    request.record_index = index;
    size = resource_read_header_size(SLOT_ARCHIVE);
    source = resource_alloc(size);
    resource_dma_read(source, SLOT_ARCHIVE);
    input.size = size;
    input.buffer = source;
    boot_resource_archive_load_many(&input, &request, 1);
    resource_free(source);
    scene->slots[index].data = request.buffer;
}

/* Populate the four slots addressed by caption kinds 3 through 6. */
void func_001E0B60(void)
{
    load_slot(0);
    load_slot(1);
    load_slot(2);
    load_slot(3);
}

/*
 * Measure a packed 16 by 14 glyph for the record font. Return the width and negative
 * left inset through the two outputs. A null input leaves both alone.
 */
void func_001E0E58(u8 *pixels, s16 *width, s16 *offset)
{
    s16 left, right;
    s16 x, y;

    if (pixels != 0) {
        left = 0;
        right = 0;
        /* Eight bytes per row, with the high nibble tested first in each byte. */
        for (x = 0; x < 16; x++) {
            for (y = 0; y < 14; y++) {
                u8 value;
                if ((x & 1) == 0) {
                    value = pixels[(y << 3) + (x >> 1)] & 0xF0;
                } else {
                    value = pixels[(y << 3) + (x >> 1)] & 0x0F;
                }
                if (value != 0) {
                    left = x;
                    y = 14;
                    x = 16;
                }
            }
        }
        /* The right scan reverses byte order but still tests each high nibble first. */
        for (x = 0; x < 16; x++) {
            for (y = 0; y < 14; y++) {
                u8 value;
                if ((x & 1) == 0) {
                    value = pixels[(y << 3) + (7 - (x >> 1))] & 0xF0;
                } else {
                    value = pixels[(y << 3) + (7 - (x >> 1))] & 0x0F;
                }
                if (value != 0) {
                    right = x;
                    y = 14;
                    x = 16;
                }
            }
        }
        /* If the entire record is blank, both insets stay zero and the width is 16. */
        *width = 16 - (left + right);
        *offset = -left;
    }
}
