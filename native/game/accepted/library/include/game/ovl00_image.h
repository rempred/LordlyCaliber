#ifndef OB64_GAME_OVL00_IMAGE_H
#define OB64_GAME_OVL00_IMAGE_H

#include "common/types.h"

struct NUScTask_s;
void *func_00066e10(void *source);
s32 func_000670dc(u32 selector);
void func_00067320(s32 selection);
s32 func_00067570(u32 format, u8 *part);
s32 func_00067600(u32 selector);
void *func_00067844(void *source);
void func_00067b48(void);
void *func_00067da4(u32 resource);
void func_000680f0(s8 mode, s32 data, s16 width, s16 height);
void func_000687bc(struct NUScTask_s *task);
s32 func_00069328(u8 *data, u8 owned, u8 mode);
void *func_0006947c(void);

/* Existing callers use these address aliases for the same overlay entries. */
s32 func_80198360(u32 selector);
void func_801988A8(void);
void *func_80198B04(u32 resource);
void D_8019951C(struct NUScTask_s *task);

#endif
