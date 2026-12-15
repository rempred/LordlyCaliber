#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "game/resource_arena.h"

static u16 arena_count;
static u16 arena_mode;
u32 D_800C4818;

extern u32 D_800AEDB4;
extern char D_800ADD00[];
extern char D_800ADD38[];
extern char D_800ADD70[];
extern const char D_800ADD98[];
extern const char D_800ADDCC[];
extern const char D_800ADE1C[];

static ArenaNode *func_00002274(ArenaNode *root, u32 bytes);

void resource_arena_init(void *start, u32 size)
{
    /* Separate unaligned and aligned endpoints keep the final AND in the
     * retail position without carrying a mask across the clear call. */
    u32 raw_end = (u32)start + size;
    u32 end;
    s32 mask = -16;
    ArenaRecord *arena = D_800AEDB0;
    ArenaNode **root;
    start = (void *)(((u32)start + 15) & mask);
    end = raw_end & mask;
    arena->base = (ArenaNode *)start;
    bzero(start, 0x20);
    D_800AEDB0[0].base->next = (ArenaNode *)end;
    D_800AEDB0[0].base->available = end - (u32)start - 0x20;
    /* Retain the root address. A direct field store becomes a longer
     * symbol-relative sequence in this compiler. */
    root = &arena->root;
    *root = 0;
    resource_tree_insert_find(root, arena->base);
    D_800C4818 = 0;
    arena_count = 1;
    arena_mode = 3;
    D_800AEDB4 = (u32)D_800AEDB0[0].base->next;
}

s32 resource_arena_register(u32 start, u32 size)
{
    u32 end = size;
    s32 i;
    ArenaNode **base_cursor;
    ArenaNode **end_cursor;
    s32 n;
    s32 slot;
    ArenaNode *end_pointer;

    if (arena_count >= 4) {
        func_00023940(D_800ADD00, start, size);
        for (;;) {}
    }
    end = (start + end) & -16;
    start = (start + 15) & -16;
    /* The live loop comparison preserves the signed entry guard and the
     * compiler's comparison home in the 48-byte frame. */
    i = 0;
    if (i < arena_count) {
        end_cursor = &D_800AEDB0[0].end;
        base_cursor = end_cursor - 1;
        do {
            if ((start >= (u32)*base_cursor && start < (u32)*end_cursor) ||
                ((u32)*base_cursor < end && end <= (u32)*end_cursor)) {
                func_00023940(D_800ADD38, start, end);
                func_00023940(D_800ADD70, i, *base_cursor, *end_cursor);
                for (;;) {}
            }
            end_cursor += 3;
            ++i;
            base_cursor += 3;
        } while (i < arena_count);
    }
    D_800AEDB0[arena_count].base = (ArenaNode *)start;
    bzero((void *)start, 0x20);
    D_800AEDB0[arena_count].base->next = (ArenaNode *)end;
    D_800AEDB0[arena_count].base->available = end - start - 0x20;
    D_800AEDB0[arena_count].root = 0;
    resource_tree_insert_find(&D_800AEDB0[arena_count].root,
                 D_800AEDB0[arena_count].base);
    n = arena_count;
    /* Capture the old slot before changing the local count. This keeps the
     * narrow-index mask that GCC otherwise combines into the count load. */
    slot = (u16)n;
    n++;
    end_pointer = D_800AEDB0[slot].base->next;
    arena_count = n;
    D_800AEDB0[slot].end = end_pointer;
    /* Retail retains this old slot in v0 through JR. Returning it keeps that
     * value live and preserves the tail's temporary-register allocation. */
    return slot;
}

void func_00001314(void)
{
    arena_count = 1;
    arena_mode = 3;
}

