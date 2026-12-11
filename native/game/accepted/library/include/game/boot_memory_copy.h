#ifndef OB64_BOOT_MEMORY_COPY_H
#define OB64_BOOT_MEMORY_COPY_H

void memcpy_aligned(void *destination, const void *source, unsigned int count);
/* Existing link-map alias at the same boot entry. */
void func_80080998(void *destination, const void *source, unsigned int count);

#endif
