#ifndef OB64_GAME_STAGE_MAP_DIALOG_CALLS_H
#define OB64_GAME_STAGE_MAP_DIALOG_CALLS_H

/* This entry returns the slot from the allocation call at ROM 0xEC8A0. */
int func_000ec838(unsigned char windowId, unsigned short text, unsigned short x, unsigned short y,
                  unsigned short targetX, unsigned short targetY, short packed,
                  unsigned char flag4, unsigned char flag8);
int func_8019FAD8(unsigned char windowId, unsigned short text, unsigned short x, unsigned short y,
                  unsigned short targetX, unsigned short targetY, short packed,
                  unsigned char flag4, unsigned char flag8);
int func_000ec9ec(unsigned char channel);
int func_8019FC8C(unsigned char channel);
int D_8019FC8C(unsigned char channel);

#endif
