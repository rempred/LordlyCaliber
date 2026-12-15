/*
 * Allocate D_801F0CAC for the stage map selection ring vertices.
 * Start the expanding ring at a radius of 0.05.
 */
typedef signed int s32;
typedef float f32;
void * resource_alloc(unsigned int);
extern void *D_801F0CAC;
extern f32 D_801F39A4;
void func_00113C28(void) {
    D_801F0CAC = resource_alloc(0x800);
    D_801F39A4 = 0.05f;
}
