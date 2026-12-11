#include "common/types.h"
#include "common/syncprintf.h"

extern signed char g_lha_bad_table_fmt[];
extern signed char g_lha_bad_table_prefix[];

void func_0000BF90(const u8 *name, const u8 *message)
{
    func_00023940((const char *)g_lha_bad_table_fmt, (const char *)g_lha_bad_table_prefix,
                  (const char *)name, (const char *)message);
}
