#include "common/bcopy.h"
#include "game/boot_archive_record.h"
#include "game/boot_command_stream.h"
#include "game/ovl03_block.h"

#define NEXT_WORD(cursor) \
    ((cursor) = (char *)(((u32)(cursor) + 3) & ~3U) + 4, *(u32 *)((cursor) - 4))

extern ResourceNode28 *g_command_resource_root;
extern ResourceNode28 *g_node28_current;
extern void *g_resource_context_output;

extern void *resource_free(void *pointer);
extern void *__builtin_next_arg(u32);
extern u32 resource_read_header_size(u32 key);
extern void *resource_alloc(u32 bytes);
extern void *resource_dma_read(void *destination, u32 key);
extern void *resource_alloc_mode1_wrapper(u32 bytes);
extern u32 func_0000ABE0(const u8 *buffer);
extern u32 boot_lzss_decompress(u8 *destination, const u8 *source);

static ResourceNode28 **func_0000A160(ResourceNode28 **slot, u32 key);

/* Use the original first word directly, then start the optional-word cursor after it. */
void *boot_command_stream_dispatch(u32 resourceKey, ...)
{
    u32 key;
    char *cursor;
    ResourceNode28 *node;
    u32 result;
    u32 index;

    g_command_resource_root = boot_resource_node_insert_find(g_command_resource_root, resourceKey);
    cursor = (char *)__builtin_next_arg(resourceKey);
    key = NEXT_WORD(cursor);
    while (key < (u32)-23) {
        ResourceNode28 *current = g_node28_current;
        boot_resource_node_payload_materialize(current);
        current->field_10 = boot_resource_node_insert_find(current->field_10, ((u32 *)current->field_04)[key]);
        key = NEXT_WORD(cursor);
    }

    node = g_node28_current;
    result = 0;
    switch (key) {
    case (u32)-4:
    case (u32)-3:
        boot_resource_node_context_materialize(node, *(u32 *)cursor);
        break;
    case (u32)-6:
    case (u32)-5:
        boot_resource_node_context_materialize(node, (u32)-22);
        break;
    case (u32)-10:
    case (u32)-9:
        func_00009EFC(node);
        break;
    case (u32)-14:
    case (u32)-13:
        boot_resource_node_overlay_context_materialize(node);
        break;
    case (u32)-1:
        boot_resource_node_payload_materialize(node);
        result = (u32)node->field_04;
        g_resource_context_output = (void *)node->field_08;
        break;
    case (u32)-12:
    case (u32)-11:
    case (u32)-8:
    case (u32)-7:
    case (u32)-2:
        result = node->field_08 >> 2;
        for (index = 0; index < result; index++) {
            node->field_10 = boot_resource_node_insert_find(node->field_10, ((u32 *)node->field_04)[index]);
            boot_resource_node_payload_materialize(g_node28_current);
            switch (key) {
            case (u32)-8:
            case (u32)-7:
                boot_resource_node_context_materialize(g_node28_current, (u32)-22);
                break;
            case (u32)-12:
            case (u32)-11:
                func_00009EFC(node);
                break;
            case (u32)-16:
            case (u32)-15:
                boot_resource_node_overlay_context_materialize(node);
                break;
            }
            if ((key == (u32)-8) | (key == (u32)-12)) {
                resource_free(node->field_04);
                node->field_04 = 0;
            }
        }
        break;
    }
    if (result == 0) {
        result = (u32)g_boot_resource_context->field_04;
    }
    switch (key) {
    case (u32)-14:
    case (u32)-10:
    case (u32)-9:
    case (u32)-6:
    case (u32)-4:
    case (u32)-3:
        resource_free(node->field_04);
        node->field_04 = 0;
        break;
    }
    return (void *)result;
}

/* KMC spills all four argument words before the frame. The named first word
 * selects the resource or whole-tree operation; optional words follow it. */
