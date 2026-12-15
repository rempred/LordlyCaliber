#ifndef OB64_COMMON_BCOPY_H
#define OB64_COMMON_BCOPY_H

/*
 * N64 libultra bcopy at ROM 0x23460 / RAM 0x80093060.
 * Takes (source, destination, signed length) and returns original destination on both exits.
 */
extern void *bcopy(const void *source, void *destination, int length);
void bzero(void *, int);

#endif
