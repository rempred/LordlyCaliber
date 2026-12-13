#ifndef LORDLY_SCRIPT_CONTROL_H
#define LORDLY_SCRIPT_CONTROL_H
/* Control words set the high bit of the opcode. */
#define SCRIPT_CONTROL(op) ((1u << 31) | (op))
#endif
