#include "game/boot_archive_record.h"
#include "game/ovl03_block.h"

extern u32 resource_read_header_size(u32 key);
extern void *func_00001330(u32 size);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 func_801AB720(void *buffer);

extern void *g_resource_context_output;

void boot_resource_node_overlay_context_materialize(ResourceNode28 *node)
{
    node->field_0C = func_00009CB4(node->field_0C, 0);
    if (g_boot_resource_context->field_04 == 0) {
        if (node->field_04 == 0) {
            node->field_08 = resource_read_header_size(node->field_00);
            if (node->field_08 != 0) {
                resource_dma_read(
                    (node->field_04 = func_00001330(node->field_08)),
                    node->field_00);
            }
        }
        if (node->field_04 != 0) {
            u32 size;

            size = func_801AB720(node->field_04);
            g_boot_resource_context->field_08 = size;
            g_boot_resource_context->field_04 = func_00001330(size);
            func_801AB74C(g_boot_resource_context->field_04, node->field_04);
            g_boot_resource_context->field_0C = 3;
        }
    }
    {
        ContextNode24 *context = g_boot_resource_context;
        u32 output = context->field_08;

        /* KMC 2.7.2: keep context live through output's register allocation.
         * The late jump pass merges these identical stores and removes the
         * condition, leaving one unconditional load/store with output in v1.
         * A direct assignment reuses v0 for output. This is no null guard:
         * the field read above still requires a valid context.
         */
        if (context) {
            g_resource_context_output = (void *)output;
        } else {
            g_resource_context_output = (void *)output;
        }
    }
}


