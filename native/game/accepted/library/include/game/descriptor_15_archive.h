#ifndef OB64_DESCRIPTOR_15_ARCHIVE_H
#define OB64_DESCRIPTOR_15_ARCHIVE_H

#include "common/types.h"

typedef struct {
    u32 signature;
    u32 count;
    u32 flags;
    u32 field0C;
} Descriptor15Archive;

extern Descriptor15Archive *D_801B8BE0;
void *save_menu_load_archive_entry(u32 index);

#endif
