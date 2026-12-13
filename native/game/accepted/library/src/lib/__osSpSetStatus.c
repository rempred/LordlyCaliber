void __osSpSetStatus(unsigned int status)
{
    *(volatile unsigned int *)0xA4040010 = status;
}
