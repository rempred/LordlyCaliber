/*
 * Build and release effect model instances for scene nodes
 * and render queue records. Bind each node to its transform
 * and display lists, and select animated resources by frame.
 */
#include "game/effect_dispatch_e07.h"
#include "game/effect_model_e06_internal.h"

void func_00268400(s32 count, E06TransformOutput *input, E06TripleNode **nodes)
{
    s32 i;
    for (i = 0; i < count; i++) {
        if (*nodes != 0) {
            (*nodes)->unk04 = (s32)(input[i].m[3][0] * 30.0f);
            (*nodes)->unk08 = (s32)(input[i].m[3][1] * 30.0f);
            (*nodes)->unk0C = (s32)(input[i].m[3][2] * 30.0f);
        }
        nodes++;
    }
}

void func_00268478(s32 count, E06TransformOutput *output, float value)
{
    s32 i;
    for (i = 0; i < count; i++, output++) output->unk40 = value;
}

static inline void e06_create_nodes(E06Model *input, void **output)
{
    u32 i;
    for (i = 0; i < input->count; i++) {
        if (input->records[i].unk06 != 0) output[i] = func_00261D24();
        else output[i] = 0;
    }
}

void func_002684AC(E06Model *input, void **output)
{
    e06_create_nodes(input, output);
}

void func_00268530(E06Model *input, E06TransformOutput *matrices, E06Node **nodes)
{
    u32 i;
    E06Node *node;
    E06NodePayload *payload;
    E06Record *record;
    for (i = 0; i < input->count; i++) {
        if (nodes[i] != 0) {
            nodes[i]->unk00 = func_00263CE4;
            node = nodes[i];
            payload = &node->payload;
            bzero(payload, sizeof(*payload));
            record = &input->records[i];
            if (record->unk06 != 0) {
                payload->unk04 = &matrices[i];
                node->payload.unk14 = func_00260B0C(6, record->unk06, 0);
                if (node->payload.unk14 == 0) for (;;) {}
                if (record->unk00 != 0) {
                    payload->unk08 = func_00260B0C(5, record->unk00, 0);
                    if (payload->unk08 == 0) for (;;) {}
                }
                payload->unk10 = record->unk04;
                if (record->unk02 != 0 && !(record->unk02 & 0x8000)) {
                    payload->unk0C = func_00260B0C(4, record->unk02, 0);
                    if (payload->unk0C == 0) for (;;) {}
                }
            }
        }
    }
}

void func_00268678(E06State *state, s32 key)
{
    E06Model *model;
    s32 bytes;
    state->unk00 = key;
    model = func_002611F4(key);
    state->model = model;
    bytes = model->count * sizeof(E06TransformOutput);
    bytes += model->count * sizeof(void *);
    if (bytes & 0x3F) bytes = (bytes & ~0x3F) + 0x40;
    state->allocation = resource_alloc(bytes);
    bzero(state->allocation, bytes);
    state->matrices = state->allocation;
    state->nodes = (void **)((E06TransformOutput *)state->allocation + model->count);
    e06_create_nodes(model, state->nodes);
    state->unk10 = func_002617B0((struct ResourceBlock *)model);
    func_00268530(model, state->matrices, (E06Node **)state->nodes);
}

static inline void e06_clear_nodes(E06State *state)
{
    s32 count = state->model->count;
    void **nodes = state->nodes;
    s32 i;
    for (i = 0; i < count; i++) {
        if (nodes[i] != 0) {
            func_00261E30(nodes[i]);
            nodes[i] = 0;
        }
    }
}

void func_00268798(E06State *state)
{
    e06_clear_nodes(state);
}

void func_00268800(E06State *state)
{
    func_002619A4((struct ResourceBlock *)state->model);
    e06_clear_nodes(state);
    resource_free(state->allocation);
    func_00260C24(state->model);
}