void *resource_alloc(u32 requested)
{
    u32 aligned = (requested + 15) & -16;
    u16 mode;
    s32 index;
    s32 iterations;
    s32 n;
    s32 scanned;
    u32 needed;
    ArenaNode *node;
    u8 *anchor;
    ArenaNode *allocated;

    if (aligned == 0) return 0;
    mode = arena_mode;
    index = (mode >> 1) & 1;
    if (index != 0) {
        n = arena_count;
        iterations = n - ((~mode) & 1);
        index &= -((u32)n >= 2);
    } else {
        iterations = mode & 1;
    }
    scanned = 0;
    if (scanned < iterations) {
        needed = aligned + 0x20;
        do {
            node = func_00001E3C_body(D_800AEDB0[index].root, needed);
            if (node != 0) {
                anchor = (u8 *)node + node->used;
                allocated = (ArenaNode *)(anchor + sizeof(ArenaNode));
                allocated->next = node->next;
                node->next = allocated;
                if ((u32)allocated->next < (u32)D_800AEDB0[index].end)
                    allocated->next->prev = allocated;
                allocated->prev = node;
                func_00001D50_body(node);
                node->available = 0;
                allocated->used = aligned;
                allocated->available = (u32)allocated->next - (u32)allocated - needed;
                if (allocated->available >= 0x21)
                    resource_tree_insert_find(&D_800AEDB0[index].root, allocated);
                return anchor + 0x40;
            }
            /* Keep this update on the miss path in C. GCC schedules it into
             * the node-null branch delay slot. */
            ++scanned;
            index = (index + 1) % arena_count;
        } while (scanned < iterations);
    }
    return 0;
}

void *resource_alloc_alt_scan(u32 requested)
{
    u32 aligned = (requested + 15) & -16;
    u16 mode;
    s32 index;
    s32 iterations;
    s32 n;
    s32 scanned;
    u32 needed;
    ArenaNode *node;
    u8 *anchor;
    ArenaNode *allocated;

    if (aligned == 0) return 0;
    mode = arena_mode;
    index = (mode >> 1) & 1;
    if (index != 0) {
        n = arena_count;
        iterations = n - ((~mode) & 1);
        index &= -((u32)n >= 2);
    } else {
        iterations = mode & 1;
    }
    scanned = 0;
    if (scanned < iterations) {
        needed = aligned + 0x20;
        do {
            node = func_00001E3C_body(D_800AEDB0[index].root, needed);
            if (node != 0) {
                anchor = (u8 *)node + node->used;
                allocated = (ArenaNode *)(anchor + sizeof(ArenaNode));
                allocated->next = node->next;
                node->next = allocated;
                if ((u32)allocated->next < (u32)D_800AEDB0[index].end)
                    allocated->next->prev = allocated;
                allocated->prev = node;
                func_00001D50_body(node);
                node->available = 0;
                allocated->used = aligned;
                allocated->available = (u32)allocated->next - (u32)allocated - needed;
                if (allocated->available >= 0x21)
                    resource_tree_insert_find(&D_800AEDB0[index].root, allocated);
                return anchor + 0x40;
            }
            /* Keep this update on the miss path in C. GCC schedules it into
             * the node-null branch delay slot. */
            ++scanned;
            index = (index + 1) % arena_count;
        } while (scanned < iterations);
    }
    return 0;
}

void *resource_alloc_mode1_wrapper(u32 requested)
{
    u16 saved_mode = arena_mode;
    void *result;

    arena_mode = 1;
    result = resource_alloc(requested);
    arena_mode = saved_mode;
    return result;
}

void *resource_free(void *pointer)
{
    /* The original validates before testing for a null pointer. */
    s32 index = resource_find_arena_index(pointer);
    ArenaNode *node;
    ArenaNode *header;
    u8 *used_end;

    if (pointer != 0) {
        header = (ArenaNode *)pointer - 1;
        /* This local is reused for the predecessor after unlinking. */
        node = header;
        if (header->available >= 0x21) {
            func_00001D50_body(node);
        }
        header->prev->next = header->next;
        if ((u32)header->next < (u32)D_800AEDB0[index].end)
            header->next->prev = header->prev;
        node = header->prev;
        if (node->available >= 0x21) {
            func_00001D50_body(node);
        }
        /* Pointer arithmetic preserves the retail addition operand order. */
        used_end = (u8 *)node + (node->used + sizeof(ArenaNode));
        node->available = (u32)node->next - (u32)used_end;
        if (node->available >= 0x21)
            resource_tree_insert_find(&D_800AEDB0[index].root, node);
        header->next = 0;
        header->prev = 0;
        D_800C4818++;
        if (D_800C4818 > 0x3FFFF) {
            resource_rebuild_free_trees();
            D_800C4818 = 0;
        }
    }
    return 0;
}

