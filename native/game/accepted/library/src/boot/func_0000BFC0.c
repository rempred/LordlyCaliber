#include "common/types.h"
#include "common/syncprintf.h"

extern signed char g_lha_bad_table_fmt[];
extern signed char g_lha_diag_prefix[];
extern signed char g_lha_bad_table_suffix[];

void func_0000BFC0(const u8 *message)
{
    func_00023940((const char *)g_lha_bad_table_fmt, (const char *)g_lha_diag_prefix,
                  (const char *)g_lha_bad_table_suffix, (const char *)message);
}
