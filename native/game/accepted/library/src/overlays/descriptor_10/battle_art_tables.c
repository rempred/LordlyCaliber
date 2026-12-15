/*
 * Battle art, movement timing inputs and scene placement tables.
 *
 * Battle setup loads resource 0x315736 into D_801D06AC. Its directory feeds the class and
 * equipment lookups, action poses and environment records below. The attack name, effect ID and
 * label index use separate mappings.
 *
 * To change an attack's effect, edit battle_attack_id_to_effect_id and
 * battle_effect_id_to_attack_id together. Check D_801CEE14 separately for shared labels. To
 * change travel time, adjust the two speed bytes per class in D_801D0698 or the 16.0f divisors
 * in battle_art_get_movement_speed_0 and battle_art_get_movement_speed_1. The target timing
 * routines subtract both D_801D068C adjustments from XZ distance before dividing by speed and
 * truncating to an integer.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/battle_art_lookup.h"
#include "game/character_record.h"
#include "game/combat_pose_lookup.h"
#include "game/equipment_data.h"
#include "game/resource_arena.h"
#include "game/scene_projection.h"

typedef struct { s16 x, y, z; } PosePoint;

u8 *D_801D0684;
u8 *D_801D0688;
u8 (*D_801D068C)[2];
u8 *D_801D0690;
u8 *D_801D0694;
u8 *D_801D0698;
s16 *D_801D069C;
s16 *D_801D06A0;
u8 *D_801D06A4;
PosePoint *D_801D06A8;
u8 *D_801D06AC;

/* Adjacent attack IDs can share a label. For example, IDs 23 and 24 both select 22. */
/* The lookup uses 0xA0 entries followed by 12 zero bytes. */
static u8 D_801CEE14[0xAC] = {
      0,   0,   1,   2,   3,   4,   5,   6,   7,   8,
      9,  10,  11,  12,  13,  14,  15,  16,  17,  18,
     19,  20,  21,  22,  22,  23,  24,  25,  26,  27,
     28,  29,  30,  31,  32,  33,  34,  35,  36,  37,
     38,  39,  40,  41,  42,   0,   0,   0,   0,  43,
     44,   0,   0,   0,   0,  45,  45,  46,  46,  47,
     48,  48,  48,  49,  49,  50,  50,  51,  52,  52,
     52,  53,  53,  54,  54,  55,  56,  56,  56,  57,
     57,  58,  58,  59,  60,  60,  60,  61,  61,  62,
     62,  63,  63,  64,  64,  65,  66,  66,  66,  67,
     68,  69,  70,  71,  71,  72,  72,  73,  73,  73,
     74,  74,  75,  75,  76,  76,  76,  77,  77,  78,
     78,  79,  79,  79,  80,  80,  81,  81,  82,  82,
     82,  83,  83,  84,  84,  85,  85,  85,  86,  86,
     87,  87,  88,  88,  88,   0,  89,  90,  91,  92,
     93,  94,  95,  96,  97,  97,  97,  98,  99, 100,
};

