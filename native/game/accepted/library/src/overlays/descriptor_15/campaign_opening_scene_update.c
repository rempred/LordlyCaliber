/*
 * Advance the scripted opening, including its fades and skip sequence.
 * Update panel motion, camera angles, sprite commands and animations,
 * then discard sprite parts whose timers expire.
 */
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_sprite.h"
#include "game/descriptor_15_image.h"
#include "game/cold_boot_loader_options.h"
#include "game/army_org_list_cursor.h"

typedef struct {
    SizeCE *image;
    s16 alpha, duration, frame, x, y, pad0E;
} FadeSlot;

/* This prefix ends where Descriptor15AnimationList.items begins. */
typedef struct {
    Descriptor15Panel panels[12];
    FadeSlot slots[13];
    s32 state_timer;
    s32 selected;
} FadeScene;

extern s32 D_801BA6EC;
extern u8 D_801BA6E1;
extern float D_801B81B4, D_801B81B8, D_801B81BC, D_801B81C0, D_801B81C4, D_801B81C8;
extern float D_801B81CC, D_801B81D0, D_801B81D4;
float __builtin_sqrtf(float value);
float func_0002d3e0(float horizontal, float depth);
s32 story_event_read_masked_rom_word(s32 mask);
s32 func_001D7808(void);
/* Fixed-address entry func_001D7258 in the func_001D7210 owner. */
void func_001D7258(void);
void func_001D52E8(void);
void func_001D5E08(Descriptor15Panel *panel);
void *resource_free(void *buffer);

static inline FadeScene *fade_scene(void)
{
    return (FadeScene *)D_801B81B0;
}

static inline void advance_fade(FadeSlot *slot)
{
    if (slot->duration != 0) {
        s32 alpha = slot->frame * 255 / slot->duration;
        slot->alpha = alpha;
        slot->frame++;
        if (slot->frame > slot->duration) slot->frame = slot->duration;
    }
}

static inline void update_camera(void)
{
    float dy = D_801B81B8 - D_801B81C4;
    float dx = D_801B81B4 - D_801B81C0;
    float dz = D_801B81BC - D_801B81C8;
    float distance, angle;
    double pi;
    D_801B81D4 = 0.0f;
    distance = __builtin_sqrtf(dy * dy + dx * dx);
    angle = func_0002d3e0(distance, dz) * 180.0f;
    pi = 3.141592653589793;
    D_801B81CC = (double)angle / pi + (-90.0);
    D_801B81D0 = (double)(func_0002d3e0(dx, dz) * 180.0f) / pi;
}

static inline Descriptor15Panel *get_panel(u32 index)
{
    if (index < 13) {
        Descriptor15Panel *panel = &fade_scene()->panels[index];
        if (panel->active) return panel;
    }
    return 0;
}

static inline void update_parts(void)
{
    u32 sprite_index, part;
    if (D_801BA6F8) {
        for (sprite_index = 0; sprite_index < 10; sprite_index++) {
            Descriptor15Sprite *sprite = (Descriptor15Sprite *)D_801BA6F8 + sprite_index;
            if (sprite->id != 0) {
                for (part = 0; part < sprite->count; part++) {
                    if (sprite->parts[part] && --sprite->timers[part] == 0) {
                        resource_free(sprite->parts[part]);
                        sprite->parts[part] = 0;
                    }
                }
            }
        }
    }
}

static inline void position_slot(s32 selected, s16 x, s16 y)
{
    if (selected < 10) {
        FadeSlot *slot = &fade_scene()->slots[selected];
        slot->x = x + 3;
        slot->y = y + 5;
    }
}

s32 func_001D8054(void)
{
    s32 i;
    switch (D_801BA6EC) {
    case 0:
        D_801BA6EC = 1;
        func_0003FE5C(D_800E9C0A.b7 == 0);
        break;
    case 1:
        if (++fade_scene()->state_timer == 20) D_801BA6EC = 2;
        break;
    case 2:
        break;
    case 3:
        if (--fade_scene()->state_timer == 0) D_801BA6EC = 4;
        break;
    case 4:
        return 1;
    }
    func_001D7808();
    func_001D7258();
    {
        /* KMC keeps a byte offset and the slot count in separate registers. */
        u32 slot = 0;
        u8 *base = D_801B81B0;
        u32 offset = sizeof(fade_scene()->panels);

        while (slot < 13) {
            advance_fade((FadeSlot *)&base[offset]);
            slot++;
            offset += sizeof(FadeSlot);
        }
    }
    update_camera();
    for (i = 0; i < 12; i++) {
        Descriptor15Panel *panel = get_panel(i);
        if (panel != 0) func_001D5E08(panel);
    }
    {
        FadeScene *scene = fade_scene();
        position_slot(scene->selected, scene->slots[10].x, scene->slots[10].y);
    }
    func_001D52E8();
    update_parts();
    if (story_event_read_masked_rom_word(2)) {
        if (!D_801BA6E1) {
            if (D_800E8100 && (u32)(D_801BA6EC - 1) < 2) {
                if (D_801BA6EC == 1) D_801BA6EC = 2;
                D_801BA6E1 = 1;
            }
        } else if (fade_scene()->state_timer == 0 || --fade_scene()->state_timer == 0) {
            D_801BA6EC = 4;
        }
    }
    return 0;
}
