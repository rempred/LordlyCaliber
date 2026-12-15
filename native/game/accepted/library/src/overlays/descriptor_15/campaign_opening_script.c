/*
 * Interpret the opening scene's halfword script until a wait or end.
 * Commands create animations, move and fade images, start panel sequences
 * and play sounds through D_801B8414.
 */
#include "game/descriptor_15_panel.h"
#include "game/descriptor_15_animation.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

typedef struct {
    s16 values[8];
} Descriptor15CommandSlot;

typedef struct {
    Descriptor15Panel panels[12];
    Descriptor15CommandSlot slots[13];
    u8 pad790[4];
    s32 field794;
    Descriptor15Animation *animations[30];
    s32 count;
    u8 pad814[0x18];
    s16 *script;
    s32 offset;
} CommandScene;

extern s32 D_801BA6EC, D_801BA6F0;
extern s32 D_801B83E0[];
extern SoundChannel *D_801B8414[];
extern const double D_801B9AA8, D_801B9AB0, D_801B9AF0, D_801B9AF8;
void *resource_alloc(u32 bytes);
void func_001D4DD4(Descriptor15Resources *resources, s32 key);
void guMtxIdentF(float matrix[4][4]);
void func_00022e90(float matrix[4][4], float x, float y, float z);
void func_001D70A0(s32 index, s32 flags);

static inline CommandScene *command_scene(void)
{
    return (CommandScene *)D_801B81B0;
}

static inline Descriptor15Animation *create_animation(u32 key, double range)
{
    Descriptor15Animation *animation = resource_alloc(sizeof(*animation));
    CommandScene *scene = command_scene();
    double scale;

    scene->animations[scene->count++] = animation;
    func_001D4DD4(&animation->resources, key);
    guMtxIdentF(animation->root.matrix);
    /* The overlay stores the unsigned key as a float via a double conversion. */
    scale = (s32)key;
    if ((s32)key < 0) scale += range;
    animation->root.scale = scale;
    animation->resources.frame = 1;
    return animation;
}

static inline Descriptor15Panel *active_panel(u32 index)
{
    if (index < 13) {
        Descriptor15Panel *panel = &((Descriptor15Panel *)D_801B81B0)[index];
        if (panel->active) return panel;
    }
    return 0;
}

static inline void start_sequence(Descriptor15Panel *panel, const s16 *command)
{
    if (panel) {
        s32 index = command[1];
        s32 base = panel->base_sequence;

        panel->command = -1;
        panel->delay = 0;
        panel->x = 0;
        panel->y = 0;
        panel->z = 0;
        panel->depth = 0;
        panel->repeats = 0;
        panel->sequence = index + base;
        func_0002CD70(panel->channels, 255, sizeof(panel->channels));
        bzero(panel->deltas, sizeof(panel->deltas));
    }
}

s32 func_001D7808(void)
{
    double range = D_801B9AA8;
    double divisor = D_801B9AB0;
    s32 waiting = 0;
    s32 i;

    do {
        CommandScene *scene = command_scene();
        s16 *command = scene->script;
        s32 offset = command_scene()->offset;
        Descriptor15Animation *animation;
        Descriptor15CommandSlot *slot;
        command += offset;
        switch (command[0]) {
        case 0: return 1;
        case 10:
            if (D_801BA6F0++ < command[1]) waiting = 1;
            break;
        case 1:
            create_animation(command[1] + 14, range);
            break;
        case 2: {
            Descriptor15Animation *animation = create_animation(command[1] + 14, range);
            func_00022e90(animation->root.matrix, 0.0f, command[2], 0.0f);
        }
        break;
        case 3:
            animation = create_animation(command[1] + 14, range);
            animation->root.matrix[3][0] = command[2] / divisor + D_801B9AF0;
            animation->root.matrix[3][1] = command[3] / divisor - D_801B9AF8;
            animation->root.matrix[3][2] = 0;
            break;
        case 4: command_scene()->field794 = command[1]; break;
        case 5: {
            Descriptor15CommandSlot *slot = &command_scene()->slots[command[1]];
            slot->values[5] += command[2];
            slot->values[6] += command[3];
        }
        break;
        case 6:
            slot = &command_scene()->slots[command[1]];
            slot->values[3] = command[2];
            slot->values[4] = 0;
            break;
        case 7: D_801BA6EC = 3; break;
        case 8:
            if (command[2] == 12) {
                for (i = 0; i < 12; i++) {
                    start_sequence(active_panel(i), command);
                }
            } else {
                Descriptor15Panel *single;
                s32 index = command[2];
                if ((u32)index >= 13) single = 0;
                else {
                    Descriptor15Panel *base, *raw;
                    base = (Descriptor15Panel *)D_801B81B0;
                    raw = base + index;
                    single = raw->active ? raw : 0;
                }
                start_sequence(single, command);
            }
        break;
        case 9: {
            s32 k;
            for (k = 0; k < 12; k++) {
                Descriptor15Panel *panel = active_panel(k);
                if (command[1]) panel->flags8C |= ((u8 *)command)[5];
                else panel->flags8C &= ~((u8 *)command)[5];
            }
            break;
        }
        case 11: func_001D70A0(command[1], command[2]); break;
        case 12:
            if (command[1] < 2) func_0003FC40(D_801B8414[command[1]], command[2], 10);
            else func_0003fb94(D_801B8414[command[1]], command[2]);
            break;
        }
        if (!waiting) {
            s32 offset;
            s32 opcode, position, words;
            CommandScene *owner;
            opcode = command[0];
            owner = command_scene();
            offset = opcode * sizeof(D_801B83E0[0]);
            position = owner->offset;
            words = *(s32 *)((u8 *)D_801B83E0 + offset);
            D_801BA6F0 = 0;
            owner->offset = position + words;
        }
    } while (!waiting);
    return 0;
}

