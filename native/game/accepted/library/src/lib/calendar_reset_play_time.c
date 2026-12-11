typedef signed int s32;
typedef unsigned long long u64;
void func_00025120(u64 t);
void bzero(void *p, s32 n);
void calendar_reset_play_time(void *p) {
    func_00025120(0);
    bzero(p, 4);
}