/* Paired IDs and the event lookup each have separately referenced halfword labels. */
const u16 D_801CEF10 = 60;
const u16 D_801CEF12 = 29;
const u16 D_801CEF14 = 59;
const u16 D_801CEF16 = 58;
static const u16 s_801CEF18[][2] = {
    { 57, 30 }, { 44, 41 }, { 53, 34 }, { 52, 35 }, { 51, 36 }, { 50, 37 },
    { 49, 48 }, { 47, 38 }, { 46, 39 }, { 45, 40 }, { 56, 31 }, { 55, 32 },
    { 54, 33 }, { 43, 42 }, { 62, 61 }, { 64, 63 }, { 66, 65 }, { 68, 67 },
    { 70, 69 }, { 72, 71 }, { 74, 73 }, { 76, 75 }, { 78, 77 }, { 80, 79 },
    { 82, 81 }, { 84, 83 }, { 86, 85 }, { 93, 92 }, { 95, 94 }, { 93, 92 },
    { 96, 97 }, { 88, 89 }, { 90, 91 }, { 99, 98 }, { 405, 405 }, { 405, 405 },
    { 405, 405 }, { 100, 223 }, { 102, 101 }, { 100, 223 }, { 224, 103 }, { 227, 226 },
    { 225, 104 }, { 106, 105 }, { 407, 407 }, { 407, 407 }, { 407, 407 }, { 108, 107 },
    { 110, 109 }, { 108, 107 }, { 112, 111 }, { 114, 113 }, { 116, 115 }, { 118, 117 },
    { 413, 413 }, { 413, 413 }, { 413, 413 }, { 120, 119 }, { 122, 121 }, { 120, 119 },
    { 228, 123 }, { 125, 124 }, { 127, 126 }, { 222, 131 }, { 418, 417 }, { 418, 417 },
    { 418, 417 }, { 129, 128 }, { 129, 128 }, { 132, 130 }, { 132, 130 }, { 136, 135 },
    { 138, 137 }, { 136, 135 }, { 139, 140 }, { 142, 141 }, { 144, 143 }, { 146, 145 },
    { 421, 421 }, { 421, 421 }, { 421, 421 }, { 148, 148 }, { 149, 149 }, { 147, 147 },
    { 294, 294 }, { 210, 210 }, { 211, 211 }, { 212, 212 }, { 213, 213 }, { 215, 214 },
    { 217, 216 }, { 215, 214 }, { 219, 218 }, { 296, 295 }, { 298, 297 }, { 221, 220 },
    { 221, 220 }, { 221, 220 }, { 200, 198 }, { 201, 199 }, { 200, 198 }, { 203, 202 },
    { 205, 204 }, { 207, 206 }, { 205, 204 }, { 209, 208 }, { 173, 172 }, { 173, 172 },
    { 173, 172 }, { 175, 174 }, { 177, 176 }, { 175, 174 }, { 179, 178 }, { 182, 180 },
    { 183, 181 }, { 182, 180 }, { 185, 184 }, { 187, 186 }, { 187, 186 }, { 187, 186 },
    { 189, 188 }, { 191, 190 }, { 189, 188 }, { 193, 192 }, { 195, 194 }, { 197, 196 },
    { 171, 170 }, { 171, 170 }, { 171, 170 }, { 167, 166 }, { 169, 168 }, { 163, 162 },
    { 165, 164 }, { 161, 160 }, { 161, 160 }, { 161, 160 }, { 151, 150 }, { 153, 152 },
    { 155, 154 }, { 157, 156 }, { 159, 158 }, { 159, 158 }, { 159, 158 }, { 230, 229 },
    { 232, 231 }, { 234, 233 }, { 300, 299 }, { 302, 301 }, { 235, 235 }, { 237, 236 },
    { 239, 238 }, { 241, 240 }, { 243, 242 }, { 245, 244 }, { 247, 246 }, { 249, 248 },
    { 251, 250 }, { 304, 303 }, { 306, 305 }, { 253, 252 }, { 255, 254 }, { 257, 256 },
    { 259, 258 }, { 261, 260 }, { 262, 263 }, { 264, 265 }, { 267, 266 }, { 269, 268 },
    { 271, 270 }, { 273, 272 }, { 275, 274 }, { 277, 276 }, { 279, 278 }, { 281, 280 },
    { 283, 282 }, { 285, 284 }, { 287, 286 }, { 289, 288 }, { 291, 290 }, { 293, 292 },
    { 312, 311 }, { 314, 313 }, { 316, 315 }, { 318, 317 }, { 320, 319 }, { 322, 321 },
    { 324, 323 }, { 328, 327 }, { 330, 329 }, { 332, 331 }, { 334, 333 }, { 337, 335 },
    { 338, 336 }, { 340, 339 }, { 342, 341 }, { 370, 369 }, { 372, 371 }, { 374, 373 },
    { 376, 375 }, { 378, 377 }, { 380, 379 }, { 382, 381 }, { 384, 383 }, { 386, 385 },
    { 388, 387 }, { 390, 389 }, { 392, 391 }, { 394, 393 }, { 396, 395 }, { 398, 397 },
    { 308, 307 }, { 310, 309 }, { 400, 399 }, { 402, 401 }, { 404, 403 }, { 408, 406 },
    { 444, 443 }, { 408, 406 }, { 444, 443 }, { 408, 406 }, { 444, 443 }, { 410, 409 },
    { 412, 411 }, { 410, 409 }, { 412, 411 }, { 410, 409 }, { 412, 411 }, { 416, 415 },
    { 446, 445 }, { 416, 415 }, { 446, 445 }, { 416, 415 }, { 446, 445 }, { 420, 419 },
    { 448, 447 }, { 420, 419 }, { 448, 447 }, { 420, 419 }, { 448, 447 }, { 424, 423 },
    { 450, 449 }, { 424, 423 }, { 450, 449 }, { 424, 423 }, { 450, 449 }, { 426, 425 },
    { 428, 427 }, { 452, 451 }, { 426, 425 }, { 428, 427 }, { 452, 451 }, { 426, 425 },
    { 428, 427 }, { 452, 451 }, { 344, 343 }, { 346, 345 }, { 348, 347 }, { 350, 349 },
    { 352, 351 }, { 354, 353 }, { 356, 355 }, { 358, 357 }, { 360, 359 }, { 362, 361 },
    { 364, 363 }, { 366, 365 }, { 368, 367 }, { 432, 431 }, { 430, 429 }, { 434, 433 },
    { 436, 435 }, { 438, 437 }, { 440, 439 }, { 442, 441 }, { 454, 453 }, { 456, 455 },
    { 458, 457 }, { 464, 463 }, { 462, 461 }, { 460, 459 }, { 466, 465 }, { 468, 467 },
    { 470, 469 }, { 653, 652 }, { 655, 654 }, { 657, 656 }, { 659, 658 }, { 661, 660 },
    { 663, 662 }, { 665, 664 }, { 667, 666 }, { 669, 668 }, { 671, 670 }, { 673, 672 },
    { 675, 674 }, { 677, 676 }, { 679, 678 }, { 663, 662 }, { 669, 668 }, { 661, 660 },
    { 681, 680 }, { 683, 682 }, { 685, 684 }, { 687, 686 }, { 689, 688 }, { 691, 690 },
    { 693, 692 }, { 695, 694 }, { 697, 696 }, { 699, 698 },
};
const u16 D_801CF3F0 = 0;
const u16 D_801CF3F2 = 1;
const u16 D_801CF3F4[] = {
    2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13,
    14, 15, 60, 29, 59, 58, 57, 30, 44, 41, 53, 34,
    52, 35, 51, 36, 50, 37, 49, 48, 47, 38, 46, 39,
    45, 40, 56, 31, 55, 32, 54, 33, 43, 42, 62, 61,
    64, 63, 66, 65, 68, 67, 70, 69, 72, 71, 74, 73,
    76, 75, 78, 77, 80, 79, 82, 81, 84, 83, 86, 85,
    17, 18, 19, 16, 93, 95, 92, 94, 93, 96, 92, 97,
    88, 89, 90, 91, 99, 98, 405, 405, 405, 405, 405, 405,
    100, 102, 223, 101, 100, 224, 223, 103, 227, 226, 225, 104,
    106, 105, 407, 407, 407, 407, 407, 407, 108, 110, 107, 109,
    108, 112, 107, 111, 114, 113, 116, 115, 118, 117, 413, 413,
    413, 413, 413, 413, 120, 122, 119, 121, 120, 228, 119, 123,
    125, 124, 127, 126, 222, 131, 418, 417, 418, 417, 418, 417,
    129, 128, 129, 128, 132, 130, 132, 130, 136, 138, 135, 137,
    136, 139, 135, 140, 142, 141, 144, 143, 146, 145, 421, 421,
    421, 421, 421, 421, 148, 149, 148, 149, 147, 294, 147, 294,
    210, 211, 210, 211, 212, 213, 212, 213, 215, 217, 214, 216,
    215, 219, 214, 218, 296, 295, 298, 297, 221, 220, 221, 220,
    221, 220, 200, 201, 198, 199, 200, 203, 198, 202, 205, 207,
    204, 206, 205, 209, 204, 208, 173, 172, 173, 172, 173, 172,
    175, 177, 174, 176, 175, 179, 174, 178, 182, 183, 180, 181,
    182, 185, 180, 184, 187, 186, 187, 186, 187, 186, 189, 191,
    188, 190, 189, 193, 188, 192, 195, 194, 197, 196, 171, 170,
    171, 170, 171, 170, 167, 166, 169, 168, 163, 162, 165, 164,
    161, 160, 161, 160, 161, 160, 151, 150, 153, 152, 155, 154,
    157, 156, 159, 158, 159, 158, 159, 158, 230, 232, 229, 231,
    234, 233, 300, 302, 299, 301, 235, 237, 235, 236, 239, 241,
    238, 240, 243, 242, 245, 247, 244, 246, 249, 251, 248, 250,
    304, 306, 303, 305, 253, 252, 255, 254, 257, 259, 256, 258,
    261, 260, 262, 264, 263, 265, 267, 266, 269, 268, 271, 270,
    273, 272, 275, 274, 277, 276, 279, 278, 281, 280, 283, 282,
    285, 284, 287, 286, 289, 288, 291, 290, 293, 292, 312, 311,
    314, 313, 316, 315, 318, 317, 320, 319, 322, 321, 324, 323,
    328, 327, 330, 329, 332, 331, 334, 333, 337, 335, 338, 336,
    340, 339, 342, 341, 370, 369, 372, 371, 374, 373, 376, 375,
    378, 377, 380, 379, 382, 381, 384, 383, 386, 385, 388, 387,
    390, 389, 392, 391, 394, 393, 396, 395, 398, 397, 308, 307,
    310, 309, 400, 399, 402, 401, 404, 403, 408, 406, 444, 443,
    408, 406, 444, 443, 408, 406, 444, 443, 410, 409, 412, 411,
    410, 409, 412, 411, 410, 409, 412, 411, 416, 415, 446, 445,
    416, 415, 446, 445, 416, 415, 446, 445, 420, 419, 448, 447,
    420, 419, 448, 447, 420, 419, 448, 447, 424, 423, 450, 449,
    424, 423, 450, 449, 424, 423, 450, 449, 426, 428, 452, 425,
    427, 451, 426, 428, 452, 425, 427, 451, 426, 428, 452, 425,
    427, 451, 344, 343, 346, 345, 348, 347, 350, 349, 352, 351,
    354, 353, 356, 355, 358, 357, 360, 359, 362, 361, 364, 363,
    366, 365, 368, 367, 432, 430, 431, 429, 434, 436, 433, 435,
    438, 440, 437, 439, 442, 454, 441, 453, 456, 458, 455, 457,
    464, 462, 463, 461, 460, 466, 459, 465, 468, 470, 467, 469,
    471, 472, 473, 474, 477, 478, 479, 480, 481, 482, 483, 484,
    485, 486, 487, 488, 489, 490, 491, 492, 493, 494, 495, 496,
    497, 498, 499, 500, 501, 502, 503, 504, 505, 506, 507, 508,
    509, 510, 511, 512, 513, 514, 478, 479, 517, 516, 515, 520,
    519, 518, 523, 522, 521, 526, 525, 524, 529, 528, 527, 532,
    531, 530, 535, 534, 533, 538, 537, 536, 541, 540, 539, 544,
    543, 542, 547, 546, 545, 550, 549, 548, 553, 552, 551, 556,
    555, 554, 559, 558, 557, 562, 561, 560, 565, 564, 563, 568,
    567, 566, 571, 570, 569, 574, 573, 572, 575, 576, 580, 579,
    577, 578, 583, 582, 581, 584, 585, 586, 587, 588, 589, 590,
    591, 592, 593, 594, 595, 598, 597, 596, 601, 600, 599, 602,
    603, 604, 605, 606, 607, 608, 609, 610, 611, 612, 613, 614,
    615, 616, 628, 617, 618, 619, 620, 621, 622, 623, 624, 625,
    626, 627, 634, 633, 632, 637, 636, 635, 638, 641, 640, 639,
    644, 643, 642, 653, 652, 655, 654, 657, 656, 659, 658, 661,
    660, 663, 662, 665, 664, 667, 666, 669, 668, 671, 670, 673,
    672, 675, 674, 677, 676, 679, 678, 663, 662, 669, 668, 661,
    660, 681, 680, 683, 682, 685, 684, 687, 686, 689, 688, 691,
    690, 693, 692, 695, 694, 697, 696, 699, 698, 701, 702, 703,
    704, 705, 706, 709, 710, 707, 708, 711, 712, 714, 715, 716,
    717, 718,
};

