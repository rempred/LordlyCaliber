/*
 * Take the next lowest-cost cell from the route search tree.
 * Follow left links, promote the right child and return the cell key,
 * or return -1 for an empty queue.
 */
#include "game/movement_queue_entry.h"

s32 func_00107C58(MovementQueueEntry *queue, s32 *head)
{
    /* Retail reserves eight bytes without accessing them. */
    volatile u32 frame_reserve[2];
    s32 parent = *head;
    s32 current = parent;
    s32 next;
    s32 value;

    if (queue[current].field04 == -1)
        return -1;
    while ((next = queue[current].field00) != -1) {
        parent = current;
        current = next;
    }

    if (current == *head) {
        MovementQueueEntry *node = (MovementQueueEntry *)((u32)current * sizeof(*queue) + (u32)queue);
        s32 child = node->field02;
        s16 empty;

        value = node->field04;
        if (child != -1) {
            empty = -1;
            *head = child;
        } else {
            empty = -1;
        }
        node->field04 = empty;
    } else {
        s32 child = queue[current].field02;
        s16 link = (s16)child;

        if (child == -1) {
            queue[parent].field00 = -1;
            value = queue[current].field04;
            queue[current].field04 = -1;
        } else {
            queue[parent].field00 = link;
            value = queue[current].field04;
            queue[current].field04 = -1;
        }
    }
    return value;
}
