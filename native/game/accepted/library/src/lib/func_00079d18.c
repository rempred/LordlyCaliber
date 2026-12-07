#include "game/cold_boot_loader_79730.h"

extern u16 D_80196A9C[4];
void func_000838d0(void);
void func_000466f4(void);
void func_00019e10(void);
void *resource_free(void *buffer);

void func_00079d18(void)
{
    func_000838d0();
    func_000466f4();
    D_80196A9C[0] = D_80197AF8->x;
    D_80196A9C[1] = D_80197AF8->y;
    D_80196A9C[2] = D_80197AF8->offsetX;
    D_80196A9C[3] = D_80197AF8->offsetY;
    func_00019e10();
    resource_free(D_80197AF8->buffer3C);
    resource_free(D_80197AF8->buffer34);
    resource_free(D_80197AF8->buffer18);
    resource_free(D_80197AF8->buffer14);
    resource_free(D_80197AF8->buffer20);
    resource_free(D_80197AF8->buffer1C);
    resource_free(D_80197AF8->buffer24);
    resource_free(D_80197AF8->buffer2C);
    resource_free(D_80197AF8->palette);
    resource_free(D_80197AF8->buffer38);
    resource_free(D_80197AF8->buffer0C);
    resource_free(D_80197AF8->buffer10);
    resource_free(D_80197AF8->buffer28);
    resource_free(D_80197AF8->buffer04);
    resource_free(D_80197AF8->buffer00);
    resource_free(D_80197AF8);
    D_80197AF8 = 0;
}
