typedef unsigned char u8;
typedef signed short s16;
typedef struct {
    s16 h0;
    s16 h2;
    u8 b4;
    u8 b5;
    u8 b6;
    u8 b7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
} StFC10;
extern StFC10 *g_cutscene_fade_state;
void cutscene_fade_stop(void) {
    if (g_cutscene_fade_state != ((void *)0)) {
        g_cutscene_fade_state->b7 = 1;
    }
}
