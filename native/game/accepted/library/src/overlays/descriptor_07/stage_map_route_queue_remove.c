/*
 * Remove a cell at its previous cost from the route search tree.
 * Reconnect its children and mark the MovementQueueEntry free.
 */
#include "game/movement_queue_entry.h"

static __inline__ void attach_right(MovementQueueEntry *queue, s32 current, s32 last)
{
    s32 next;
    /* Attach the removed node's right subtree to the rightmost node on its left. */
    while ((next = queue[last].field02) != -1)
        last = next;
    queue[last].field02 = queue[current].field02;
}

s32 func_001079EC(MovementQueueEntry *queue, s32 *root, s32 key, u32 cost)
{
    s32 next = *root;
    s32 current = -1, parent;
    for (;;) {
        parent = current;
        current = next;
        if (cost < queue[current].field08)
            next = queue[current].field00;
        else if (cost > queue[current].field08)
            next = queue[current].field02;
        else if (key < queue[current].field04)
            next = queue[current].field00;
        else if (key > queue[current].field04)
            next = queue[current].field02;
        else {
            if (parent == -1) {
                if (queue[current].field00 == -1) {
                    if (queue[current].field02 == -1)
                        *root = current;
                    else
                        *root = queue[current].field02;
                } else if (queue[current].field02 == -1) {
                    *root = queue[current].field00;
                } else {
                    *root = queue[current].field00;
                    attach_right(queue, current, queue[current].field00);
                }
            } else {
                s16 left = queue[current].field00;
                s16 right;
                if (left == -1) {
                    right = queue[current].field02;
                    if (right == -1) {
                        if (queue[parent].field00 == current)
                            queue[parent].field00 = -1;
                        else
                            queue[parent].field02 = -1;
                    } else {
                        if (queue[parent].field00 == current)
                            queue[parent].field00 = right;
                        else
                            queue[parent].field02 = right;
                    }
                } else if (queue[current].field02 == -1) {
                    if (queue[parent].field00 == current)
                        queue[parent].field00 = left;
                    else
                        queue[parent].field02 = left;
                } else if (queue[parent].field00 == current) {
                    queue[parent].field00 = left;
                    attach_right(queue, current, left);
                } else {
                    queue[parent].field02 = left;
                    attach_right(queue, current, left);
                }
            }
            queue[current].field04 = -1;
            return 1;
        }
    }
}
