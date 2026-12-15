/*
 * Advance each active child pair in XZ and synchronize its height.
 * Movement type 1 adds the sampled TerminalProfile height
 * to the primary child and reports profile completion.
 */
#include "game/effect_math_e04.h"
typedef struct TerminalProfile {
    int index;
    int count;
    int duration;
    float first[7];
    unsigned char gap28[0xC];
    float second[7];
    unsigned char gap50[0xC];
    float output[7];
    unsigned char gap78[0xC];
} TerminalProfile;

typedef struct TerminalUpdateState {
    int word00;
    int scaledX;
    int scaledY;
    int scaledZ;
    unsigned char gap10[0xC];
    short currentX;
    short currentY;
    short currentZ;
    unsigned char gap22[0x76];
    float destinationX;
    float destinationZ;
    unsigned char gapA0[0x1C];
    TerminalProfile *profile;
} TerminalUpdateState;

typedef struct TerminalUpdateContext {
    TerminalUpdateState *first[3];
    TerminalUpdateState *second[3];
    unsigned char gap18[0x30];
    int sourceArt;
    int ownerContext;
    unsigned char gap50[0x55];
    unsigned char activeMask;
} TerminalUpdateContext;

typedef struct TerminalPosition TerminalPosition;
unsigned char class_get_movement_type(int sourceArt, int ownerContext);
void battle_advance_child_xz_motion(void *state, void *destination);
int battle_sync_child_pair_height(TerminalPosition *first, TerminalPosition *second);
float func_001FF7EC(short x, short z);

int func_002213DC(TerminalUpdateContext *context)
{
    unsigned int i;
    TerminalUpdateState *first;
    TerminalUpdateState *second;
    int height;
    int oldIndex;
    int narrowedHeight;
    float increment;

    for (i = 0; i < 3u; i++) {
        if (((context->activeMask >> i) & 1) != 0) {
            first = context->first[i];
            second = context->second[i];
            if ((first != 0) && (second != 0)) {
                if (class_get_movement_type(context->sourceArt & 0xFF,
                                 context->ownerContext & 0xFF) != 1) {
                    battle_advance_child_xz_motion(first, &first->destinationX);
                    battle_sync_child_pair_height((TerminalPosition *)first, (TerminalPosition *)second);
                    first->scaledX = first->currentX * 30;
                    first->scaledY = first->currentY * 30;
                    first->scaledZ = first->currentZ * 30;
                    second->currentX = first->currentX;
                    second->currentZ = first->currentZ;
                } else {
                    if (first->profile->index >= first->profile->duration) {
                        return 1;
                    }
                    battle_advance_child_xz_motion(first, &first->destinationX);
                    height = (int)func_001FF7EC(first->currentX, first->currentZ);
                    first->currentY = height;
                    second->currentY = height;
                    second->currentX = first->currentX;
                    second->currentZ = first->currentZ;
                    oldIndex = first->profile->index;
                    first->profile->index = (unsigned int)oldIndex + 1u;
                    increment = func_0026CBDC((float)oldIndex,
                        first->profile->count, first->profile->first,
                        first->profile->second, first->profile->output);
                    first->currentY = (int)((float)first->currentY + increment);
                    first->scaledX = first->currentX * 30;
                    narrowedHeight = first->currentY;
                    first->scaledZ = first->currentZ * 30;
                    first->scaledY = narrowedHeight * 30;
                }
            }
        }
    }
    return 0;
}
