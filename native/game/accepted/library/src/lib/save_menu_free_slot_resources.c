/*
 * Release both save slot summaries and the menu graphics on exit.
 * Copy the final slot selection back to D_80187031.
 */
typedef unsigned char u8;
typedef signed int s32;
void *resource_free(void *ptr);
extern void *D_801D7D40;
extern void *D_801D7D44;
extern void *D_801D7D48;
extern s32 D_801D7D4C;
extern u8 D_80187031;
void func_0024B3C4(void) {
    resource_free(D_801D7D40);
    resource_free(D_801D7D44);
    resource_free(D_801D7D48);
    D_80187031 = D_801D7D4C;
}
