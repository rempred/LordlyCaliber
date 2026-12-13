#ifndef LC_EFFECT_STATE_H
#define LC_EFFECT_STATE_H
#include "battle-state.h"
#include "game/effect_runtime_e03_internal.h"

/* LCFX0003 wraps a visual and an audio table with offsets from its own
 * start. LCFX0002 edits native artwork. Imported frames start at byte 32. */
typedef struct {
    u32 offset, packed;
    u16 hold, reserved;
    u32 size;
} EffectFrame;

typedef struct {
    u32 key, reserved, offset, size;
    u8 metadata[32];
    s16 hue;
    u16 reserved32;
    u32 color;
    u8 padding[8];
} EffectArtwork;

typedef struct {
    s16 scale[4], translation[4];
} EffectViewport;

typedef struct {
    u16 color_mode;
    s16 hue;
    u32 color;
    u16 scale;
    s16 x, y;
    u16 count;
    u32 elapsed, running;
    u8 reserved[8];
    EffectViewport viewport, original;
    EffectArtwork artwork[1];
} EffectEdits;

struct EffectHeader {
    u32 signature, version, size;
    union {
        struct {
            u32 visual, audio;
        } offsets;
        struct {
            u16 imported, donor, reserved, delay;
            union {
                struct {
                    u16 width, height;
                } image;
                struct {
                    u16 duration, start;
                } motion;
            } layout;
            s16 x, y;
            u16 frames_or_easing;
            u8 placement, format;
            union {
                EffectFrame frames[1];
                EffectEdits edits;
            } content;
        } visual;
    } data;
};

typedef int (*DrawCallback)(void *);
typedef struct {
    u32 id;
    E03Callback94 callback;
} GraphicOwner;
typedef struct {
    u32 active_id, tasks[256];
    GraphicOwner graphics[256];
    u32 packets[256], screens[256];
    DrawCallback packet_draw[256];
    E03RenderCallback screen_draw[256];
    u32 cache[256], bypass_audio;
} EffectState;
typedef char EffectStateSize[sizeof(EffectState) <= 8208 ? 1 : -1];
typedef char EffectArtworkSize[sizeof(EffectArtwork) == 64 ? 1 : -1];
extern EffectState lc_effect_state;
extern u32 *g_display_list_cursor;
EffectHeader *lc_audio_base(EffectHeader *);
void lc_audio_start(EffectHeader *, int);
#endif
