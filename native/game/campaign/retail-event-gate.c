extern unsigned short lc_event_gate_frame[];
extern unsigned char lc_event_phase;
extern unsigned char *lc_mission_program;
extern unsigned char *lc_secondary_program;
int lc_event_gate_lookup(const unsigned char *handler, unsigned short *registers,
                         unsigned int selector)
{
    const unsigned char *program;
    unsigned int table, target, mode, i, handlerOffset;
    const unsigned char *directory, *entry;
    /* Mission dispatch supplies the individual handler. Phase 0 runs the
       shared mission program in 0x80197b1c (row 65); phase 1 runs the active
       mission or investigation program in 0x80197b18. */
    if (lc_event_phase == 1) program = lc_mission_program;
    else if (lc_event_phase == 0) program = lc_secondary_program;
    else return -1;
    if (!program || (unsigned int)handler < (unsigned int)program) return -1;
    handlerOffset = (unsigned int)handler - (unsigned int)program;
    table = ((unsigned int)program[0] << 8) | program[1];
    if (table < 1040U || handlerOffset < 12 || handlerOffset >= table - 1028U || (handlerOffset & 1U)) return -1;
    directory = program + table - 1028U;
    if (directory[0] != 'L' || directory[1] != 'C' ||
        directory[2] != 'J' || directory[3] != 'G') return -1;
    entry = directory + 4 + (selector & 255U) * 4U;
    target = ((unsigned int)entry[0] << 8) | entry[1];
    mode = entry[2];
    if (entry[3] || mode > 2U || target < 6U || target * 2U >= table - 1028U) return -1;
    if (mode == 1U) {
        for (i = 0; i < 8U; ++i) lc_event_gate_frame[i] = registers[i];
    } else if (mode == 2U) {
        for (i = 0; i < 8U; ++i) registers[i] = lc_event_gate_frame[i];
    }
    return (unsigned short)(target - handlerOffset / 2U - 1U);
}
