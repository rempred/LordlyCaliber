#include "game/descriptor_15_tasks.h"

void func_001E91C0(void);
void func_0004f1bc(void);
void func_001E9154(void);

void func_001E3004(void)
{
    Descriptor15TaskScene *scene;
    s16 index;

    func_001E91C0();
    scene = D_801B94B8;
    if (scene->fieldD0 != 0) {
        resource_free(scene->fieldD0);
        scene->fieldD0 = 0;
    }
    scene = D_801B94B8;
    if (scene->records != 0) {
        resource_free(scene->records);
        scene->records = 0;
    }
    for (index = 0; index < 4; index++) {
        void **slot = &D_801B94B8->slots[index].data;
        if (*slot != 0) {
            resource_free(*slot);
            *slot = 0;
        }
    }
    func_0004f1bc();
    if (D_801B94BC != 0) {
        resource_free(D_801B94BC);
        D_801B94BC = 0;
    }
    resource_free(D_801B94B8);
    D_801B94B8 = 0;
    func_001E9154();
}