extern u8 D_801CECF0[][2];
extern u8 *D_801D0680;
extern u8 *D_801D0738;
extern u8 *D_801D06F4;
extern u8 *D_801D073C;
extern u8 *D_801D0830;

extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *data, u32 key);
extern void *resource_alloc(u32 size);
extern void *resource_free(void *resource);

/* === Attack names and effect codes === */

/*
 * Return the name at attack index 0x37 + index. The sum stays wide and assumes a valid row.
 * This shortcut agrees with the effect decoder only in its first band.
 */
signed char *battle_get_attack_name_at_offset_37(u8 index)
{
    return (s8 *)g_attack_table[index + 0x37].name;
}

/*
 * Encode an attack byte as an effect index. The casts wrap each range test and result modulo
 * 256. Unmapped attacks, including 0x91, share effect 1 with attack 0x38.
 */
s32 battle_attack_id_to_effect_id(u8 code)
{
    /* Attacks 0x11 to 0x2C map to effects 0x61 to 0x7C. */
    if ((u8)(code - 0x11) < 0x1C) {
        return (u8)(code + 0x50);
    }
    /* Adding 0x6E wraps 0x92 to zero. The eight outputs start at 0x7D. */
    if ((u8)(code + 0x6E) < 8) {
        return (u8)(code + 0xEB);
    }
    /* Attacks 0x37 to 0x5A fill effects 0x00 to 0x23. */
    if ((u8)(code - 0x37) < 0x24) {
        return (u8)(code + 0xC9);
    }
    /* Attacks 0x5B to 0x90 resume at 0x27 and end at 0x5C. */
    if ((u8)(code - 0x5B) < 0x36) {
        return (u8)(code + 0xCC);
    }
    /* The three attacks 0x9A to 0x9C occupy the intervening slots 0x24 to 0x26. */
    if ((u8)(code + 0x66) < 3) {
        return (u8)(code + 0x8A);
    }
    return 1;
}

