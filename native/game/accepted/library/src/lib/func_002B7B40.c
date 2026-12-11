#include "game/dispatch_ribbon.h"
#include "game/dispatch_color.h"

s32 func_002B7B40(s32 start, s32 vertex_address, u8 *record, DispatchColor *first,
                  DispatchColor *second, s32 width)
{
    s32 vertex_count = ((DispatchRibbon *)record)->pairs * 2;
    s32 pair_vertex, offset, channel, index;
    RibbonVertex *vertex = (RibbonVertex *)vertex_address - 20;

    for (offset = -10; offset < width; offset++) {
        index = start + offset * 2;
        if ((index < vertex_count) & (index >= 0)) {
            index = offset;
            if (index < 0) index = 0;
            for (pair_vertex = 0; pair_vertex < 2; pair_vertex++, vertex++) {
                channel = 0;
                do {
                    s32 value;
                    value = first->channels[channel] - second->channels[channel];
                    if (value != 0) {
                        value = (value / width) * (width - index);
                        value += second->channels[channel];
                        if (value > 255) {
                            value = 255;
                        }
                        if (value < 0) {
                            value = 0;
                        }
                        vertex->color[channel] = value;
                    }
                } while (++channel < 4);
            }
        } else {
            vertex += 2;
        }
    }
    for (offset = width; offset < width + 4; offset++) {
        index = start + offset * 2;
        if ((index < vertex_count) & (index >= 0)) {
            index = offset - width;
            for (pair_vertex = 0; pair_vertex < 2; pair_vertex++, vertex++) {
                for (channel = 0; channel < 4; channel++) {
                    s32 value;
                    value = first->channels[channel] - second->channels[channel];
                    value = (value / 4) * index;
                    value += second->channels[channel];
                    if (value > 255) {
                        value = 255;
                    }
                    if (value < 0) {
                        value = 0;
                    }
                    vertex->color[channel] = value;
                }
            }
        } else {
            vertex += 2;
        }
    }
    return 0;
}
