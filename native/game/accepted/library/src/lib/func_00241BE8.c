#include "game/cold_boot_task.h"
#include "game/battle_callbacks.h"
#include "game/battle_roster_record.h"
#include "game/sound_channel.h"

typedef struct {
    BattleRosterRecord *actors[3];
    Task23 *child;
    s16 first, index;
    u8 leadClass, otherClass;
    s16 phase, timer;
} Sequence;
typedef struct {
    u32 words[20];
} ChildPose;

extern u8 *g_battle_scene_context;
int func_0020D9C4(void *descriptor);
extern u8 D_801F0404[], D_801F0410[], D_801F041C[];
extern s32 D_801F0400;
extern SoundChannel g_bgm_sound_channel;
extern u8 D_80187C59[];
void func_0003fd74(SoundChannel *, int);
void func_001F0F6C(void *), func_001F0F90(void *), func_001F102C(void *), func_001F1050(void *),
    func_001F114C(void *);
void func_00204F24(void), func_00204F2C(void), func_00205220(void), func_00205228(void);
void func_00205760(int), func_002057A0(void), func_002057DC(void);
void func_002248B0(u8 *, int);
void func_0023D888(void), func_0023E674(void), func_0023EC00(void);
int func_0023E708(void), func_0023EC2C(void), func_0023ECC8(void);
void func_0023F20C(void), func_0023F760(void);
int func_0023F224(void);
void func_002401C8(u8), func_00240720(u8 *);
void func_00240EB0(void), func_00240FF0(void);
void memset_00023780(void *, int);
void *resource_free(void *);

#define FIELD(p, type, off) (*(type *)((u8 *)(p) + (off)))
static inline void set_classes(BattleRosterRecord *actor, int id)
{
    u8 secondary;
    actor->primary_class_id.word = id;
    secondary = D_80187C59[id * 0x48];
    if (secondary)
        actor->secondary_class_id.word = secondary;
    else
        actor->secondary_class_id.word = id;
}

static inline void prepare_actor(BattleRosterRecord *actor, int id, int mode)
{
    unsigned int i;
    set_classes(actor, id);
    func_002418A8(actor, mode);
    func_002248B0((u8 *)actor, actor->secondary_class_id.word);
    for (i = 0; i < 3; i++) {
        if (actor->primary_children[i]) {
            func_001F0F6C(actor->primary_children[i]);
            FIELD(actor->primary_children[i], short, 0x34) = 0;
            func_001F102C(actor->secondary_children[i]);
            FIELD(actor->secondary_children[i], short, 0x34) = 0;
            FIELD(actor->secondary_children[i], ChildPose, 0x44) =
                FIELD(actor->primary_children[i], ChildPose, 0x44);
        }
    }
    func_001F114C(actor);
}

static inline void clear_actor(BattleRosterRecord *actor)
{
    unsigned int i;
    for (i = 0; i < 3; i++) {
        if (actor->primary_children[i]) {
            func_001F0F90(actor->primary_children[i]);
            func_001F1050(actor->secondary_children[i]);
            if (FIELD(actor->primary_children[i], void *, 0xBC)) {
                resource_free(FIELD(actor->primary_children[i], void *, 0xBC));
                FIELD(actor->primary_children[i], void *, 0xBC) = 0;
            }
            FIELD(actor->secondary_children[i], void *, 0x18) = 0;
            FIELD(actor->primary_children[i], void *, 0x18) = 0;
            actor->secondary_children[i] = 0;
            actor->primary_children[i] = 0;
        }
    }
    memset_00023780(actor, sizeof(*actor));
}