/*
 * Decode the low effect byte to an attack ID. The five bands invert the encoder. The gap 0x5D
 * to 0x60 and all values above 0x84 return attack 1.
 */
u8 battle_effect_id_to_attack_id(unsigned int code)
{
    if ((u8)code < 36) {
        return code + 55;
    }
    if ((u8)(code - 36) < 3) {
        return code + 118;
    }
    if ((u8)(code - 39) < 54) {
        return code + 52;
    }
    if ((u8)(code - 97) < 28) {
        /* Adding 176 to a byte has the same low eight bits as subtracting 0x50. */
        return code + 176;
    }
    if ((u8)(code - 125) < 8) {
        return code + 21;
    }
    return 1;
}

/*
 * Return byte zero of the pair indexed by the low eight bits of index.
 * battle_resolve_combined_action_code keeps kinds 1, 3 and 5 and requires at least two eligible
 * records before applying its masks.
 */
unsigned char battle_get_resolution_kind(int index)
{
    return D_801CECF0[index & 0xFF][0];
}

/* Return the low nibble of the second byte in the same resolution pair. */
int func_00201550(int index)
{
    return D_801CECF0[index & 0xFF][1] & 0xF;
}

/* === Equipment and class art === */

/* Use the full equipment ID as an index into the variant byte table. */
unsigned char battle_art_get_equipment_variant(unsigned short itemId)
{
    return D_801D0680[itemId];
}

