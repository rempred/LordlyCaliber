#include "game/scenario_1b_scene.h"

extern u8 D_8021C7CC;
extern float *D_8018F58C;
extern const double D_8021C820, D_8021C828, D_8021C830, D_8021C838;
void *resource_alloc(u32);
s32 rand(void);

void func_001B2670(void)
{
    ParticleNode *tail = 0;
    ParticleNode *node = D_8021CB28;
    u8 group, pair;
    s32 i;
    while (node) {
        tail = node;
        node = node->next;
    }
    node = resource_alloc(sizeof(*node));
    if (tail)
        tail->next = node;
    else
        D_8021CB28 = node;
    node->previous = tail;
    node->next = 0;
    node->active = 1;
    node->field01 = 0;
    node->field02 = 0;
    node->duration = rand() % 10 + 36;
    node->count = 24;
    group = rand() % 3;
    if ((group == D_8021C7CC) & (group != 1))
        group = group + 1 >= 3 ? 0 : group + 1;
    D_8021C7CC = group;
    if (group == 1)
        node->duration += 8;
    node->x = D_8021C830 - (rand() % 21) * D_8021C820 - group * D_8021C828;
    if (*D_8018F58C < D_8021C838)
        node->y = 10.0f;
    else
        node->y = 3.0f;
    pair = rand() % 4;
    for (i = 0; i < 0x38; i++) {
        s32 first_low = pair * 2 + rand() % 2;
        s32 first_high = (rand() % 8) * 16;
        u8 second_low;
        s32 second_high;
        if (i & 3)
            second_low = rand() % 13;
        else
            second_low = rand() % 3 + 13;
        second_high = (rand() % 8) * 16;
        node->first[i] = first_low | first_high;
        node->second[i] = second_low | second_high;
    }
}
