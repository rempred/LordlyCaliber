#include "game/descriptor_15_image_resources.h"
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_pose_key.h"
#include "game/dispatch_view.h"
#include "game/combat_draw.h"

extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_801B9608[], D_801B9618[];
extern u8 D_801BA70D;
void *func_001E3A38(s32 id, s32 *part_index, u32 selector, u8 *attribute);
void guTranslate(void *matrix, float x, float y, float z);
void guScale(void *matrix, float x, float y, float z);
void func_001E9E00(CombatDrawVertex *vertex, int x, int y, int u, int v);
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);
void func_001EA40C(void *image, int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);
void func_001CE174(void *image, u32 texture_memory, u32 tile, int type, int format,
                   int width, int height, int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);

#define FIELD COMBAT_DRAW_FIELD

void func_001E5694(Descriptor15ImageObject *object)
{
    KeyOut1CE key;
    int part;
    Descriptor15Panel *pose;
    int sequence;
    int red, green, blue, alpha;
    CombatDrawCommand *state = 0;
    int stride, top, flags, capacity, accumulated;
    u8 *image;
    Descriptor10ResourceHeader *header, *companion;
    int left, right, left_u, right_u;
    int strip, row, remaining;
    int next_accumulated, next_normal_row, next_row, next_remaining;

    pose = (Descriptor15Panel *)((u8 *)object + 0x10);
    sequence = pose->image;
    red = 255;
    green = 255;
    blue = 255;
    alpha = 255;
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        cmd->second = 0;
        g_display_list_cursor = cmd + 1;
    }
    guTranslate(D_801969B0, object->x + pose->z, object->y + pose->y, object->z + pose->x);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
    for (part = 0; ; part++) {
        if (!func_8019B054(pose->id, sequence, part, &key)) {
            break;
        }
        companion = 0;
        image = func_001E3A38(pose->id, &key.a, object->selector, 0);
        if (!image) {
            /* Retail waits here when a pose part has no image. */
            for (;;) {
            }
        }
        if (image[2] == 4 && (D_801BA70D == 47 || D_801BA70D == 48)) {
            red = green = blue = 0;
        }
        header = (Descriptor10ResourceHeader *)image;
        stride = func_001CE070(header->flags, header->width);
        if (*(u16 *)((u8 *)header + 2) == 2) {
            companion = (Descriptor10ResourceHeader *)((image + 8) + stride * header->height);
            capacity = 4096 / (int)(stride + func_001CE070(companion->flags, companion->width));
            if (state != D_801B9608) {
                state = D_801B9608;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)state);
            }
        } else {
            capacity = 4096 / stride;
            if (state != D_801B9618) {
                state = D_801B9618;
                COMBAT_DRAW_PAIR(0xDE000000, (u32)state);
            }
        }
        alpha = alpha * pose->channels[part] / 255;
        COMBAT_DRAW_PAIR(0xFA000000, (u32)red << 24 | green << 16 | blue << 8 | (alpha & 255));
        remaining = header->height;
        left = key.b;
        top = -key.c;
        right = key.d + left;
        flags = key.f;
        if (flags & 1) {
            left_u = key.d - 1;
            right_u = 0;
        } else {
            left_u = 0;
            right_u = key.d - 1;
        }
        accumulated = 0;
        guScale(D_801969B0, key.sx, key.sy, 1.0f);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0++);
        strip = capacity;
        if (remaining < strip) {
            strip = remaining;
        }
        if (!(flags & 2)) {
            row = 0;
        } else {
            row = remaining - strip;
        }
        do {
            if (!(flags & 2)) {
                int y = top - accumulated;
                int bottom_y, next_y;
                func_001E9E00(D_80197178, (short)left, (short)y, (short)left_u, (short)row);
                func_001E9E00(D_80197178 + 1, (short)(right - 1), (short)y, (short)right_u, (short)row);
                next_y = y + 1;
                bottom_y = (short)(next_y - strip);

                func_001E9E00(D_80197178 + 2, (short)left, bottom_y, (short)left_u, (short)(row + strip - 1));
                func_001E9E00(D_80197178 + 3, (short)(right - 1), bottom_y, (short)right_u, (short)(row + strip - 1));
            } else {
                int y = top - accumulated;
                int bottom_y, next_y;

                func_001E9E00(D_80197178, (short)left, (short)y, (short)left_u, (short)(row + strip - 1));
                func_001E9E00(D_80197178 + 1, (short)(right - 1), (short)y, (short)right_u, (short)(row + strip - 1));
                next_y = y + 1;
                bottom_y = (short)(next_y - strip);

                func_001E9E00(D_80197178 + 2, (short)left, bottom_y, (short)left_u, (short)row);
                func_001E9E00(D_80197178 + 3, (short)(right - 1), bottom_y, (short)right_u, (short)row);
            }

            COMBAT_DRAW_PAIR(0x01004008, (u32)D_80197178);
            D_80197178 += 4;

            if (!companion) {
                func_001EA40C(image + 8, header->field_02, header->flags,
                              func_001CE0C4(header->flags, header->width), strip, 0, row,
                              header->width - 1, row + strip - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                COMBAT_DRAW_PAIR(0xFD100000 | FIELD(func_001CE0C4(header->flags, header->width) - 1, 0, 12),
                     (u32)(image + 8));
                COMBAT_DRAW_PAIR(0xF5100000 | FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | FIELD((u32)row << 2, 0, 12),
                     0x07000000 | FIELD((u32)(header->width - 1) << 2, 12, 12) | FIELD((u32)(row + strip - 1) << 2, 0, 12));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100000 | FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | FIELD((u32)row << 2, 0, 12),
                     FIELD((u32)(header->width - 1) << 2, 12, 12) | FIELD((u32)(row + strip - 1) << 2, 0, 12));

                func_001CE174(companion + 1, (capacity * stride) / 8, 1, companion->field_02,
                              companion->flags, func_001CE0C4(companion->flags, companion->width),
                              companion->height, 0, row, companion->width - 1, row + strip - 1,
                              0, 0, 0, 0, 0, 0, 0);
            }
            COMBAT_DRAW_PAIR(0x06000602, 0x00000406);
            /* Consecutive strips share one texture row. */
            next_accumulated = accumulated - 1;
            accumulated = next_accumulated + strip;
            if (!(flags & 2)) {
                next_normal_row = row - 1;
                row = next_normal_row + strip;
            } else {
                next_row = row + 1;
                next_row -= strip;
                row = next_row < 0 ? 0 : next_row;
            }
            next_remaining = remaining + 1;
            remaining = next_remaining - strip;
            if (remaining < 2) {
                break;
            }
            if (strip >= remaining) {
                strip = remaining;
            }
        } while (1);
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
}
