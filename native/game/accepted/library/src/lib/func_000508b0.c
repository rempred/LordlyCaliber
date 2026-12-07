typedef unsigned short u16;

int func_000508b0(u16 code)
{
    u16 lead = code >> 8;
    u16 trail = code & 0xff;
    unsigned int value;

    if (lead >= 0xe0) {
        lead -= 0x40;
    }
    lead = ((lead - 0x81U) << 1) + 0x21;
    if (trail >= 0x80) {
        trail--;
    }
    if (trail >= 0x9e) {
        lead++;
        trail -= 0x7d;
    } else {
        trail -= 0x1f;
    }
    value = (u16)(trail | (lead << 8));
    return (value & 0xffff) | 0x8080;
}