int func_00241BE8(int command, Task23 *task)
{
    Sequence *seq = (Sequence *)task->unk10;
    int mode;
    switch ((u16)command) {
    case 0x11:
        func_0023B5FC(task);
        func_001F0F90(g_battle_scene_context + 0x5124);
        g_battle_scene_context[0x6044] = 4;
        func_0003fd74(&g_bgm_sound_channel, 30);
        break;
    case 0x10:
        memset_00023780(seq, 0x1C);
        seq->actors[0] = (BattleRosterRecord *)(g_battle_scene_context + 0x1C4);
        seq->actors[1] = (BattleRosterRecord *)(g_battle_scene_context + 0x2BC);
        seq->actors[2] = (BattleRosterRecord *)(g_battle_scene_context + 0x3B4);
        if (g_battle_scene_context[0x6073] == 3) {
            seq->first = 0;
            seq->index = 0;
        } else {
            seq->first = g_battle_scene_context[0x6073] * 11;
            seq->index = seq->first;
        }
        FIELD(g_battle_scene_context, BattleChildCallback, 0x5124) = func_0020D9C4;
        FIELD(g_battle_scene_context, int, 0x5128) = -4560;
        FIELD(g_battle_scene_context, int, 0x512C) = -4560;
        FIELD(g_battle_scene_context, int, 0x5130) = -4560;
        func_001F0F6C(g_battle_scene_context + 0x5124);
        task->state = 0x100;
        break;
    case 0x100: {
        int id;
        BattleRosterRecord *actor;
        mode = 1;
        if (g_battle_scene_context[0x6073] == 3) {
            seq->leadClass = D_801F0404[seq->index];
            seq->otherClass = D_801F0410[seq->index];
        } else {
            seq->leadClass = D_801F041C[seq->index];
            seq->otherClass = (seq->index == seq->first) ? 1 : D_801F041C[seq->index - 1];
        }
        if (seq->leadClass == 0x12 || seq->leadClass == 0x20 || seq->leadClass == 0x33)
            mode = 0;
        func_00205220();
        func_00204F24();
        func_002057A0();
        func_00205760(2);
        actor = seq->actors[0];
        id = seq->leadClass;
        set_classes(actor, id);
        func_002418A8(actor, 0);
        func_002248B0((u8 *)actor, id);
        func_00240720((u8 *)actor);
        prepare_actor(seq->actors[1], seq->leadClass, 0);
        prepare_actor(seq->actors[2], seq->otherClass, mode);
        func_0023D888();
        seq->child = func_0023D050((u8 *)seq->actors[1]);
        seq->phase = 0;
        seq->timer = 0;
        func_0023EC00();
        func_0023F638(seq->leadClass);
        func_0023FDCC((BootActor *)seq->actors[0]);
        func_002401C8(seq->leadClass);
        func_0023E674();
        task->state = 0x101;
        break;
    }
    case 0x101:
        if (func_0023E708())
            task->state = 0x102;
        break;
    case 0x102:
        if (seq->child->fn(0x12, seq->child)) {
            switch (++seq->phase) {
            case 1:
                task->state = 0x103;
                break;
            case 2:
                task->state = 0x105;
                break;
            case 3:
                task->state = 0x108;
                break;
            case 4:
                task->state = 0x120;
                break;
            }
        }
        break;
    case 0x103:
        func_00240EB0();
        func_0023F760();
        func_0023B66C(seq->child);
        task->state = 0x104;
        /* fall through */
    case 0x104:
        if (func_0023EC2C()) {
            D_801F0400 = 1;
            task->state = 0x102;
        }
        break;
    case 0x105:
        func_0023F20C();
        task->state = 0x106;
        break;
    case 0x106:
        if (func_0023F224() && seq->timer++ == 50)
            task->state = 0x107;
        break;
    case 0x107:
        func_0023B66C(seq->child);
        task->state = 0x102;
        break;
    case 0x108:
        func_0023B66C(seq->child);
        task->state = 0x109;
        /* fall through */
    case 0x109:
        if (func_0023ECC8()) {
            D_801F0400 = 0;
            task->state = 0x102;
        }
        break;
    case 0x120:
        task->hC = 10;
        task->nextState = 0x121;
        task->state = 0;
        break;
    case 0x121:
        func_00240FF0();
        task->state = 0x10A;
        break;
    case 0x10A:
        func_0023E674();
        task->state = 0x10B;
        break;
    case 0x10B:
        if (func_0023E708())
            task->state = 0x10C;
        break;
    case 0x10C:
        clear_actor(seq->actors[0]);
        clear_actor(seq->actors[1]);
        clear_actor(seq->actors[2]);
        func_00205228();
        func_00204F2C();
        func_002057DC();
        func_0023B66C(seq->child);
        if (++seq->index >= seq->first + 11) {
            task->hC = 20;
            task->nextState = 0x11;
            task->state = 0;
        } else {
            task->hC = 20;
            task->nextState = 0x100;
            task->state = 0;
        }
        break;
    }
    return 0;
}
