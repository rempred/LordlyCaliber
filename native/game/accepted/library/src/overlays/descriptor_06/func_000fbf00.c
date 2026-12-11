#include "game/ovl06_tween.h"
#include "game/ovl06_transition.h"
#include "game/ovl06_scene_calls.h"
#include "game/ovl06_ribbon.h"

typedef struct {
    u16 active;
    s16 timer, index, repetitions;
    s32 repeat_pc, pc;
    s16 *script;
} ScriptSlot;
typedef struct {
    float x[6], y[6];
    s32 count, percent, style, extended, shade;
    s16 step, color[4];
    u8 reserved4E[2];
} RibbonConfig;

extern u8 *D_801B3E20;
extern s16 *D_801B4350[];
extern s32 (*D_801B41C4[])(ScriptSlot *);
extern RibbonConfig D_801B3E24[];
void func_000fb7dc(s32 script);
void func_000fb82c(void);
s32 func_000fb83c(void);
void func_000fd258(void *, s16, s16, s16);
void func_000fd26c(u8 *);
void func_000fd4f8(u16 *);
void func_000fd610(u8 *, s16, u16 *, u16 *);
void func_000fd524(u8 *, s32, s32, s32);
void func_000FDC7C(void *, s16, s16, s16);
void func_000FDEF8(void *, s16, s16, s16);
void func_000FE2C8(void *, s16, s16, s16);
void func_000ffd00(u8 *, s16, u16 *, u16 *);
void func_000ffd3c(u8 *);
void func_00100038(void **);

typedef struct {
    u8 reserved00[0x1C];
    u16 color[4];
    u8 reserved24[0x28];
} ScriptTween;
typedef struct {
    u16 active, reserved02;
    float x, y;
    s16 field0C, reserved0E, field10;
    u8 reserved12[0xA];
} ScriptSprite;
typedef struct {
    u8 reserved00[0x208];
    ScriptSlot slots[4];
    ScriptTween tweens[5];
    ScriptSprite sprites[4], animations[4], sparks[4];
} ScriptScene;

#define SLOTS(base) ((ScriptSlot *)((base) + 0x208))
#define TWEEN(index) (scene + 0x258 + (index)*0x4C)
#define SPRITE(index) (scene + 0x3D4 + (index)*0x1C)
#define ANIM(index) (scene + 0x444 + (index)*0x1C)
#define SPARK(index) (scene + 0x4B4 + (index)*0x1C)
#define IMAGES ((void **)(scene + 0x19C))
#define RIBBONS ((Ribbon **)(scene + 0x524))
#define RETIRED ((Ribbon **)(scene + 0x530))
#define OPERANDS() (slot->script + (slot->pc + 1))