/*
 * Return the primary class response if its related class is ownerContext, otherwise the
 * secondary response. In hit resolution a miss uses pose mode 2 for a nonzero response and mode
 * 1 for zero. The hit roll precedes that choice.
 */
unsigned char battle_art_get_class_response_byte(int sourceArt, int ownerContext)
{
    unsigned char *entry;

    if (g_class_records[sourceArt].related_class_id != ownerContext) {
        entry = D_801D0684 + ownerContext;
    } else {
        entry = D_801D0684 + sourceArt;
    }
    return *entry;
}

/*
 * Read the low 12 bits of the body word for the related primary or the fallback secondary. Each
 * class has four words. Supply flags as 0 or 1 since neither index is masked.
 */
int func_002015C8(int sourceArt, int ownerContext, int flagA, int flagB)
{
    int classBlock = ownerContext * 4;
    int flagOffset;

    if (g_class_records[sourceArt].related_class_id != ownerContext) {
        flagOffset = flagA * 2;
    } else {
        flagOffset = flagA * 2;
        classBlock = sourceArt * 4;
    }
    /* flagA selects the pair and flagB selects the word within it. */
    return ((u16 *)D_801D0690)[flagOffset + classBlock + flagB] & 0xFFF;
}

/*
 * Return the high four bits of the same body word. Keep flag order consistent with the resource
 * lookup when selecting a matching variant.
 */
