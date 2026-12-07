#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    u8 channels[16], deltas[16];
    void *callback;
    s32 x, y, slot, sourceArt, record, delay, frame;
    s16 field40, sequence, field44, field46;
    u16 field48;
    u8 layer, field4B, selector;
} SpriteCommand;
extern u16 D_801CF3F0[], D_801CF3F2[], D_801CF3F4[], D_801CEF10[], D_801CEF12[];
extern u8 g_func_0015DF10_match[], g_func_0015DF10_default[];
s32 func_002a3198(s32, s32, s32, s32, u8 *, u8 *, u8 *);
void func_00208DC8(void *, s32);
void *func_0002CD70(void *, s32, u32);

u8 func_0029E7E0(u8 *entry)
{
    SpriteCommand *actor = (SpriteCommand *)entry;
    struct { u8 first, second, third; } operands;
    s32 code = 1;
    s32 allChannels;
    s32 positionMatchCommand;
    const u16 *eventTable;
    if (actor->delay <= 0) {
        allChannels = 0xFF;
        eventTable = D_801CF3F0;
        positionMatchCommand = 18;
        do {
            actor->record++;
            code = func_002a3198(actor->sourceArt, actor->sequence, actor->record, actor->selector,
                                 &operands.first, &operands.second, &operands.third);
            switch (code & 0xFF) {
            case 1: {
                s32 stepValue = operands.first;
                s32 delay = operands.second;
                actor->frame = stepValue;
                actor->delay = delay;
                break;
            }
            case 21: {
                s32 stepValue = operands.first + (operands.second << 8);
                s32 delay = operands.third;
                actor->frame = stepValue;
                actor->delay = delay;
                break;
            }
            case 4:
                actor->record = operands.first - 1;
                break;
            case 5: {
                s16 sequence = operands.first;
                actor->record = -1;
                actor->sequence = sequence;
                break;
            }
            case 3:
                actor->delay = operands.first;
                break;
            case 2: {
                s32 x = actor->x - (s8)operands.first;
                s32 y = actor->y - (s8)operands.second;
                actor->x = x;
                actor->y = y;
                break;
            }
            case 13:
                if (operands.first == allChannels) {
                    func_0002CD70(actor->channels, operands.second, 16);
                } else {
                    actor->channels[operands.first] = operands.second;
                }
                break;
            case 16:
                if (operands.first == allChannels) {
                    func_0002CD70(actor->deltas, operands.second, 16);
                } else {
                    actor->deltas[operands.first] = operands.second;
                }
                break;
            case 0:
                actor->delay = 2;
                break;
            case 17:
                func_00208DC8(g_func_0015DF10_match,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 19:
                func_00208DC8(g_func_0015DF10_default,
                              eventTable[(operands.first << 8) + operands.second]);
                break;
            case 18:
            case 20: {
                    void *recipient;
                    s32 index;
                    s32 positionX;
                    s32 value;

                    positionX = actor->y;
                    index = (operands.first << 8) + operands.second;
                    if ((u32)(index - 0x24E) < 0xAB) {
                        recipient = g_func_0015DF10_default;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = g_func_0015DF10_match;
                        }
                        if (positionX >= 213) {
                            value = eventTable[index];
                        } else if (positionX < 106) {
                            value = D_801CF3F4[index];
                        } else {
                            value = D_801CF3F2[index];
                        }
                    } else {
                        recipient = g_func_0015DF10_default;
                        if ((code & 0xFF) == positionMatchCommand) {
                            recipient = g_func_0015DF10_match;
                        }
                        if (positionX < 160) {
                            value = D_801CEF10[index * 2];
                        } else {
                            value = D_801CEF12[index * 2];
                        }
                    }
                    func_00208DC8(recipient, value);
                break;
            }
            }
        } while (actor->delay <= 0);
    }
    actor->delay -= 2;
    return code & 0xFF;
}
