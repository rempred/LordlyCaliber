#include "game/cold_boot_071280.h"
#include "common/types.h"

typedef struct {
    const char *labels[15];
} LabelTable;

extern const LabelTable D_801A25B0;
extern const char D_801A25EC[];
extern u8 *D_801951AC;
extern int func_000238B0(char *, const char *, ...);
extern void D_80179034(void *, int, int);

void func_00076b64(s32 x, s32 y)
{
    LabelTable table = D_801A25B0;
    char text[0x38];

    func_000238B0(text, D_801A25EC, table.labels[D_801951AC[0xAE] - 1], D_801951AC[0xAF]);
    D_80179034(text, x, y);
}
