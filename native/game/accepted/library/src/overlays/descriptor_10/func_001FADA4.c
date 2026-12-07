extern unsigned char D_8018F481;
extern unsigned char D_801CEAB8[][4];
extern int rand(void);

int func_001FADA4(unsigned int selection)
{
    /* Retail reserves 0x70 bytes beyond saved registers and outgoing arguments. */
    unsigned char stack_space[0x70];
    unsigned int group;
    unsigned char stage;

    if ((selection != 15) & (selection != 19)) {
        group = (selection - 1) % 22;
        rand();
        rand();
        return D_801CEAB8[group][rand() & 3];
    }
    if (selection == 15) {
        stage = D_8018F481;
        if (stage == 46 || stage == 47)
            return 58;
        if (stage == 48)
            return 58;
        rand();
        rand();
        return (rand() & 1) + 21;
    }
    if (selection == 19) {
        switch (D_8018F481) {
        case 7: return 51;
        case 17: return 59;
        case 20: return 52;
        case 31: return 55;
        case 43: return 53;
        case 48: return 54;
        case 46: return 57;
        }
    }
    return 0;
}
