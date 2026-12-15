/*
 * Tear down the scripted opening and restore the resource arena.
 * Release animation data, thirteen images, the sprite pool and scene.
 */
typedef unsigned char u8;
typedef unsigned int u32;
void *resource_free(void *ptr);
extern u8 *D_801B81B0;
void func_001D508C(void);
void func_001D143C(void);
void func_001CF9C0(void);
void func_001D7FD4(void) {
    u32 i;
    func_001D508C();
    for (i = 0; i < 13; i++) {
        u8 *b = D_801B81B0;
        void **p = (void **)(b + (0x6C0 + i * 0x10));
        resource_free(*p);
        *p = ((void *)0);
    }
    func_001D143C();
    resource_free(D_801B81B0);
    D_801B81B0 = ((void *)0);
    func_001CF9C0();
}