u32 resource_largest_free_block(void)
{
    u16 mode = arena_mode;
    s32 index = (mode >> 1) & 1;
    s32 iterations;
    /* Keep the scan divisor separate from the first selection count. */
    s32 count;
    s32 n;
    s32 scanned;
    u32 largest = 0;
    ArenaNode *node;
    u32 available;

    if (index != 0) {
        n = arena_count;
        iterations = n - ((~mode) & 1);
        index &= -((u32)n >= 2);
    } else {
        iterations = mode & 1;
    }
    /* Keeping this initialization next to the real loop comparison retains
     * the compiler's eight-byte frame and load-before-prologue prefix. */
    scanned = 0;
    if (scanned < iterations) {
        count = arena_count;
        do {
            node = D_800AEDB0[index].root;
            while (node != 0) {
                available = node->available;
                if (largest < available) largest = available;
                node = node->right;
            }
            ++scanned;
            index = (index + 1) % count;
        } while (scanned < iterations);
    }
    return largest;
}

s32 resource_ptr_validate(void *pointer)
{
    s32 arena_index = resource_find_arena_index(pointer);
    ArenaNode *node;
    ArenaNode *previous;
    ArenaNode *next;
    ArenaNode *base;
    ArenaNode *end;
    const char *message;

    if ((u32)pointer & 0xF) {
        /* Only the alignment error reports the original pointer. */
        node = (ArenaNode *)pointer;
        message = D_800ADD98;
    } else {
        node = (ArenaNode *)pointer - 1;
        base = D_800AEDB0[arena_index].base;
        if ((u32)node < (u32)base ||
            (u32)(end = D_800AEDB0[arena_index].end) < (u32)node ||
            (u32)(previous = node->prev) < (u32)base ||
            (u32)end < (u32)previous || ((u32)previous & 0xF) ||
            (u32)(next = node->next) < (u32)base ||
            (u32)end < (u32)next || ((u32)next & 0xF) ||
            ((u32)base < (u32)previous && ((u32)previous->next & 0xF)) ||
            ((u32)next < (u32)end && ((u32)next->prev & 0xF))) {
            message = D_800ADDCC;
        } else {
            /* Recheck both links and reload the arena end after validating the header. */
            if (previous->next == node && previous == node->prev && next == node->next &&
                ((u32)next >= (u32)D_800AEDB0[arena_index].end || next->prev == node))
                return 1;
            message = D_800ADE1C;
        }
    }
    func_00023940(message, node);
    return 0;
}

static u32 func_00001A34(void *pointer)
{
    ArenaNode *node = (ArenaNode *)pointer - 1;
    return node->used;
}

static u32 func_00001A3C(void)
{
    return 0;
}