static inline void e06_initialize_nodes(E06Model *input, E06TransformOutput *matrices, E06Node **nodes, u16 code, s32 offset)
{
    u32 i;
    E06Node *node;
    E06NodePayload *payload;
    E06Record *record;
    for (i = 0; i < input->count; i++) {
        if (nodes[i] != 0) {
            nodes[i]->unk00 = func_00263CE4;
            node = nodes[i];
            payload = &node->payload;
            bzero(payload, sizeof(*payload));
            record = &input->records[i];
            if (record->unk06 != 0) {
                payload->unk04 = &matrices[i];
                node->payload.unk14 = func_00260B0C(6, record->unk06, 0);
                if (node->payload.unk14 == 0) for (;;) {}
                if (record->unk00 != 0) {
                    payload->unk08 = func_00260B0C(5, record->unk00, 0);
                    if (payload->unk08 == 0) for (;;) {}
                }
                payload->unk10 = record->unk04;
                if (!(record->unk02 & 0x8000)) {
                    payload->unk0C = func_00260B0C(code, record->unk02 + offset, 0);
                    if (payload->unk0C == 0) for (;;) {}
                }
            }
        }
    }
}

void func_00268890(E06State *state, s32 key, u16 code, s32 offset, u16 unk10, s32 unk14)
{
    E06Model *model;
    s32 bytes;
    state->unk00 = key;
    model = func_002611F4(key);
    state->model = model;
    bytes = model->count * sizeof(E06TransformOutput);
    bytes += model->count * sizeof(void *);
    if (bytes & 0x3F) bytes = (bytes & ~0x3F) + 0x40;
    state->allocation = resource_alloc(bytes);
    bzero(state->allocation, bytes);
    state->matrices = state->allocation;
    state->nodes = (void **)((E06TransformOutput *)state->allocation + model->count);
    e06_create_nodes(model, state->nodes);
    state->unk10 = func_00261A44((struct ResourceBlock *)model, code, offset, unk10, unk14);
    e06_initialize_nodes(model, state->matrices, (E06Node **)state->nodes, code, offset);
}

void func_00268AD8(E06State *state, u16 code, s32 offset, u16 unk0C, s32 unk10)
{
    func_00261BD4((struct ResourceBlock *)state->model, code, offset, unk0C, unk10);
    e06_clear_nodes(state);
    resource_free(state->allocation);
    func_00260C24(state->model);
}

static inline void e06_create_render_nodes(E06Model *input, void **output)
{
    u32 i;
    for (i = 0; i < input->count; i++) {
        if (input->records[i].unk06 != 0) output[i] = func_00263074();
        else output[i] = 0;
    }
}

void func_00268B78(E06Model *input, void **output)
{
    e06_create_render_nodes(input, output);
}

void func_00268BFC(E06Model *input, E06TransformOutput *matrices, E06RenderNode **nodes)
{
    u32 i;
    E06RenderNode *node;
    E06RenderPayload *payload;
    E06Record *record;
    for (i = 0; i < input->count; i++) {
        if (nodes[i] != 0) {
            nodes[i]->unk04 = func_00263E10;
            node = nodes[i];
            payload = &node->payload;
            bzero(payload, sizeof(*payload));
            node->payload.unk00 = 2;
            record = &input->records[i];
            if (record->unk06 != 0) {
                payload->unk04 = &matrices[i];
                node->payload.unk14 = func_00260B0C(6, record->unk06, 0);
                if (node->payload.unk14 == 0) for (;;) {}
                if (record->unk00 != 0) {
                    payload->unk08 = func_00260B0C(5, record->unk00, 0);
                    if (payload->unk08 == 0) for (;;) {}
                }
                payload->unk10 = record->unk04;
                if (record->unk02 != 0 && !(record->unk02 & 0x8000)) {
                    payload->unk0C = func_00260B0C(4, record->unk02, 0);
                    if (payload->unk0C == 0) for (;;) {}
                }
            }
        }
    }
}

void func_00268D4C(E06State *state, s32 key)
{
    E06Model *model;
    s32 bytes;
    state->unk00 = key;
    model = func_002611F4(key);
    state->model = model;
    bytes = model->count * sizeof(E06TransformOutput);
    bytes += model->count * sizeof(void *);
    if (bytes & 0x3F) bytes = (bytes & ~0x3F) + 0x40;
    state->allocation = resource_alloc(bytes);
    bzero(state->allocation, bytes);
    state->matrices = state->allocation;
    state->nodes = (void **)((E06TransformOutput *)state->allocation + model->count);
    e06_create_render_nodes(model, state->nodes);
    state->unk10 = func_002617B0((struct ResourceBlock *)model);
    func_00268BFC(model, state->matrices, (E06RenderNode **)state->nodes);
}

