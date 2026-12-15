extern unsigned int __OSGlobalIntMask;

extern unsigned int __osDisableInt(void);
extern void __osRestoreInt(unsigned int status);

void osSetGlobalIntMask(unsigned int mask)
{
    unsigned int status = __osDisableInt();
    __OSGlobalIntMask |= mask;
    __osRestoreInt(status);
}

/* The reset preserves the 0x401 mask bits. */
void osResetGlobalIntMask(unsigned int mask)
{
    unsigned int status = __osDisableInt();
    __OSGlobalIntMask &= ~mask | 0x401;
    __osRestoreInt(status);
}

static const unsigned int s_zero_000283c4[27] = { 0 };