u8 *resource_realloc(u8 *pointer, u32 requested)
{
    ArenaNode *header;
    ArenaNode *node;
    u8 *replacement;
    s32 index;
    s32 delta;

    if (requested == 0) {
        index = resource_find_arena_index(pointer);
        if (pointer != 0) {
            header = (ArenaNode *)pointer - 1;
            node = header;
            if (header->available >= 0x21) func_00001D50_body(node);
            header->prev->next = header->next;
            if ((u32)header->next < (u32)D_800AEDB0[index].end)
                header->next->prev = header->prev;
            node = header->prev;
            if (node->available >= 0x21) func_00001D50_body(node);
            node->available = (u32)node->next -
                (u32)((u8 *)node + (node->used + sizeof(ArenaNode)));
            if (node->available >= 0x21)
                resource_tree_insert_find(&D_800AEDB0[index].root, node);
            header->next = 0;
            header->prev = 0;
            D_800C4818++;
            if (D_800C4818 > 0x3FFFF) {
                resource_rebuild_free_trees();
                D_800C4818 = 0;
            }
        }
        return 0;
    }
    if (pointer == 0) return resource_alloc(requested);

    /* Initialize the real header before rounding. Moving this initialization
     * after the delta calculation makes GCC swap the mask and old-size load. */
    header = (ArenaNode *)pointer - 1;
    requested = (requested + 15) & -16;
    delta = requested - ((ArenaNode *)pointer)[-1].used;
    if (delta < -0x7F ||
        (delta > 0 && header->available >= (u32)delta)) {
        if (header->available >= 0x21) func_00001D50_body(header);
        header->used = requested;
        header->available = (u32)header->next -
            (u32)((u8 *)header + (requested + 0x20));
        if (header->available >= 0x21) {
            index = resource_find_arena_index(header);
            resource_tree_insert_find(&D_800AEDB0[index].root, header);
        }
    } else if (delta > 0) {
        replacement = resource_alloc(requested);
        /* Retail calls the copy before releasing the old allocation, with
         * the original payload size and no additional allocation-failure test. */
        bcopy(pointer, replacement, header->used);
        index = resource_find_arena_index(pointer);
        node = header;
        if (header->available >= 0x21) func_00001D50_body(node);
        header->prev->next = header->next;
        if ((u32)header->next < (u32)D_800AEDB0[index].end)
            header->next->prev = header->prev;
        node = header->prev;
        if (node->available >= 0x21) func_00001D50_body(node);
        node->available = (u32)node->next -
            (u32)((u8 *)node + (node->used + sizeof(ArenaNode)));
        if (node->available >= 0x21)
            resource_tree_insert_find(&D_800AEDB0[index].root, node);
        header->next = 0;
        header->prev = 0;
        D_800C4818++;
        if (D_800C4818 > 0x3FFFF) {
            resource_rebuild_free_trees();
            D_800C4818 = 0;
        }
        return replacement;
    }
    return pointer;
}

void func_00001D50_body(ArenaNode *node)
{
    ArenaNode *cursor;
    if (node->left == 0) {
        if (node->right != 0) {
            *node->tree_slot = node->right;
            node->right->tree_slot = node->tree_slot;
        } else {
            *node->tree_slot = 0;
        }
    } else {
        *node->tree_slot = node->left;
        node->left->tree_slot = node->tree_slot;
        if (node->right != 0) {
            cursor = node->left;
            while (cursor->right != 0) {
                cursor = cursor->right;
            }
            cursor->right = node->right;
            node->right->tree_slot = &cursor->right;
        }
    }
}

void resource_tree_insert_find(ArenaNode **slot, ArenaNode *node)
{
    ArenaNode *root = *slot;
    if (root == 0) {
        node->tree_slot = slot;
        node->left = 0;
        node->right = 0;
        *slot = node;
    } else {
        if (root->available < node->available) {
            slot = &root->right;
        } else {
            slot = &root->left;
        }
        resource_tree_insert_find(slot, node);
    }
}

ArenaNode *func_00001E3C_body(ArenaNode *root, u32 bytes)
{
    ArenaNode *fit = 0;
    while (root != 0) {
        if (root->available < bytes) {
            root = root->right;
        } else {
            fit = root;
            root = fit->left;
        }
    }
    return fit;
}

void resource_rebuild_free_trees(void)
{
    u16 mode = arena_mode;
    s32 index = (mode >> 1) & 1;
    s32 iterations;
    ArenaNode **root_cursor;
    ArenaNode **end_cursor;
    ArenaNode *node;
    ArenaNode *root;
    ArenaNode **slot;
    ArenaNode **first_root;
    s32 table_offset;

    if (index != 0) {
        iterations = arena_count - ((~mode) & 1);
    } else {
        iterations = mode & 1;
    }
    index = 0;
    if (index < iterations) {
        first_root = &D_800AEDB0[0].root;
        end_cursor = first_root - 1;
        /* Keep the byte stride distinct from the iteration count. Letting
         * GCC derive it from the index moves its initialization past the
         * root-cursor assignment and swaps two retail instructions. */
        table_offset = 0;
        root_cursor = first_root;
        do {
            node = ((ArenaRecord *)((u8 *)D_800AEDB0 + table_offset))->base;
            ((ArenaRecord *)((u8 *)D_800AEDB0 + table_offset))->root = 0;
            while ((u32)node < (u32)*end_cursor) {
                if (node->available >= 0x21) {
                    root = *root_cursor;
                    if (root == 0) {
                        node->tree_slot = root_cursor;
                        node->left = 0;
                        node->right = 0;
                        *root_cursor = node;
                    } else {
                        if (root->available >= node->available) {
                            slot = &root->left;
                        } else {
                            slot = &root->right;
                        }
                        resource_tree_insert_find(slot, node);
                    }
                }
                node = node->next;
            }
            end_cursor += 3;
            table_offset += sizeof(ArenaRecord);
            ++index;
            root_cursor += 3;
        } while (index < iterations);
    }
}

