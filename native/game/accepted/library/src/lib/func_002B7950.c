#include "game/dispatch_ribbon.h"

#define INDEX(v) ((u32)((v) * 2) & 0xFF)
#define TRIANGLE(a, b, c) ((INDEX(a) << 16) | (INDEX(b) << 8) | INDEX(c))
#define EMIT_QUAD() { \
    CombatDrawCommand *command = cursor++; \
    command->first = 0x06000000 | TRIANGLE(vertex, vertex + 2, vertex + 3); \
    command->second = TRIANGLE(vertex, vertex + 3, vertex + 1); \
}
#define LOAD_VERTICES(n) { \
    CombatDrawCommand *command = cursor++; \
    command->first = 0x01000000 | (((u32)(n) & 0xFF) << 12) | (((u32)(n) & 127) << 1); \
    command->second = (u32)vertices; \
}

void func_002B7950(DispatchRibbon *ribbon, CombatDrawCommand **display_list, s32 buffer)
{
    RibbonVertex *vertices = ribbon->vertices[buffer];
    CombatDrawCommand *cursor = *display_list;
    s32 batch, vertex, strip_vertices;

    for (batch = 0; batch < ribbon->pairs / 14; batch++) {
        LOAD_VERTICES(30);
        for (vertex = 0; vertex < 28; vertex += 2)
            EMIT_QUAD();
        vertices += 28;
    }
    batch = ribbon->pairs % 14;
    strip_vertices = batch * 2;
    batch = strip_vertices + 2;
    LOAD_VERTICES(batch);
    for (vertex = 0; vertex < batch - 2; vertex += 2)
        EMIT_QUAD();
    *display_list = cursor;
}
