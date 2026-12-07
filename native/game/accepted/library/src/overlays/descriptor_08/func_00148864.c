#include "game/ovl08_marker_scene.h"
#include "game/ovl08_sprite.h"

typedef struct {
    u8 id, flags, members[5], pad_07[2], field_09, pad_0a;
} MarkerGroup;
typedef struct {
    void (*draw)(void *);
    void *transform;
    u8 alpha, side, group, variant, pulse;
} GroupSprite;
typedef struct Ovl08TileSprite Ovl08TileSprite;
extern void func_0014CC8C(Ovl08Sprite *sprite);
extern void func_0014D050(Ovl08Sprite *sprite);
extern void func_0014D410(Ovl08Sprite *sprite);
extern void func_0014D7F0(Ovl08TileSprite *sprite);
extern void func_00146CB0(void *animation, void *marker);
extern void func_00145D9C(s32 callback);
extern void func_00145D3C(void);
extern u8 D_800E9C14;
extern MarkerGroup D_801969B8[];

void func_00148864(s32 count, Ovl08Marker **visible)
{
    s32 i, j;
    Ovl08Marker *marker;
    {
        s32 i, j;
        Ovl08Marker *marker = 0;
        for (i = 0; i < count - 1; i++) {
            for (j = i + 1; j < count; j++) {
                s32 right = OVL08_PROJECTION(visible[j])->sort_key;
                s32 left = OVL08_PROJECTION(visible[i])->sort_key;
                if ((right == left && (u16)visible[j]->priority < (u16)visible[i]->priority) ||
                    right < left) {
                    marker = visible[j];
                    visible[j] = visible[i];
                    visible[i] = marker;
                }
            }
        }
        if (D_801F3658 != -1) {
            Ovl08SceneUnit *selected = (Ovl08SceneUnit *)D_801F0CB0[D_801F3658];
            if (selected->target != -1 && (selected->flags & 0x204) == 4) {
                DisplayUnit *unit = D_801F0CB0[selected->target];
                for (i = 0; i < count; i++) {
                    if (visible[i]->unit == unit) {
                        marker = visible[i];
                        break;
                    }
                }
                for (j = i + 1; j < count; j++)
                    visible[i++] = visible[j];
                if (i < count)
                    visible[i] = marker;
            }
            if (D_801F3658 != -1) {
                DisplayUnit *unit = D_801F0CB0[D_801F3658];
                for (i = 0; i < count; i++) {
                    if (visible[i]->unit == unit) {
                        marker = visible[i];
                        break;
                    }
                }
                for (j = i + 1; j < count; j++)
                    visible[i++] = visible[j];
                if (i < count)
                    visible[i] = marker;
            }
        }
    }
    for (i = count - 1; i >= 0; i--) {
        s32 draw;
        marker = visible[i];
        if (!marker)
            continue;
        if ((marker->unit->flags & 0x21) == 0x21) {
            draw = 0;
            switch (*((u8 *)marker + 0xB8)) {
            case 0:
                break;
            case 0x10:
                draw = (s32)func_0014CC8C;
                break;
            case 0x20:
                draw = (s32)func_0014D050;
                break;
            case 0x30:
                draw = (s32)func_0014D7F0;
                break;
            case 0x40:
                draw = (s32)func_0014D410;
                break;
            }
            if (draw) {
                s32 *callback = (s32 *)((u8 *)marker + 0xBC);
                func_00145DC8(callback, draw);
                func_00145DD0(callback, (s32)marker->transform);
                func_00145D9C((s32)callback);
            }
        }
        if (*(s32 *)((u8 *)marker + 0xB4))
            func_00145D9C(*(s32 *)((u8 *)marker + 0xB4));
        if ((marker->flags & 2) && (marker->unit->flags & 0x20)) {
            u8 *display = (u8 *)marker + 0x8C;
            if (marker->flags & 0x8000)
                display[0x18] = 1;
            else
                display[0x18] = 0;
            func_00145D9C((s32)(display + 8));
        }
        func_00146CB0(&marker->animation, marker);
        if (*(s32 *)((u8 *)marker + 0x2C))
            func_00145D9C(*(s32 *)((u8 *)marker + 0x2C));
    }
    func_00145D3C();
    if (D_800E9C14) {
        s32 i;
        u32 j;
        Ovl08Marker *marker;
        Ovl08Marker **batch;
        DisplayUnit *unit;
        i = (D_801FDA32 + 1) * sizeof(*visible);
        batch = resource_alloc(i);
        memset_00023780(batch, i);
        unit = 0;
        for (i = 0; i < 10; i++) {
            MarkerGroup *group = D_801969B8 + i;
            u8 flash = 0;
            if (!(group->flags & 1))
                continue;
            for (j = 0; j < 5; j++) {
                u32 index = group->members[j];
                s32 k, found;
                GroupSprite *sprite;
                if (index == 255)
                    continue;
                unit = D_801F0CB0[index];
                if (j == 0 && (unit->flags & 0x4000))
                    flash = 1;
                found = 0;
                for (k = 0; k < count; k++) {
                    if (visible[k]->unit == unit) {
                        found = 1;
                        break;
                    }
                }
                if (!found)
                    continue;
                marker = visible[k];
                if (*((u8 *)marker + 0xC8))
                    continue;
                sprite = (GroupSprite *)marker->callback;
                sprite->group = group->id;
                sprite->variant = group->field_09;
                sprite->side = !(unit->flags & 8);
                if (marker->flags & 0x2000)
                    sprite->alpha = marker->field_0c;
                else
                    sprite->alpha = marker->alpha;
                if (flash) {
                    u16 step = ((GroupSprite *)marker->callback)->pulse;
                    s32 alpha;
                    if ((step & 15) >= 8)
                        step = 7;
                    if (!(step & 0x80)) {
                        alpha = (step & 15) << 5;
                        if ((++step & 15) >= 8) {
                            step = (step - 1) | 0x80;
                            alpha = 255;
                        }
                    } else if (step & 15) {
                        alpha = (step & 15) << 5;
                        step--;
                    } else {
                        step &= 0x7F;
                        alpha = 0;
                    }
                    ((GroupSprite *)marker->callback)->pulse = step;
                    ((GroupSprite *)marker->callback)->alpha = alpha;
                }
                batch[k] = marker;
            }
        }
        if (unit) {
            for (i = 0; i < count; i++) {
                if (batch[i]) {
                    GroupSprite *sprite = (GroupSprite *)batch[i]->callback;
                    sprite->draw(sprite);
                }
            }
        }
        resource_free(batch);
    }
}