int battle_art_get_body_variant(int sourceArt, int ownerContext, int flagA, int flagB)
{
    int classBlock = ownerContext * 4;
    int flagOffset;

    if (g_class_records[sourceArt].related_class_id != ownerContext) {
        flagOffset = flagA * 2;
    } else {
        flagOffset = flagA * 2;
        classBlock = sourceArt * 4;
    }
    return (unsigned int)((u16 *)D_801D0690)[flagOffset + classBlock + flagB] >> 12;
}

/* === Movement and action poses === */

/*
 * Return the speed used by battle_actor_compute_approach_time. Divide slot 0 by 16, preferring
 * the related primary unless its byte is 0xFF. The secondary byte has no further fallback.
 */
float battle_art_get_movement_speed_0(int sourceArt, int ownerContext)
{
    float value;
    unsigned char entry;

    if (g_class_records[sourceArt].related_class_id == ownerContext &&
        (entry = D_801D0698[sourceArt * 2]) != 0xFF) {
        value = (float)entry / 16.0f;
    } else {
        /* A fallback of 0xFF gives 15.9375. The timing functions do not guard against zero. */
        value = (float)D_801D0698[ownerContext * 2] / 16.0f;
    }
    return value;
}

/*
 * Compute the speed used by battle_actor_compute_return_time from slot 1. A class mismatch or
 * primary 0xFF selects the secondary byte. Both paths divide by 16 without a minimum speed.
 */
float battle_art_get_movement_speed_1(int sourceArt, int ownerContext)
{
    float value;
    unsigned char entry;

    if (g_class_records[sourceArt].related_class_id == ownerContext &&
        (entry = D_801D0698[sourceArt * 2 + 1]) != 0xFF) {
        value = (float)entry / 16.0f;
    } else {
        value = (float)D_801D0698[ownerContext * 2 + 1] / 16.0f;
    }
    return value;
}

/* Return byte entryIndex of row rowIndex, using a stride of three with no bounds checks. */
unsigned char func_00201778(int rowIndex, int entryIndex)
{
    return D_801D0688[rowIndex * 3 + entryIndex];
}

/*
 * Find the first four byte row for actionId and return its mode byte. Modes 0, 1 and 2 occupy
 * the three bytes following the key. The caller supplies a valid rawMode. A terminating key of
 * 0xFF yields selector 0x28.
 */
int battle_art_get_action_pose_selector(int sourceArt, int ownerContext, int actionId, int rawMode)
{
    unsigned char *table = D_801D0694;
    unsigned char *entry;
    unsigned short offset;
    unsigned char key;

    /* An unrelated class pair goes directly to the secondary list. */
    if (g_class_records[sourceArt].related_class_id == ownerContext) {
        /* The directory stores 16 bit offsets measured in bytes from the table base. */
        offset = ((unsigned short *)table)[sourceArt];
        entry = table + offset;
        /* Only the primary offset has a missing list sentinel. The secondary must resolve. */
        if (offset == 0xFFFF) {
            entry = table + ((unsigned short *)table)[ownerContext];
        }
    } else {
        entry = table + ((unsigned short *)table)[ownerContext];
    }
    /* A missing action in a valid primary list goes straight to the default. */
    while ((key = *entry) != 0xFF) {
        if (key == actionId) {
            return entry[rawMode + 1];
        }
        entry += 4;
    }
    return 0x28;
}

/*
 * Return the source spacing byte from secondary slot 0. Only a related pair with both entries
 * set to 0xFF converts that sentinel to zero.
 */
