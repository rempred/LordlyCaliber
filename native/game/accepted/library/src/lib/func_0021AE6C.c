typedef struct {
    unsigned char pad[0x1AC];
    float progress;
    unsigned int phase;
    unsigned int countdown[3];
} BattleProgress;
extern unsigned char *g_battle_scene_context;
#define PROGRESS ((BattleProgress *)g_battle_scene_context)
extern int func_0020BF7C(void);
extern int func_0020BF8C(void);

void func_0021AE6C(float step, unsigned int extra)
{
    if (PROGRESS->countdown[0]) PROGRESS->countdown[0]--;
    if (PROGRESS->countdown[1]) PROGRESS->countdown[1]--;
    if (PROGRESS->countdown[2]) PROGRESS->countdown[2]--;

    switch (PROGRESS->phase) {
    case 0: PROGRESS->progress += step * 260.0 / 30.0; break;
    case 1: PROGRESS->progress += step * 260.0 / 600.0; break;
    case 2: PROGRESS->progress += step * 260.0 / 1200.0; break;
    }
    PROGRESS->progress += extra * 260.0 / 150.0;
    while (PROGRESS->progress >= 260.0) {
        PROGRESS->progress -= 260.0;
        PROGRESS->phase++;
        switch (PROGRESS->phase) {
        case 1: PROGRESS->countdown[0] = 20; break;
        case 2: PROGRESS->countdown[1] = 20; break;
        case 3: PROGRESS->countdown[2] = 20; break;
        default:
            PROGRESS->progress = 0;
            PROGRESS->phase = 3;
        }
    }
    if ((func_0020BF7C() || func_0020BF8C()) && PROGRESS->phase >= 2) {
        PROGRESS->phase = 2;
        PROGRESS->progress = 260.0f;
    }
}
