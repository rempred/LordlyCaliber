typedef unsigned long long u64;
typedef struct {
    unsigned short hours;
    unsigned char minutes;
    unsigned char seconds;
} TimeFields;

extern void func_00025120(u64 ticks);

void func_00042b2c(void *value)
{
    TimeFields *time = value;
    u64 seconds = (u64)time->hours * 3600 + (u64)time->minutes * 60 + (u64)time->seconds;
    func_00025120(seconds * 46875000);
}
