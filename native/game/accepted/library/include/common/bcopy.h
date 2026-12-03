#ifndef OB64_COMMON_BCOPY_H
#define OB64_COMMON_BCOPY_H

/*
 * N64 libultra bcopy at ROM 0x23460 / RAM 0x80093060 (asm/original/rev0/lib/memcpy.s).
 * Takes (source, destination, signed length) and returns original destination on both exits.
 * Keep all four accepted relocation spellings reconciled to this canonical ABI.
 */
extern void *bcopy(const void *source, void *destination, int length);
extern void *memcpy(const void *source, void *destination, int length);
extern void *func_00023460(const void *source, void *destination, int length);
extern void *func_80093060(const void *source, void *destination, int length);

#endif
