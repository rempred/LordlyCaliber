extern int equipment_find_weapon(int item0, int item1, int item2, int item3);

unsigned short battle_actor_find_weapon(void *object)
{
    unsigned short *fields = (unsigned short *)object;

    return equipment_find_weapon(fields[0x1B], fields[0x1C], fields[0x1D], fields[0x1E]);
}