s32 resource_find_arena_index(void *pointer)
{
    s32 index;
    for (index = 0; index < arena_count; ++index) {
        if ((u32)pointer >= (u32)D_800AEDB0[index].base &&
            (u32)pointer < (u32)D_800AEDB0[index].end) {
            break;
        }
    }
    return index;
}

void *resource_alloc_tree_scan(u32 requested)
{
    u16 mode;
    s32 index;
    s32 iterations;
    s32 count;
    s32 scanned;
    ArenaNode *node;
    ArenaNode *allocated;
    ArenaNode *cursor;
    ArenaNode *root;
    ArenaNode **root_slot;
    ArenaNode **slot;

    /* Retain the aligned size in the parameter's live range. A separate
     * aligned local swaps this value and the iteration count's saved
     * registers in the pinned compiler. */
    requested = (requested + 15) & -16;
    if (requested == 0) return 0;
    mode = arena_mode;
    index = (mode >> 1) & 1;
    if (index != 0) {
        count = arena_count;
        iterations = count - ((~mode) & 1);
        index &= -((u32)count >= 2);
    } else {
        iterations = mode & 1;
    }
    scanned = 0;
    if (scanned < iterations) {
        do {
            node = func_00002274(D_800AEDB0[index].root, requested + 0x20);
            if (node != 0) {
                allocated = (ArenaNode *)((u8 *)node + node->used + node->available - requested);
                allocated->next = node->next;
                node->next = allocated;
                if ((u32)allocated->next < (u32)D_800AEDB0[index].end)
                    allocated->next->prev = allocated;
                allocated->prev = node;

                if (node->left == 0) {
                    if (node->right != 0) {
                        *node->tree_slot = node->right;
                        node->right->tree_slot = node->tree_slot;
                    } else {
                        *node->tree_slot = 0;
                    }
                } else {
                    *node->tree_slot = node->left;
                    node->left->tree_slot = node->tree_slot;
                    if (node->right != 0) {
                        cursor = node->left;
                        while (cursor->right != 0) {
                            cursor = cursor->right;
                        }
                        cursor->right = node->right;
                        node->right->tree_slot = &cursor->right;
                    }
                }

                node->available = node->available - requested - 0x20;
                root_slot = &D_800AEDB0[index].root;
                allocated->used = requested;
                allocated->available = 0;
                allocated->tree_slot = root_slot;
                allocated->left = 0;
                allocated->right = 0;
                if (node->available >= 0x21) {
                    root = *root_slot;
                    if (root == 0) {
                        node->tree_slot = root_slot;
                        node->left = 0;
                        node->right = 0;
                        *root_slot = node;
                    } else {
                        if (root->available >= node->available) {
                            slot = &root->left;
                        } else {
                            slot = &root->right;
                        }
                        resource_tree_insert_find(slot, node);
                    }
                }
                return (u8 *)(allocated + 1);
            }
            /* GCC puts the real miss-path update in the null branch's slot. */
            ++scanned;
            index = (index + 1) % arena_count;
        } while (scanned < iterations);
    }
    return 0;
}

static ArenaNode *func_00002274(ArenaNode *root, u32 bytes)
{
    if (root == 0) return 0;
    while (root->right != 0) {
        root = root->right;
    }
    return (ArenaNode *)((u32)root & -(root->available >= bytes));
}