void boot_command_stream_resource_node_dispatch(u32 resourceKey, ...)
{
    u32 key = resourceKey;
    char *cursor;
    ResourceNode28 **slot;
    ResourceNode28 *node;

    switch (key) {
    case (u32)-17:
        g_command_resource_root = boot_resource_node_recursive_cleanup_free(g_command_resource_root);
        return;
    case (u32)-18:
        func_0000A1F8(g_command_resource_root);
        return;
    case (u32)-19:
        boot_resource_node_recursive_field0c_rewrite(g_command_resource_root);
        return;
    }

    slot = func_0000A160(&g_command_resource_root, key);
    if (*slot == 0) {
        return;
    }
    cursor = (char *)__builtin_next_arg(resourceKey);
    key = NEXT_WORD(cursor);
    while (key < (u32)-23) {
        ResourceNode28 *nested_node = *slot;
        slot = func_0000A160(&nested_node->field_10, ((u32 *)nested_node->field_04)[key]);
        if (*slot == 0) {
            return;
        }
        key = NEXT_WORD(cursor);
    }

    node = *slot;
    switch (key) {
    case (u32)-17:
        if (node->field_18 == 0) {
            *slot = node->field_14;
        } else if (node->field_14 == 0) {
            *slot = node->field_18;
        } else {
            ResourceNode28 **replacement_slot = &node->field_14;
            ResourceNode28 *replacement;
            while ((*replacement_slot)->field_18 != 0) {
                replacement_slot = &(*replacement_slot)->field_18;
            }
            replacement = *replacement_slot;
            *replacement_slot = replacement->field_14;
            replacement->field_14 = node->field_14;
            replacement->field_18 = node->field_18;
            *slot = replacement;
        }
        boot_resource_node_recursive_cleanup_free(node->field_10);
        boot_resource_node_recursive_child_free(node->field_0C);
        resource_free(node->field_04);
        resource_free(node);
        break;
    case (u32)-18:
        func_0000A1F8(node->field_10);
        if (node->field_0C != 0) {
            resource_free(node->field_04);
            node->field_04 = 0;
        }
        break;
    case (u32)-19:
        boot_resource_node_recursive_field0c_rewrite(node->field_10);
        node->field_0C = boot_resource_node_recursive_child_free(node->field_0C);
        break;
    case (u32)-20:
        boot_resource_node_recursive_key_field_clear(node->field_0C, *(u32 *)cursor);
        break;
    }
}

static inline void load_node_payload(ResourceNode28 *node)
{
    if (node->field_04 == 0) {
        node->field_08 = resource_read_header_size(node->field_00);
        if (node->field_08 != 0) {
            node->field_04 = resource_alloc(node->field_08);
            resource_dma_read(node->field_04, node->field_00);
        }
    }
}

ResourceNode28 *boot_resource_node_payload_materialize(ResourceNode28 *node)
{
    load_node_payload(node);
    return node;
}

ResourceNode28 *boot_resource_node_insert_find(ResourceNode28 *node, u32 key)
{
    if (node != 0) {
        if (key == node->field_00) {
            g_node28_current = node;
            return node;
        }
        if (key < node->field_00) {
            node->field_14 = boot_resource_node_insert_find(node->field_14, key);
        } else {
            node->field_18 = boot_resource_node_insert_find(node->field_18, key);
        }
    } else {
        node = resource_alloc_mode1_wrapper(sizeof(*node));
        g_node28_current = node;
        bzero(node, sizeof(*node));
        node->field_00 = key;
    }
    return node;
}

static inline void publish_context_size(void)
{
    ContextNode24 *context = g_boot_resource_context;
    u32 size = context->field_08;

    /* KMC merges these stores after allocating the size and context separately. */
    if (context) {
        g_resource_context_output = (void *)size;
    } else {
        g_resource_context_output = (void *)size;
    }
}

