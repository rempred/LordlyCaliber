#include "common/types.h"

typedef struct {
    u8 field_00[0x10];
    void *first;
} MapResourcePart;

typedef struct {
    u8 field_00[0x30];
    u8 parts[2 * 0x14 + 4];
} MapResourceEntry;

extern u8 *D_801FDA3C;
extern void *D_801FDA50, *D_801FDA5C;
extern u16 D_801FDA32;
extern MapResourceEntry **D_801FDA34;
extern void *resource_free(void *pointer);
extern void func_00145CF4(void);
extern void func_0014AA40(void);
extern void func_001459EC(void);

void func_001495D4(void)
{
    s32 i;
    resource_free(D_801FDA3C);
    func_00145CF4();
    resource_free(D_801FDA50);
    D_801FDA50 = 0;
    resource_free(D_801FDA5C);
    D_801FDA5C = 0;
    func_0014AA40();
    func_001459EC();
    for (i = 0; i < D_801FDA32; i++) {
        MapResourceEntry *entry = D_801FDA34[i];
        if (entry) {
            u32 part;
            u8 *parts = entry->parts;
            for (part = 0; part < 2; part++) {
                void **pair = (void **)(part * sizeof(MapResourcePart) + (s32)parts);
                pair += 4;
                resource_free(pair[0]);
                resource_free(pair[1]);
            }
            resource_free(entry);
        }
    }
    resource_free(D_801FDA34);
}
