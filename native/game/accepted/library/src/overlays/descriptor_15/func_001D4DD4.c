#include "game/descriptor_15_animation.h"
#include "game/descriptor_15_image_scene.h"

void func_001D01F0(void *set);
void bzero(void *destination, s32 bytes);

typedef struct {
    s32 key;
    SkelCE *set;
} CachedSet;

extern u8 *D_801B81B0;

static inline CachedSet *find_set(s32 key)
{
    CachedSet *entries = *(CachedSet **)(D_801B81B0 + 0x814);
    s32 i;
    for (i = 0; i < 7; i++) {
        CachedSet *entry = &entries[i];
        if (entry->key == key) return entry;
    }
    return 0;
}

static inline CachedSet *reserve_set(void)
{
    s32 i;
    for (i = 0; i < 7; i++) {
        CachedSet *entry = &(*(CachedSet **)(D_801B81B0 + 0x814))[i];
        if (entry->key == 0) {
            if (entry->set != 0) {
                resource_free(entry->set);
                entry->set = 0;
            }
            return entry;
        }
    }
    return 0;
}

static inline SkelCE *load_set(s32 key)
{
    CachedSet *entry = find_set(key);
    if (entry != 0) return entry->set;
    entry = reserve_set();
    entry->key = key;
    entry->set = func_001CED40(0x322952, key);
    func_001D01F0(entry->set);
    return entry->set;
}

void func_001D4DD4(Descriptor15Resources *resources, s32 key)
{
    u32 bytes;

    resources->set = load_set(key);
    bytes = resources->set->n * sizeof(Descriptor15Transform) + resources->set->n * sizeof(Descriptor15Slot *);
    if (bytes & 63) {
        bytes = (bytes & ~63u) + 64;
    }
    resources->allocation = resource_alloc(bytes);
    bzero(resources->allocation, bytes);
    resources->transforms = (Descriptor15Transform *)resources->allocation;
    resources->slots = (Descriptor15Slot **)(resources->allocation + resources->set->n * sizeof(Descriptor15Transform));
    func_001D0348(resources->set, (void **)resources->slots);
    func_001D4C90(resources->set, resources->transforms, resources->slots, key);
}
