typedef unsigned char u8;
typedef signed short s16;
typedef struct SceneActor SceneActor;
typedef int (*DrawActor)(SceneActor *, u8, u8);
struct SceneActor {
    u8 channels[16], deltas[16], pad20[0xC0];
    DrawActor draw;
    int slot, sourceArt, ownerContext, record, delay, frame;
    u8 padFC[8];
    float scale[3], rotation[3], x, y, z;
    int field128, field12C;
    float field130;
    s16 state, previousState, animation, field13A;
    u8 opacity, alternate, field13E, facing, nextFacing, field141;
    u8 color[3], flags, selector, unitIndex;
};
extern int func_0029EAFC(SceneActor *, u8, u8);
extern unsigned char D_8018FC19;
extern int func_002A13EC(int, int, int, int);
extern float func_001FF7EC(short, short);
extern float func_002B1F78(float, float);
extern void *func_0002CD70(void *, int, unsigned int);
extern void func_00023780(void *, int);

void func_0029DC0C(void **record, int sourceArt, int animation, int facing,
                   float x, float y, float z, int field141Arg, int selectorArg,
                   int keepScaleArg, int slotArg, int flagsArg)
{
    SceneActor *actor = *record;
    u8 axis;
    u8 slot = slotArg;
    u8 field141 = field141Arg;
    s16 selector = selectorArg;
    u8 keepScale = keepScaleArg;
    u8 flags = flagsArg;
    actor->slot = slot;
    if (sourceArt != -1) actor->sourceArt = sourceArt;
    if (animation != -1) actor->animation = animation;
    actor->state = func_002A13EC(actor->sourceArt, actor->animation, facing, 0);
    actor->record = -1;
    actor->delay = 0;
    actor->frame = 0;
    actor->field12C = 0;
    actor->field130 = 1.0f;
    for (axis = 0; axis < 3; axis++) {
        if (!keepScale) actor->scale[axis] = 1.0f;
        actor->color[axis] = 255;
        actor->rotation[axis] = 0.0f;
    }
    if (selector != -1) actor->selector = selector;
    /* The retail test checks y again after combining the x and y comparisons. */
    if (((x != -1.0f) | (y != -1.0f)) || y != -1.0f) {
        actor->x = x;
        actor->y = y;
        actor->z = z;
    }
    actor->draw = func_0029EAFC;
    actor->facing = facing;
    actor->nextFacing = facing;
    actor->field141 = field141;
    actor->alternate = 0;
    actor->field13A = 0;
    if (flags != 255) actor->flags = flags;
    if (D_8018FC19 == 2 && (flags & 1)) {
        if (actor->y == -1.0f) actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
        else actor->flags &= ~1;
    } else if (D_8018FC19 == 0 && (flags & 1)) {
        if (actor->y == -1.0f) actor->y = func_002B1F78(actor->x, actor->z);
        else actor->flags &= ~1;
    }
    actor->unitIndex = 255;
    func_0002CD70(actor->channels, 255, 16);
    func_00023780(actor->deltas, 16);
}
