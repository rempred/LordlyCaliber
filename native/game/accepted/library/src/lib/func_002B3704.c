typedef unsigned char u8;
void *func_000016C4(void *ptr);
extern u8 *g_cutscene_dispatch_state;
void func_002B3704(void) {
    if (g_cutscene_dispatch_state != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_cutscene_dispatch_state) + (0x4C))));
        func_000016C4((*(void * *)((u8 *)(g_cutscene_dispatch_state) + (0x50))));
        func_000016C4(g_cutscene_dispatch_state);
        g_cutscene_dispatch_state = ((void *)0);
    }
}