unsigned char battle_art_get_source_distance_adjustment(int sourceArt, int ownerContext)
{
    if (g_class_records[sourceArt].related_class_id == ownerContext) {
        if (D_801D068C[sourceArt][0] == 0xFF && D_801D068C[ownerContext][0] == 0xFF) {
            return 0;
        }
    }
    /* A usable primary byte can still leave a secondary value of 255 in the result. */
    return D_801D068C[ownerContext][0];
}

/*
 * Return target spacing from secondary slot 1 with the same double 0xFF exception. Target
 * travel times subtract the sum of these two spacings without clamping at zero.
 */
u8 battle_art_get_target_distance_adjustment(s32 primary_class_id, s32 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id && D_801D068C[primary_class_id][1] == 0xFF &&
        D_801D068C[secondary_class_id][1] == 0xFF) {
        return 0;
    }
    return D_801D068C[secondary_class_id][1];
}

/* === Environment placement records === */

/*
 * Return the signed kind at row_index in environment table_index. A null out queries the kind.
 * Kind -1 ends the list without writing. Other kinds fill selected fields of out, leaving
 * unused fields untouched. Allow space for 12 halfwords.
 */
s16 battle_scene_decode_unit_row(s32 table_index, s32 row_index, s16 *out)
{
    s16 pad[1];
    s16 *row;
    s16 kind;
    /* The signed directory entry counts bytes. Each subsequent unit row spans 11 halfwords. */
    row = (s16 *)((u8 *)D_801D069C + D_801D069C[table_index]);
    row += row_index * 11;
    kind = row[0];
    if (kind != -1) {
        if (out == 0) {
            return kind;
        }
        if (kind == -2) {
            /*
             * For kind -2, out[7] gives the count and out[5] fixes Z. Selectors range from
             * out[2] through out[6]. X starts at out[8] and Y at out[9], with exclusive upper
             * bounds at out[10] and out[11].
             */
            out[0] = row[1];
            out[1] = row[2];
            out[2] = row[3];
            out[6] = row[4];
            out[7] = row[5];
            out[8] = row[6];
            out[9] = row[7];
            out[10] = row[8];
            out[11] = row[9];
            out[5] = row[10];
        } else {
            /* A single unit supplies resource, variant, pose selector and XYZ in order. */
            out[0] = kind;
            out[1] = row[1];
            out[2] = row[2];
            out[3] = row[3];
            out[4] = row[4];
            out[5] = row[5];
            out[7] = 1;
        }
    }
    return row[0];
}

/*
 * Decode a 13 halfword object row and return its kind. The signed environment offset counts
 * bytes. A null out or kind -1 skips all writes. Repeated objects use up to 18 output
 * halfwords.
 */
s16 battle_scene_decode_object_row(s32 table_index, s32 row_index, s16 *out)
{
    s16 *row = (s16 *)((u8 *)D_801D06A0 + D_801D06A0[table_index]);
    s16 kind;
    row += row_index * 13;
    kind = row[0];
    if (kind != -1) {
        if (out == 0) {
            return kind;
        }
        if (kind == -2) {
            /*
             * For kind -2, out[11] gives the count. The caller samples X in [out[12], out[15]),
             * Z in [out[13], out[14]) and Y in [out[17], out[16]). Keep each span positive for
             * the remainder operation.
             */
            out[0] = row[1];
            out[1] = row[2];
            out[2] = row[3];
            out[9] = row[4];
            out[10] = row[5];
            out[11] = row[6];
            out[12] = row[7];
            out[13] = row[8];
            out[14] = row[9];
            out[15] = row[10];
            out[16] = row[11];
            out[17] = row[12];
        } else {
            out[0] = kind;
            out[1] = row[1];
            out[2] = row[2];
            out[4] = row[3];
            /* A stored Y of 0x8000 becomes zero before the caller sees it. */
            if ((u16)row[4] == 0x8000) {
                out[5] = 0;
            } else {
                out[5] = row[4];
            }
            out[6] = row[5];
            /* Bit 0 of out[3] selects the child offsets in out[7] and out[8]. */
            out[3] = row[6];
            out[7] = row[7];
            out[8] = row[8];
            out[11] = 1;
        }
    }
    return row[0];
}

/* === Attack labels and environment values === */

/*
 * Return the label byte for attack IDs 0 through 159. Larger unsigned indices use label 100,
 * also the entry for ID 159.
 */
