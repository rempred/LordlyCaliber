unsigned char equipment_get_protect_flags(int arg0) {
    return (*(unsigned char *)((signed char *)((((arg0 & 0xFFFF) << 5) + 0x80190000)) + (-0x3BD8)));
}
