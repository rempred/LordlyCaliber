typedef unsigned int u32;
extern void *D_800A9E84;
unsigned int cpu_set_int_mask(unsigned int mask);
void func_00019dd0(void *func) {
    u32 mask;
    mask = cpu_set_int_mask(1);
    D_800A9E84 = func;
    cpu_set_int_mask(mask);
}
