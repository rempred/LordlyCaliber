typedef struct SpTaskView SpTaskView;
extern unsigned int read_sp_status_reg(void);

unsigned int func_00024060(SpTaskView *task)
{
    unsigned int *flags = (unsigned int *)((unsigned char *)task + 4);
    unsigned int status = read_sp_status_reg();
    unsigned int yielded = status >> 8;
    yielded &= 1;
    if (status & 0x80) {
        *flags |= yielded;
        *flags &= ~2;
    }
    return yielded;
}
