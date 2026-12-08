#ifndef OB64_GAME_CLASS_COMPARISON_H
#define OB64_GAME_CLASS_COMPARISON_H

/* Compare two class IDs, including the retail groups of equivalent IDs. */
unsigned char class_ids_are_equivalent(unsigned char a, unsigned char b);

/* Absolute linker alias used by the resource callers. */
unsigned char D_8016FF5C(unsigned char a, unsigned char b);

#endif