void func_000fbf00(u8 *scene)
{
    s32 paused;
    u32 index;
    u32 channel;

    for (index = 0; index < 4; index++) {
        ScriptSlot *slot = &SLOTS(scene)[index];
        if (!slot->active) continue;
        paused = 0;
        do {
            switch (slot->script[slot->pc]) {
            case 0:
                slot->active = 0;
                paused = 1;
                break;
            case 1:
                *(s32 *)(scene + 0x190) = 1;
                slot->active = 0;
                paused = 1;
                break;
            case 2:
                slot->pc = 0;
                break;
            case 3:
                *(s32 *)(scene + 0x194) = OPERANDS()[0];
                slot->pc += 2;
                break;
            case 4:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                paused = 1;
                break;
            case 5:
                if (slot->timer == -1 || --slot->timer != 0) paused = 1;
                else slot->pc++;
                break;
            case 6: {
                s16 *operands = OPERANDS();
                s32 index = operands[0];
                s16 *script = D_801B4350[operands[1]];
                ((ScriptScene *)D_801B3E20)->slots[index].pc = 0;
                ((ScriptScene *)D_801B3E20)->slots[index].active = 1;
                ((ScriptScene *)D_801B3E20)->slots[index].script = script;
                slot->pc += 3;
                break;
            }
            case 7:
                ((ScriptScene *)scene)->slots[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 8:
                if (D_801B41C4[OPERANDS()[0]](slot)) slot->pc += 2;
                else paused = 1;
                break;
            case 9:
                slot->repetitions = OPERANDS()[0];
                slot->pc += 2;
                slot->repeat_pc = slot->pc;
                break;
            case 10:
                if (slot->repetitions == -1)
                    slot->pc = slot->repeat_pc;
                else if (--slot->repetitions == 0)
                    slot->pc++;
                else
                    slot->pc = slot->repeat_pc;
                break;
            case 11: {
                s32 script = OPERANDS()[0];
                slot->pc += 2;
                func_000fb7dc(script);
                break;
            }
            case 12:
                func_000fb82c();
                slot->pc++;
                break;
            case 13:
                if (func_000fb83c()) slot->pc++; else paused = 1;
                break;
            case 14:
                if (func_000fb83c()) { func_000fb82c(); slot->pc++; } else paused = 1;
                break;
            case 15:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                break;
            case 16:
                if (scene[0x89] == 255 || scene[0x89] < slot->timer) paused = 1;
                else slot->pc++;
                break;
            case 17: {
                s16 *operands = OPERANDS();
                func_000fd484((struct Anim0444 *)TWEEN(operands[0]), (s32)IMAGES[operands[1]], operands[2], operands[3], (u16 *)(operands + 4));
                slot->pc += 9;
                break;
            }
            case 18:
                func_000fd4f8((u16 *)TWEEN(OPERANDS()[0]));
                slot->pc += 2;
                break;
            case 19: {
                s16 *operands = OPERANDS();
                func_000fd610(TWEEN(operands[0]), operands[1], (u16 *)(operands + 2), (u16 *)(operands + 6));
                slot->pc += 11;
                break;
            }
            case 20: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = TWEEN(operands[0]);
                func_000fd610(record, operands[1], (u16 *)(record + 0x1C), (u16 *)(operands + 2));
                slot->pc += 7;
                break;
            }
            case 21: {
                s16 *operands;
                u16 color[4];
                operands = OPERANDS();
                color[0] = ((ScriptScene *)scene)->tweens[operands[0]].color[0];
                color[1] = ((ScriptScene *)scene)->tweens[operands[0]].color[1];
                color[2] = ((ScriptScene *)scene)->tweens[operands[0]].color[2];
                color[3] = operands[2];
                func_000fd610(TWEEN(operands[0]), operands[1], (u16 *)(TWEEN(operands[0])+0x1C), color);
                slot->pc += 4;
                break;
            }
            case 22: {
                s16 *operands = OPERANDS();
                func_000fd524(TWEEN(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 23: {
                s16 *operands = OPERANDS();
                func_000FDC4C(SPRITE(operands[0]), IMAGES[operands[1]], operands[2], operands[3], operands[4]);
                slot->pc += 6;
                break;
            }
            case 24:
                ((ScriptScene *)scene)->sprites[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 25: {
                s16 *operands = OPERANDS();
                func_000FDC7C(SPRITE(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 26: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = SPRITE(operands[0]);
                func_000FDC7C(record, operands[1], ((ScriptScene *)scene)->sprites[operands[0]].field10, operands[2]);
                slot->pc += 4;
                break;
            }
            case 27: {
                s16 *operands;
                RibbonConfig *cfg;
                operands = OPERANDS();
                cfg = &D_801B3E24[operands[1]];
                RIBBONS[operands[0]] = func_00100080(cfg->x, cfg->y, cfg->count, cfg->percent,
                    cfg->style, cfg->extended, cfg->shade, cfg->step, cfg->color);
                slot->pc += 3;
                break;
            }
            case 28: {
                s32 index = OPERANDS()[0];
                Ribbon *ribbon = RIBBONS[index];
                RIBBONS[index] = 0;
                RETIRED[index] = ribbon;
                slot->index = index;
                slot->timer = 3;
                paused = 1;
                slot->pc += 2;
                break;
            }
            case 29:
                if (--slot->timer) paused = 1;
                else {
                    func_00100038((void **)RETIRED[slot->index]);
                    RETIRED[slot->index] = 0;
                    slot->pc++;
                }
                break;
            case 30:
                slot->timer = OPERANDS()[0];
                slot->pc += 2;
                /* fall through */
            case 31:
                if (RIBBONS[slot->timer]->growing) paused = 1;
                else slot->pc++;
                break;
            case 32: {
                s16 *operands;
                u16 color[4];
                operands = OPERANDS();
                for (channel = 0; channel < 4; channel++)
                    color[channel] = RIBBONS[operands[0]]->color[channel];
                color[3] = operands[2];
                func_000ffd00((u8 *)RIBBONS[operands[0]], operands[1], (u16 *)RIBBONS[operands[0]]->color, color);
                slot->pc += 4;
                break;
            }
            case 33: {
                s16 *operands;
                operands = OPERANDS();
                RIBBONS[operands[0]]->step = operands[1];
                slot->pc += 3;
                break;
            }
            case 34: {
                s16 *operands = OPERANDS();
                func_000FDE88(ANIM(operands[0]), operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            case 35:
                ((ScriptScene *)scene)->animations[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 36: {
                s16 *operands = OPERANDS();
                func_000FDEF8(ANIM(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 37: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = ANIM(operands[0]);
                func_000FDEF8(record, operands[1], ((ScriptScene *)scene)->animations[operands[0]].field0C, operands[2]);
                slot->pc += 4;
                break;
            }
            case 38: {
                s16 *operands = OPERANDS();
                func_000FE290(SPARK(operands[0]), operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            case 39:
                ((ScriptScene *)scene)->sparks[OPERANDS()[0]].active = 0;
                slot->pc += 2;
                break;
            case 40: {
                s16 *operands = OPERANDS();
                func_000FE2C8(SPARK(operands[0]), operands[1], operands[2], operands[3]);
                slot->pc += 5;
                break;
            }
            case 41: {
                u8 *record;
                s16 *operands = OPERANDS();
                record = SPARK(operands[0]);
                func_000FE2C8(record, operands[1], ((ScriptScene *)scene)->sparks[operands[0]].field0C, operands[2]);
                slot->pc += 4;
                break;
            }
            case 42: {
                s16 *operands = OPERANDS();
                ((ScriptScene *)scene)->sparks[operands[0]].x = operands[1];
                ((ScriptScene *)scene)->sparks[operands[0]].y = operands[2];
                slot->pc += 4;
                break;
            }
            case 43: {
                s16 *operands = OPERANDS();
                func_000fd258(scene + 0x1E4, operands[0], operands[1], operands[2]);
                slot->pc += 4;
                break;
            }
            }
        } while (!paused);
    }
    func_000fd26c(scene + 0x1E4);
    {
        u32 offset;
        index = 0;
        offset = 0x258;
next_tween:
        func_000fd64c((struct TweenFA5 *)(scene + offset));
        offset += 76;
        if (++index < 5U) goto next_tween;
    }
    {
        u32 offset;
        index = 0;
        offset = 0x3d4;
next_sprite:
        func_801B0C50((SpriteTransition *)(scene + offset));
        offset += 28;
        if (++index < 4U) goto next_sprite;
    }
    for (index = 0; index < 4U; index++)
        func_801B0ECC((EffectTransition *)(ANIM(index)));
    for (index = 0; index < 4U; index++)
        func_801B129C((EffectTransition *)(SPARK(index)));
    for (index = 0; index < 3U; index++)
        if (RIBBONS[index]) func_000ffd3c((u8 *)RIBBONS[index]);
}