static inline void e06_clear_render_nodes(E06State *state)
{
    s32 count = state->model->count;
    void **nodes = state->nodes;
    s32 i;
    for (i = 0; i < count; i++) {
        if (nodes[i] != 0) {
            func_002630CC(nodes[i]);
            nodes[i] = 0;
        }
    }
}

void func_00268E6C(E06State *state)
{
    e06_clear_render_nodes(state);
}

void func_00268ED4(E06State *state)
{
    func_002619A4((struct ResourceBlock *)state->model);
    e06_clear_render_nodes(state);
    resource_free(state->allocation);
    func_00260C24(state->model);
}

static inline s32 e06_select_pair(s32 value, E06ResourcePair *pairs)
{
    s32 i = 0;
    for (;;) {
        if (pairs[i].unk00 == -1 && pairs[i].unk02 == 0) {
            i--;
            if (i < 0) i = 0;
            break;
        }
        if (value == pairs[i].unk00) break;
        if (value < pairs[i].unk00) {
            i--;
            if (i < 0) i = 0;
            break;
        }
        i++;
    }
    return pairs[i].unk02;
}

void func_00268F64(s32 value, E06Model *input, E06Node **nodes)
{
    u32 i;
    u16 code;
    E06NodePayload *payload;
    if (value <= input->unk00) {
        for (i = 0; i < input->count; i++) {
            if (nodes[i] != 0) {
                code = input->records[i].unk02;
                payload = &nodes[i]->payload;
                if (code & 0x8000) {
                    payload->unk0C = func_002637DC(7, e06_select_pair(value, input->pairs[code & 0x7FFF]));
                }
            }
        }
    }
}

void func_0026909C(s32 value, E06Model *input, E06Node **nodes, u16 resourceCode, s32 offset)
{
    u32 i;
    u16 code;
    E06NodePayload *payload;
    if (value <= input->unk00) {
        for (i = 0; i < input->count; i++) {
            if (nodes[i] != 0) {
                code = input->records[i].unk02;
                payload = &nodes[i]->payload;
                if (code & 0x8000) {
                    payload->unk0C = func_002637DC(resourceCode, e06_select_pair(value, input->pairs[code & 0x7FFF]) + offset);
                }
            }
        }
    }
}

void func_002691EC(s32 value, E06Model *input, E06RenderNode **nodes)
{
    u32 i;
    u16 code;
    E06RenderPayload *payload;
    if (value <= input->unk00) {
        for (i = 0; i < input->count; i++) {
            if (nodes[i] != 0) {
                code = input->records[i].unk02;
                payload = &nodes[i]->payload;
                if (code & 0x8000) {
                    payload->unk0C = func_002637DC(7, e06_select_pair(value, input->pairs[code & 0x7FFF]));
                }
            }
        }
    }
}

void func_00269324(E06RepackStateA *state)
{
    E06RepackedA local;
    state->callback = func_0026a204;
    bcopy(state->m, local.m, sizeof(local.m));
    bcopy(state->unk68, local.unk48, sizeof(local.unk48));
    local.unk40 = state->unk5C;
    local.unk44 = state->unk66;
    local.unk60 = state->unk80;
    local.unk62 = state->unk82;
    local.unk64 = state->unk84;
    local.unk68 = state->unk88;
    local.unk6C = state->unk8C;
    bcopy(&local, state->m, sizeof(local));
}

void func_002693C4(E06RepackStateB *state)
{
    E06RepackedB local;
    state->callback = func_00269470;
    bcopy(state->m, local.m, sizeof(local.m));
    bcopy(state->unk64, local.unk4C, sizeof(local.unk4C));
    local.unk40 = state->unk5C;
    local.unk4A = state->unk60;
    local.unk64 = state->unk7C;
    local.unk66 = state->unk7E;
    local.unk68 = state->unk80;
    local.unk6C = state->unk84;
    local.unk70 = state->unk88;
    bcopy(&local, state->m, sizeof(local));
}
