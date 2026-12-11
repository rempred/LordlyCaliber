#include "game/descriptor_15_tasks.h"

typedef struct {
    u8 *text;
    s16 x, y;
    s16 alpha;
    u8 kind;
    u8 flags;
} Descriptor15Caption;

typedef struct {
    s32 index;
    s32 delay;
    Descriptor15Caption *captions;
} Descriptor15Sequence;

typedef struct {
    u8 *text;
    u8 kind;
    u8 pad05[3];
    s32 delay;
} Descriptor15Cue;

extern Descriptor15Cue D_801B8D00[];
extern s16 D_801BA560;
void func_001E920C(s32 index);

static inline void set_caption(Descriptor15Caption *caption, Descriptor15Sequence *sequence, s32 x, s32 y)
{
    u8 *text = D_801B8D00[sequence->index].text;
    caption->x = x;
    caption->y = y;
    caption->alpha = 0;
    caption->text = text;
    caption->kind = D_801B8D00[sequence->index].kind;
}

static inline void start_caption(Descriptor15Sequence *sequence, s32 slot, s32 x, s32 y)
{
    Descriptor15Caption *caption = &sequence->captions[slot];
    caption->flags |= 1;
    set_caption(caption, sequence, x, y);
    sequence->index++;
}

static inline void scroll_caption(Descriptor15Sequence *sequence, s32 index)
{
    Descriptor15Caption *caption = &sequence->captions[index];
    if (caption->flags & 1) {
        s32 alpha = caption->alpha;
        if (--caption->y < 40) {
            alpha -= 7;
            if (alpha < 0) {
                alpha = 0;
            }
        } else if (caption->y < 220) {
            alpha += 5;
            if (alpha > 255) {
                alpha = 255;
            }
        }
        caption->alpha = alpha;
        if (caption->y < -16) {
            caption->flags ^= caption->flags;
        }
    }
}

static inline s16 fade_caption(Descriptor15Interpolation *control, Descriptor15Caption *caption, s16 target)
{
    control->target = target;
    control->frames = 34;
    control->value = &caption->alpha;
    return func_001E0A38();
}

static inline void pause_sequence(Descriptor15Task *task, s16 delay, u16 next)
{
    task->delay = delay;
    task->resume_state = next;
    task->state = 0;
}

s32 func_001E21D4(u16 state, Descriptor15Task *task)
{
    Descriptor15TaskScene *scene = D_801B94B8;
    Descriptor15Interpolation *control = &scene->interpolation;
    Descriptor15Sequence *sequence = (Descriptor15Sequence *)((u8 *)task + 0x18);
    Descriptor15Caption *caption;
    Descriptor15Task *secondary;
    s16 index;
    u8 kind;

    switch (state) {
    case 0x11:
        resource_free(sequence->captions);
        task->callback = 0;
        task->waiting = 0;
        task->next = D_801BA5D8;
        D_801BA5D8 = task - D_801BA6E4;
        D_801B94B8->task = 0;
        break;
    case 0x10:
        sequence->captions = resource_alloc(20 * sizeof(Descriptor15Caption));
        sequence->index = 0;
        D_801BA560 = 4;
        for (index = 0; index < 20; index++) {
            caption = &sequence->captions[index];
            caption->flags ^= caption->flags;
        }
        task->state = 0x100;
        break;
    case 0x100:
        start_caption(sequence, 18, 90, 100);
        sequence->delay = D_801B8D00[sequence->index].delay;
        start_caption(sequence, 19, 87, 125);
        sequence->delay = D_801B8D00[sequence->index].delay;
        pause_sequence(task, 60, 0x101);
        break;
    case 0x101:
        if (fade_caption(control, &sequence->captions[18], 255)) {
            func_001E920C(0);
            func_001E920C(1);
            func_001E920C(2);
            func_001E920C(3);
            pause_sequence(task, 10, 0x102);
        }
        break;
    case 0x102:
        if (fade_caption(control, &sequence->captions[19], 255)) {
            secondary = start_task(func_001E1FA0);
            D_801B94B8->secondary = secondary;
            pause_sequence(task, 80, 0x103);
        }
        break;
    case 0x103:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                for (index = 0; index < 20; index++) {
                    caption = &sequence->captions[index];
                    if (caption->flags == 0) {
                        break;
                    }
                    if (index == 19) {
                        caption = sequence->captions;
                    }
                }
                kind = D_801B8D00[sequence->index].kind;
                if (kind == 1) {
                    set_caption(caption, sequence, 75, 240);
                } else if (kind == 2) {
                    set_caption(caption, sequence, 95, 240);
                } else if (kind == 5) {
                    set_caption(caption, sequence, 63, 240);
                }
                caption->flags |= 1;
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
            } else if (D_801B8D00[sequence->index].kind == 7) {
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
                for (index = 18; index < 20; index++) {
                    caption = &sequence->captions[index];
                    kind = D_801B8D00[sequence->index].kind;
                    if (kind == 1) {
                        set_caption(caption, sequence, 75, 120);
                    } else if (kind == 2) {
                        set_caption(caption, sequence, 95, 140);
                    }
                    caption->flags |= 1;
                    sequence->index++;
                }
                task->state = 0x104;
            } else if (D_801B8D00[sequence->index].kind == 0) {
                sequence->index++;
                sequence->delay = 68;
                task->state = 0x105;
            }
        }
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x104:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            fade_caption(control, &sequence->captions[18], 255);
            if (fade_caption(control, &sequence->captions[19], 255)) {
                func_001E920C(D_801BA560++);
                task->state = 0x103;
            }
        }
        for (index = 0; index < 18; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x105:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                start_caption(sequence, 10, 70, 240);
                start_caption(sequence, 11, 119, 280);
                caption = &sequence->captions[12];
                caption->flags |= 1;
                caption->text = D_801B8D00[sequence->index].text;
                caption->x = 117;
                caption->y = 430;
                caption->alpha = 0;
                caption->kind = D_801B8D00[sequence->index].kind;
                sequence->index++;
                start_caption(sequence, 13, 99, 450);
                start_caption(sequence, 14, 109, 470);
                sequence->delay = 0;
            } else if (sequence->captions[12].y < 90) {
                sequence->delay = 102;
                task->state = 0x106;
            }
        }
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x106:
        if (--sequence->delay <= 0) {
            sequence->delay = 0;
            for (index = 12; index < 15; index++) {
                caption = sequence->captions;
                caption += index;
                if (fade_caption(control, caption, 0)) {
                    task->state = 0x11;
                }
            }
        }
        break;
    }
    return 0;
}
