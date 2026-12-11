unsigned char battle_formation_row_to_rank(int index)
{
    return *(unsigned char *)((signed char *)(index + 0x801D0000) - 0x374);
}
