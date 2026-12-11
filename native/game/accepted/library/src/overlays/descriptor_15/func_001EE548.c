typedef signed int s32;
void func_00019e10(void);
s32 func_001EE07C(void);
void *func_001EE548(void) {
    void *result;
    do {
        func_00019e10();
        result = (void *)func_001EE07C();
    } while (result == 0);
    return result;
}