int battle_get_attack_label_index(unsigned int index)
{
    if (index >= 0xA0U) {
        return 0x64;
    }
    return D_801CEE14[index];
}

/* Return the environment byte used for the secondary child's alpha. */
s32 battle_scene_get_secondary_child_alpha(s32 index)
{
    return D_801D06A4[index];
}

/* Return the signed X component of the indexed scene reference point. */
s32 battle_scene_get_pose_point_x(s32 index)
{
    return D_801D06A8[index].x;
}

/* Return the signed Y component of the same three halfword record. */
int battle_scene_get_pose_point_y(int index)
{
    return D_801D06A8[index].y;
}

/* Return the signed Z component of the indexed scene reference point. */
int battle_scene_get_pose_point_z(int index)
{
    return D_801D06A8[index].z;
}

/* === Scene table lifetime === */

/*
 * Read the scene art resource, retain the prefix sized by halfword 15 and publish 15 pointers
 * into that copy. The temporary DMA buffer is released after publication.
 */
void battle_art_load_scene_tables(void)
{
    u8 *source;
    u8 *base;
    u32 offset;
    u8 *table0;
    u8 *table1;
    u8 *table2;
    u8 *table3;
    u8 *table4;
    u8 *table5;
    u8 *table6;
    u8 *table7;
    u8 *table8;
    u8 *table9;
    u8 *table10;
    u8 *table11;
    u8 *table12;
    u8 *table13;
    u8 *table14;

    source = resource_alloc_tree_scan(resource_read_header_size(0x315736));
    resource_dma_read(source, 0x315736);
    D_801D06AC = resource_alloc(((u16 *)source)[15]);
    /* This project's memcpy takes the source first and the destination second. */
    bcopy(source, D_801D06AC, ((u16 *)source)[15]);
    base = D_801D06AC;
    /* Halfwords 0 through 14 are byte offsets relative to the retained base. */
    offset = ((u16 *)base)[0];
    table0 = base + offset;
    offset = ((u16 *)base)[1];
    table1 = base + offset;
    offset = ((u16 *)base)[2];
    table2 = base + offset;
    offset = ((u16 *)base)[3];
    table3 = base + offset;
    offset = ((u16 *)base)[4];
    table4 = base + offset;
    offset = ((u16 *)base)[5];
    table5 = base + offset;
    offset = ((u16 *)base)[6];
    table6 = base + offset;
    offset = ((u16 *)base)[7];
    table7 = base + offset;
    offset = ((u16 *)base)[8];
    table8 = base + offset;
    offset = ((u16 *)base)[9];
    table9 = base + offset;
    offset = ((u16 *)base)[10];
    table10 = base + offset;
    offset = ((u16 *)base)[11];
    table11 = base + offset;
    offset = ((u16 *)base)[12];
    table12 = base + offset;
    offset = ((u16 *)base)[13];
    table13 = base + offset;
    offset = ((u16 *)base)[14];
    table14 = base + offset;
    /*
     * Slots 0 to 4 hold body words, speeds, equipment variants, responses and three byte rows.
     */
    D_801D0690 = table0;
    D_801D0698 = table1;
    D_801D0680 = table2;
    D_801D0684 = table3;
    D_801D0688 = table4;
    /* Slots 5 and 6 supply color data. Slots 7 and 8 select action poses and spacing. */
    D_801D0738 = table5;
    D_801D06F4 = table6;
    D_801D0694 = table7;
    D_801D068C = (u8 (*)[2])table8;
    /* Slots 9 to 12 supply unit and object lists, child alpha and XYZ points by environment. */
    D_801D069C = (s16 *)table9;
    D_801D06A0 = (s16 *)table10;
    D_801D06A4 = table11;
    D_801D06A8 = (PosePoint *)table12;
    /*
     * Slot 13 supplies cast rows keyed by action and secondary class. In byte 2 the low six
     * bits give the base selector and the upper bits control the column adjustment. Slot 14
     * holds attack label palettes at eight byte intervals.
     */
    D_801D073C = table13;
    D_801D0830 = table14;
    resource_free(source);
}

/* Free and clear the shared base only. Reload before using any derived table pointer again. */
void battle_art_free_scene_tables(void)
{
    resource_free(D_801D06AC);
    D_801D06AC = 0;
}
