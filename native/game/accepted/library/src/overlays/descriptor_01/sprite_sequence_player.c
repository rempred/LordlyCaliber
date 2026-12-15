/*
 * Advance a SpriteSequence by one tick for map and army menu sprites.
 * Read SpriteCommand pairs for delays, movement, level changes and loops.
 */
#include "game/sprite_sequence.h"

s32 func_0006e660(SpriteSequence *sequence)
{
    u8 done;
    u8 opcode, operand;

    if (!sequence->flags) return 0;
    if (sequence->flags & 0x80) {
        sequence->flags = 1;
        sequence->x = sequence->y = 0;
        sequence->cursor = -1;
        sequence->delay = 0;
    }
    if (sequence->delay && --sequence->delay) return 1;
    done = 0;
    sequence->cursor++;
    do {
        opcode = sequence->commands[sequence->cursor].opcode;
        operand = sequence->commands[sequence->cursor].operand;
        if (opcode < 0xF0) {
            sequence->frame = opcode;
            sequence->delay = operand;
            done++;
        } else {
            sequence->cursor++;
            switch (opcode) {
            case 0xF0: sequence->flags = 0; done++; break;
            case 0xF1: sequence->repeat = operand; break;
            case 0xF2: sequence->x = (s8)operand; break;
            case 0xF3: sequence->y = (s8)operand; break;
            case 0xF4: sequence->x -= (s8)operand; break;
            case 0xF5: sequence->y -= (s8)operand; break;
            case 0xF6: sequence->level = operand; break;
            case 0xF7:
                if ((s8)operand < 0)
                    sequence->level = sequence->level + (s8)operand < 0 ? 0 : sequence->level + operand;
                else
                    sequence->level = sequence->level + (s8)operand > 255 ? 255 : sequence->level + operand;
                break;
            case 0xF9:
                if (!--sequence->repeat) break;
                /* fall through */
            case 0xF8: sequence->cursor = operand; break;
            }
        }
    } while (!done);
    return 1;
}
