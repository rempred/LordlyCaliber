#ifndef OB64_DESCRIPTOR_15_TASKS_H
#define OB64_DESCRIPTOR_15_TASKS_H

#include "common/types.h"

typedef struct Descriptor15Task Descriptor15Task;
typedef s32 (*Descriptor15TaskCallback)(u16 state, Descriptor15Task *task);

struct Descriptor15Task {
    s32 field00;
    u16 state;
    u16 next;
    Descriptor15TaskCallback callback;
    u16 resume_state;
    s16 delay;
    s16 waiting;
    u8 pad12[0x46];
};

typedef struct {
    s16 *value;
    s16 target;
    u8 pad06[2];
    s32 frames;
} Descriptor15Interpolation;

typedef struct {
    u32 state;
    s32 field04;
    Descriptor15Task *task;
    Descriptor15Task *secondary;
    Descriptor15Interpolation interpolation;
    struct Descriptor15TaskSlot {
        void *data;
        u8 pad04[0x20];
    } slots[4];
    u8 *records;
    u8 padB0[0x20];
    void *fieldD0;
    u8 padD4[0x20];
} Descriptor15TaskScene;

extern Descriptor15TaskScene *D_801B94B8;
extern void *D_801B94BC;
extern u16 D_801BA5D8;
extern s16 D_801BA5DA;
extern Descriptor15Task *D_801BA6E4;

static inline Descriptor15Task *start_task(Descriptor15TaskCallback callback)
{
    Descriptor15Task *task = 0;
    if (D_801BA5D8 != 0xFFFF) {
        task = &D_801BA6E4[D_801BA5D8];
        D_801BA5D8 = task->next;
    }
    if (task != 0) {
        task->callback = callback;
        task->waiting = 0;
        callback(0x10, task);
    }
    return task;
}

void *resource_alloc(u32 size);
void *resource_free(void *allocation);

s16 cutscene_caption_step_fade(void);
void cutscene_caption_draw_atlas_text(u8 *text, s32 x, s32 y);
void cutscene_caption_draw_record_text(u8 *text, s32 x, s32 y);
void cutscene_caption_draw_atlas_glyph(s32 character, s32 x, s32 y);
void cutscene_caption_draw_image(s32 kind, s32 x, s32 y);
void cutscene_caption_draw_active_entries(Descriptor15Task *task);
s32 cutscene_slide_fade_task(u16 state, Descriptor15Task *task);
s32 cutscene_caption_sequence_task(u16 state, Descriptor15Task *task);

#endif