void boot_resource_node_context_materialize(ResourceNode28 *node, u32 mode)
{
    ResourceArchiveInput input;
    ResourceArchiveRequest output;
    u32 index;
    u32 limit;

    input.field_00 = 0;
    input.buffer = node->field_04;
    input.size = node->field_08;
    if (mode == (u32)-22) {
        load_node_payload(node);
        input.buffer = node->field_04;
        input.size = node->field_08;
        index = 0;
        limit = func_0000B29C(&input);
    } else {
        index = mode;
        limit = index + 1;
    }

    for (; index < limit; index++) {
        node->field_0C = boot_resource_node_recursive_insert_slot_search(node->field_0C, index);
        if (g_boot_resource_context->field_04 == 0) {
            if (mode != (u32)-22) {
                load_node_payload(node);
                input.buffer = node->field_04;
                input.size = node->field_08;
            }
            output.name = 0;
            output.record_index = index;
            boot_resource_archive_load_many(&input, &output, 1);
            g_boot_resource_context->field_04 = output.buffer;
            g_boot_resource_context->field_08 = output.size;
            g_boot_resource_context->field_0C = 1;
        }
    }
    publish_context_size();
}

void func_00009EFC(ResourceNode28 *node)
{
    node->field_0C = boot_resource_node_recursive_insert_slot_search(node->field_0C, 0);
    if (g_boot_resource_context->field_04 == 0) {
        load_node_payload(node);
        if (node->field_04 != 0) {
            u32 size = func_0000ABE0(node->field_04);
            g_boot_resource_context->field_08 = size;
            g_boot_resource_context->field_04 = resource_alloc(size);
            boot_lzss_decompress(g_boot_resource_context->field_04, node->field_04);
            g_boot_resource_context->field_0C = 2;
        }
    }
    publish_context_size();
}

void boot_resource_node_overlay_context_materialize(ResourceNode28 *node)
{
    node->field_0C = boot_resource_node_recursive_insert_slot_search(node->field_0C, 0);
    if (g_boot_resource_context->field_04 == 0) {
        load_node_payload(node);
        if (node->field_04 != 0) {
            u32 size = func_000F8480(node->field_04);
            g_boot_resource_context->field_08 = size;
            g_boot_resource_context->field_04 = resource_alloc(size);
            func_000f84ac(g_boot_resource_context->field_04, node->field_04);
            g_boot_resource_context->field_0C = 3;
        }
    }
    publish_context_size();
}

ContextNode24 *boot_resource_node_recursive_insert_slot_search(ContextNode24 *node, u32 key)
{
    if (node != 0) {
        if (key == node->field_00) {
            g_boot_resource_context = node;
            return node;
        }
        if (key < node->field_00) {
            node->field_10 = boot_resource_node_recursive_insert_slot_search(node->field_10, key);
        } else {
            node->field_14 = boot_resource_node_recursive_insert_slot_search(node->field_14, key);
        }
    } else {
        node = resource_alloc_mode1_wrapper(sizeof(*node));
        g_boot_resource_context = node;
        node->field_00 = key;
        node->field_0C = 0;
        node->field_04 = 0;
        node->field_08 = 0;
        node->field_14 = 0;
        node->field_10 = 0;
    }
    return node;
}

static ResourceNode28 **func_0000A160(ResourceNode28 **slot, u32 key)
{
    while (*slot != 0) {
        ResourceNode28 *node = *slot;
        if (key == node->field_00) {
            break;
        }
        if (node->field_00 < key) {
            slot = &node->field_18;
        } else {
            slot = &node->field_14;
        }
    }
    return slot;
}

ResourceNode28 *boot_resource_node_recursive_cleanup_free(ResourceNode28 *node)
{
    if (node != 0) {
        boot_resource_node_recursive_cleanup_free(node->field_10);
        boot_resource_node_recursive_cleanup_free(node->field_14);
        boot_resource_node_recursive_cleanup_free(node->field_18);
        boot_resource_node_recursive_child_free(node->field_0C);
        resource_free(node->field_04);
        resource_free(node);
        node = 0;
    }
    return node;
}

void func_0000A1F8(ResourceNode28 *node)
{
    if (node != 0) {
        func_0000A1F8(node->field_10);
        func_0000A1F8(node->field_14);
        func_0000A1F8(node->field_18);
        if (node->field_0C != 0) {
            resource_free(node->field_04);
            node->field_04 = 0;
        }
    }
}
