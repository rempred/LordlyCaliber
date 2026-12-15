/*
 * Stage map messages and two choice dialogs.
 *
 * Both update functions share Dialog134 at D_801ED540. An id of -1
 * means idle. The first call captures the arguments and opens panels.
 * Later calls poll the existing dialog. Keep the substitution strings
 * alive until drawing finishes.
 *
 * To add a command choice, route its id to stage_map_update_choice_dialog
 * in stage_map_handle_command_dialog_response and supply a label triple
 * below. Keep expanded lines and option strings under 0x100 bytes so
 * the cleared draw buffers retain a terminating zero.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/dialog134.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_map_message_table.h"
#include "game/stage_map_squad_order.h"

s32 D_801F0B40;
struct { s32 y; } D_801F0B48;

extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;

extern u8 D_8019EE40[];
extern u16 *D_800C4C4C;

void func_00052284(Panel *w);
void func_0015DF10(u32 se);
void bzero(void *p, s32 n);
s32 func_00051450(u8 c);
void stage_map_draw_message_header_style_1(s32 x, s32 y);
void stage_map_draw_message_header_style_2(s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);
u8 func_0004f2e4(u8 c, s32 a);

static void func_001354FC(Dialog134 *dialog, s32 *rectangles);
static s32 func_00135670(s32 a);

static const u32 s_padding_801EEB88[2] = { 0 };
const u32 D_801EEB90[5] = { 0, 1, 2, 3, 4 };

/* Messages are word padded. Octal escapes preserve the embedded control bytes. */
static const char s_message_801EEBA4[68] = "Legion led by the commander of\201\227battalion may not use this item.";
static const char s_message_801EEBE8[52] = "Winning condition:\201\227 Entering enemy headquarters.";
static const char s_message_801EEC1C[60] = "Legion led by \201\224 will\201\227retreat back to the headquarters.";
static const char s_message_801EEC58[40] = "Legion led by \201\224\201\227will be dispatched.";
static const char s_message_801EEC80[60] = "The legion has disbanded, due to the\201\227petrification of \201\224.";
static const char s_message_801EECBC[68] = "The unit led by the commander of\201\227battalion may not use this item.";
static const char s_message_801EED00[80] = "The move type of the unit led by\201\227\201\224 has been altered.\201\227This unit can now move.";
static const char s_message_801EED50[44] = "Immobile unit may\201\227not change direction.";
static const char s_message_801EED7C[76] = "Cannot be assigned as a Leader because\201\227this character is incapacitated.";
static const char s_message_801EEDC8[72] = "Orders cannot be given while the group\201\227is demolishing the castle gate.";
static const char s_message_801EEE10[68] = "This item cannot be used because\201\227the Unit Leader is incapacitated.";
static const char s_message_801EEE54[44] = "Losing condition :\201\227 Death of Prince Yumil.";
static const char s_message_801EEE80[76] = "You are about to end the description of\201\227the View Status command. Proceed?";
static const char s_message_801EEECC[28] = "\"What do you have on sale?\"";
static const char s_message_801EEEE8[20] = "\"Hmm\201c Let's see\201c\"";
static const char s_message_801EEEFC[24] = "\"What should I get?\"";
static const char s_message_801EEF14[20] = "\"What do we need?\"";
static const char s_message_801EEF28[24] = "\"This is all you got?\"";
static const char s_message_801EEF40[52] = "\"I shouldn't expect much from\201\227 a place like this.\"";
static const char s_message_801EEF74[28] = "Destination is not decided.";
static const char s_message_801EEF90[28] = "This item cannot be used.";
static const char s_message_801EEFAC[48] = "The enemy was unstirred by your\201\227persuasion.";
static const char s_message_801EEFDC[24] = "to join your battalion.";
static const char s_message_801EEFF4[20] = "%s was persuaded";
static const char s_message_801EF008[16] = "%s was found.";
static const char s_message_801EF018[36] = "You are about to use \201\224.\201\227Proceed?";
static const char s_message_801EF03C[12] = "which unit?";
static const char s_message_801EF048[16] = "Use the item on";
static const char s_message_801EF058[12] = " was found.";
static const char s_message_801EF064[24] = "No items were located.";
static const char s_message_801EF07C[24] = " joined your battalion.";
static const char s_message_801EF094[24] = "turned into a zombie.";
static const char s_message_801EF0AC[28] = "to life as an Angel Knight.";
static const char s_message_801EF0C8[24] = " has been brought back";
static const char s_message_801EF0E0[20] = "from the legion.";
static const char s_message_801EF0F4[28] = "This unit will be removed";
static const char s_message_801EF110[24] = "to add to the legion?";
static const char s_message_801EF128[24] = "Which unit do you want";
static const char s_message_801EF140[20] = "\201\224 will be carried.";
static const char s_message_801EF154[32] = "\201\224 will be sent to\201\227the depot.";
static const char s_message_801EF174[40] = "Will you proceed to purchase\201\227\201\224 x \201\220?";
static const char s_message_801EF19C[40] = "Will the unit led by \201\224\201\227carry the \201\220?";
static const char s_message_801EF1C4[32] = "Cannot be used in this mission.";
static const char s_message_801EF1E4[60] = "This cannot be used on the unit\201\227which belongs to a legion.";
static const char s_message_801EF220[128] = "You cannot enlist any more characters\201\227to the battalion.\201\227Please remove a character from the\201\227battalion in the Organize Screen.";
static const char s_message_801EF2A0[72] = "No enemy units with the character\201\227information ascertained were found.";
static const char s_message_801EF2E8[40] = "No usable items are in the inventory.";
static const char s_message_801EF310[36] = "The item will be sent to the depot.";
static const char s_message_801EF334[44] = "You cannot purchase any more of this\201\227item.";
static const char s_message_801EF360[32] = "You have an insufficient fund.";
static const char s_message_801EF380[48] = "The commander of battalion cannot be\201\227changed.";
static const char s_message_801EF3B0[60] = "This character is not capable of\201\227commanding the legion.";
static const char s_message_801EF3EC[68] = "This character is not capable of\201\227becoming a leader of the unit.";
static const char s_message_801EF430[32] = "No matching units were found.";
static const char s_message_801EF450[80] = "Exchange is not permitted because the\201\227link to the Legion Core will be cut off.";
static const char s_message_801EF4A0[72] = "Exchange is not permitted because it is\201\227not linked to the Legion Core.";
static const char s_message_801EF4E8[36] = "Legion Leader cannot be replaced.";
static const char s_message_801EF50C[48] = "You cannot add any more units to this\201\227legion.";
static const char s_message_801EF53C[32] = "This unit is already selected.";
static const char s_message_801EF55C[84] = "Relocation is not permitted because the\201\227link to the Legion Core will be cut off.";
static const char s_message_801EF5B0[76] = "Relocation is not permitted because it\201\227is not linked to the Legion Core.";
static const char s_message_801EF5FC[48] = "Relocation of Legion Leader is not\201\227permitted.";
static const char s_message_801EF62C[48] = "Some characters are not assigned to\201\227a unit.";
static const char s_message_801EF65C[68] = "The maximum number of items that\201\227the unit can carry will change.";
static const char s_message_801EF6A0[52] = "Select the unit to exchange\201\227the character with.";
static const char s_message_801EF6D4[80] = "If this soldier is removed, a unit within\201\227the legion will not be maintained.";
static const char s_message_801EF724[36] = "This character is already selected.";
static const char s_message_801EF748[44] = "Unit Leader cannot beremoved from the unit.";
static const char s_message_801EF774[60] = "Cannot place characters\201\227adjacent to a L-sized character.";
static const char s_message_801EF7B0[56] = "Not enough space available\201\227to add a L-sized character.";
static const char s_message_801EF7E8[36] = "No more characters can be enlisted.";
static const char s_message_801EF80C[28] = "Returning to the World Map.";
static const char s_message_801EF828[76] = "Since \201\224 is petrified,\201\227this unit will retreat back\201\227to the headquarters.";
static const char s_message_801EF874[16] = "It got away\201c";
static const char s_message_801EF884[44] = "Unit led by \201\224 has\201\227encountered a wild \201\220.";
static const char s_message_801EF8B0[120] = "                         WARNING:\201\227  Legions cannot be used in this mission.\201\227      They will be disbanded into units.";
static const char s_message_801EF928[32] = "Cannot encamp at this location.";
static const char s_message_801EF948[28] = "This will end the tutorial.";
static const char s_message_801EF964[64] = "Winning condition:\201\227 Taking over the forts defending Winnea.";
static const char s_message_801EF9A4[52] = "Cannot be done while\201\227demolishing the castle gate.";
static const char s_message_801EF9D8[60] = "The unit led by \201\224 will\201\227begin demolishing the castle gate.";
static const char s_message_801EFA14[36] = "Winning condition:\201\227 Defeating \201\224.";
static const char s_message_801EFA38[44] = "Winning condition:\201\227 Rescuing Prince Yumil.";
static const char s_message_801EFA64[48] = "Losing condition :\201\227 Exceeding the time limit.";
static const char s_message_801EFA94[68] = "Losing condition :\201\227 Invasion of your headquarters.\201\227 Death of \201\224.";
static const char s_message_801EFAD8[56] = "Winning condition:\201\227 Taking over enemy headquarters.";
static const char s_message_801EFB10[20] = "CONGRATULATIONS!";
static const char s_message_801EFB24[12] = "GAME OVER";
static const char s_message_801EFB30[88] = "Due to the death of \201\224,\201\227this unit    will initiate retreat\201\227back to the headquarters.";
static const char s_message_801EFB88[72] = "You are about to save the current\201\227status and quit the game. Proceed?";
static const char s_message_801EFBD0[52] = "There is no means of moving\201\227an immobile legion.";
static const char s_message_801EFC04[84] = "Since the move type of the unit\201\227led by \201\224 was altered,\201\227the unit became immobile.";
static const char s_message_801EFC58[44] = "Unit led by \201\224 captured\201\227the stronghold \201\220.";
static const char s_message_801EFC84[104] = "Legion led by \201\224 is unable\201\227to manage all the units in it.\201\227Some units will separate from the legion.";
static const char s_message_801EFCEC[48] = "Unit led by \201\224 will\201\227retreat to headquarters.";
static const char s_message_801EFD1C[36] = "Unit led by \201\224\201\227will be dispatched.";
static const char s_message_801EFD40[44] = "Unit led by \201\224\201\227reached the destination.";
static const char s_message_801EFD6C[52] = "The stronghold \201\224 has\201\227been captured by the enemy.";
static const char s_message_801EFDA0[96] = "All members of the unit led by\201\227\201\224 have been petrified.\201\227Retreating back to the headquarters.";
static const char s_message_801EFE00[140] = "Since this legion consists of\201\227\201\224 units, maximum number\201\227of dispatchable units will be exceeded.\201\227Current # units: \201\220\201\227Maximum # units: \201\223";
static const char s_message_801EFE8C[36] = "Immobile unit may\201\227not be moved.";
static const char s_message_801EFEB0[52] = "Due to the death of \201\224,\201\227the legion has disbanded.";
static const char s_message_801EFEE4[40] = "The group will stop at this location.";
static const char s_message_801EFF0C[32] = "The group will start moving.";
static const char s_message_801EFF2C[96] = "There is no need to camp, since\201\227the designated unit/legion core\201\227is stationed in a stronghold.";
static const char s_message_801EFF8C[72] = "There is no need to camp, since\201\227the unit is stationed in a stronghold.";
static const char s_message_801EFFD4[36] = "Unit led by \201\224\201\227has broken camp.";
static const char s_message_801EFFF8[32] = "Unit led by \201\224\201\227has encamped.";
static const char s_message_801F0018[32] = "This unit requires more rest.";
static const char s_message_801F0038[40] = "There is no need for this unit to camp.";
static const char s_message_801F0060[36] = "Cannot change the march formation.";
static const char s_message_801F0084[64] = "Legion led by \201\224 will\201\227The march formation will be canceled.";
static const char s_message_801F00C4[48] = "Legion led by \201\224 will\201\227form a march formation.";
static const char s_message_801F00F4[24] = "\203I\203v\203V\203\207\203\223\202\252\223\374\202\351\227\\\222\350\201I";
static const char s_message_801F010C[48] = "You cannot select the same location as\201\227before.";
static const char s_message_801F013C[36] = "You cannot dispatch any more units.";
static const char s_message_801F0160[40] = "There are no units to be dispatched.";
static const char s_message_801F0188[36] = "The Stop option will be activated.";
static const char s_message_801F01AC[52] = "Target of the unit led by\201\227\201\224 has been eliminated.";
static const char s_message_801F01E0[48] = "Unit led by \201\224 is\201\227about to engage in combat.";
static const char s_message_801F0210[20] = "Changing direction.";
static const char s_message_801F0224[28] = "Cannot assign while moving.";
static const char s_message_801F0240[40] = "Unit led by \201\224 has\201\227lost the target.";
static const char s_message_801F0268[28] = "Enemy has been detected.";
static const char s_message_801F0284[52] = "Unit led by \201\224 liberated\201\227the stronghold \201\220.";

const FormationPositionOrder D_801F02B8 = { { 0, 1, 3, 2, 4, 6, 5, 7, 8 } };
static const u32 s_padding_801F02C4 = 0;

extern const char D_801ED270[];

extern const char D_801ED278[];

extern const char D_801ED288[];

extern const char D_801ED28C[];

/* Message IDs are direct indices. Multiple IDs can share a single string. */
const char *D_801ED290[129] = {
    s_message_801F0284, s_message_801F0268, s_message_801F0240, s_message_801F0224,
    s_message_801F0210, s_message_801F01E0, s_message_801F01AC, s_message_801F0188,
    s_message_801F0160, s_message_801F013C, s_message_801F010C, s_message_801F00F4,
    s_message_801F00C4, s_message_801F0084, s_message_801F0060, s_message_801F0038,
    s_message_801F0018, s_message_801EFFF8, s_message_801EFFD4, s_message_801EFF8C,
    s_message_801EFF2C, s_message_801EFF0C, s_message_801EFEE4, s_message_801EFEB0,
    s_message_801EFE8C, s_message_801EFE00, s_message_801EFDA0, s_message_801EFD6C,
    s_message_801EFD40, s_message_801EFD1C, s_message_801EFCEC, s_message_801EFC84,
    s_message_801EFC58, s_message_801EFC04, s_message_801EFBD0, s_message_801EFB88,
    s_message_801EFB30, s_message_801EFB24, s_message_801EFB10, s_message_801EFAD8,
    s_message_801EFA94, s_message_801EFA64, s_message_801EFA38, s_message_801EFA14,
    s_message_801EF9D8, s_message_801EF9A4, s_message_801EF964, s_message_801EF948,
    s_message_801EF928, s_message_801EF8B0, s_message_801EF884, s_message_801EF874,
    s_message_801EF828, s_message_801EF80C, s_message_801EF7E8, s_message_801EF7B0,
    s_message_801EF774, s_message_801EF748, s_message_801EF724, s_message_801EF6D4,
    s_message_801EF6A0, s_message_801EF65C, s_message_801EF62C, s_message_801EF5FC,
    s_message_801EF5B0, s_message_801EF55C, s_message_801EF53C, s_message_801EF50C,
    s_message_801EF4E8, s_message_801EF4A0, s_message_801EF450, s_message_801EF430,
    s_message_801EF3EC, s_message_801EF3B0, s_message_801EF380, s_message_801EFF0C,
    s_message_801EFEE4, s_message_801EF360, s_message_801EF334, s_message_801EF310,
    s_message_801EF2E8, s_message_801EF2A0, s_message_801EF220, s_message_801EF1E4,
    s_message_801EF1C4, s_message_801EF19C, s_message_801EF174, s_message_801EF154,
    s_message_801EF140, s_message_801EF128, s_message_801EF110, s_message_801EF0F4,
    s_message_801EF0E0, s_message_801EF0C8, s_message_801EF0AC, s_message_801EF094,
    s_message_801EF07C, s_message_801EF064, s_message_801EF058, s_message_801EF048,
    s_message_801EF03C, s_message_801EF018, s_message_801EF008, s_message_801EF064,
    s_message_801EEFF4, s_message_801EEFDC, s_message_801EEFAC, s_message_801EEF90,
    s_message_801EEF74, s_message_801EEF40, s_message_801EEF28, s_message_801EEF14,
    s_message_801EEEFC, s_message_801EEEE8, s_message_801EEECC, s_message_801EEE80,
    s_message_801EEE54, s_message_801EEE10, s_message_801EEDC8, s_message_801EED7C,
    s_message_801EED50, s_message_801EED00, s_message_801EECBC, s_message_801EEC80,
    s_message_801EEC58, s_message_801EEC1C, s_message_801EEBE8, s_message_801EEBA4,
    s_message_801EEC1C,
};

static signed char *D_801ED494[4] = {
    (signed char *)D_801ED270, (signed char *)D_801ED278,
    (signed char *)D_801ED288, (signed char *)D_801ED28C,
};

/*
 * Each triple holds a message id followed by two indices into D_801ED494.
 * Only 0x1C uses the first label pair. The search has no end marker.
 */
static s32 D_801ED4A4[] = {
    0x1C, 0, 1,
    0x1D, 2, 3,
    0x1E, 2, 3,
    0x23, 2, 3,
    0x2F, 2, 3,
    0x35, 2, 3,
    0x55, 2, 3,
    0x56, 2, 3,
    0x65, 2, 3,
    0x73, 2, 3,
    0x7C, 2, 3,
    0x7D, 2, 3,
    0x80, 2, 3,
};

Dialog134 D_801ED540 = { -1 };
static u8 D_801ED5A4 = 240;
static u32 s_padding_801ED5A8[2] = { 0 };
s32 D_801ED5B0 = 0;
s32 D_801ED5B4 = 0;
u8 *D_801ED5B8 = 0;
u8 *D_801ED5BC = 0;

struct SquadScreenState *D_801ED5C0 = 0;
int D_801ED5C4 = -1;
int D_801ED5C8 = -1;
static u32 s_padding_801ED5CC = 0;

/* === Panel creation and input === */
/*
 * Show message id with substitutions a, b and c. The d byte selects an
 * extra drawing path and x2 overrides the top unless it is -1. Return 2
 * on opening or while waiting. Once field26 is zero, close and return 1
 * for D_801F0CA0[0] or 3 for D_801F0CA0[1]. The first mask wins ties.
 */
s32 stage_map_update_message_dialog(s32 id, void *a, void *b, void *c, s32 d, s32 x2) {
    if (D_801ED540.id == -1) {
        D_801ED540.d = d;
        D_801ED540.id = id;
        D_801ED540.a = a;
        D_801ED540.b = b;
        D_801ED540.c = c;
        D_801F0B40 = 0;
        D_801ED540.x2 = x2;
        stage_map_layout_dialog(&D_801ED540);
        D_801ED540.win = func_00051eb0(4, 0, stage_map_draw_dialog_text, D_801ED540.x,
                                                  D_801ED540.y, D_801ED540.w,
                                                  D_801ED540.h, D_801ED540.x2,
                                                  D_801ED540.y2, D_801ED540.w2,
                                                  D_801ED540.h2);
        return 2;
    }
    if (D_801ED540.win->field26 == 0) {
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            func_0015DF10(6);
            func_00052284(D_801ED540.win);
            D_801ED540.id = -1;
            return (*D_800C4BDC & D_801F0CA0[0]) ? 1 : 3;
        }
    }
    return 2;
}

/*
 * Open the message and its options using the same text and placement
 * arguments. A nonzero sel starts on row 1. The return codes match the
 * message dialog. Only return 1 commits the row to D_8019EE40[0].
 * Return 3 leaves the previous result in place.
 */
s32 stage_map_update_choice_dialog(s32 id, void *a, void *b, void *c, s32 sel, s32 d, s32 x2) {
    s32 r[8];
    if (D_801ED540.id == -1) {
        s32 k;
        D_801ED540.d = d;
        D_801ED540.id = id;
        D_801ED540.a = a;
        D_801ED540.b = b;
        D_801ED540.c = c;
        /* The lookup returns the word offset of the id. The next two words index labels. */
        k = func_00135670(id);
        D_801ED540.opt0 = D_801ED494[D_801ED4A4[k + 1]];
        D_801ED540.opt1 = D_801ED494[D_801ED4A4[k + 2]];
        D_801F0B40 = 0;
        D_801ED540.sel = sel != 0;
        D_801ED540.x2 = x2;
        stage_map_layout_dialog(&D_801ED540);
        func_001354FC(&D_801ED540, r);
        D_801ED540.win = func_00051eb0(4, 0, stage_map_draw_dialog_text, D_801ED540.x,
                                                  D_801ED540.y, D_801ED540.w,
                                                  D_801ED540.h, D_801ED540.x2,
                                                  D_801ED540.y2, D_801ED540.w2,
                                                  D_801ED540.h2);
        D_801ED540.win2 = func_00051eb0(4, 0, stage_map_draw_dialog_choices, r[0], r[1], r[2], r[3], r[4],
                                                   r[5], r[6], r[7]);
        return 2;
    }
    /* Both panels must be ready. Closing takes precedence over navigation. */
    if (D_801ED540.win->field26 == 0 && D_801ED540.win2->field26 == 0) {
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            func_00052284(D_801ED540.win);
            func_00052284(D_801ED540.win2);
            D_801ED540.id = -1;
            if (*D_800C4BDC & D_801F0CA0[0]) {
                s32 se;
                if (D_801ED540.sel == 0) {
                    D_8019EE40[0] = 0;
                    se = 6;
                } else {
                    D_8019EE40[0] = 1;
                    se = 1;
                }
                func_0015DF10(se);
                return 1;
            }
            func_0015DF10(1);
            return 3;
        } else {
            /*
             * Navigation reads a separate input word. If both directions
             * are present, 0x800 takes priority and selects row zero.
             */
            u16 pad = *D_800C4C4C;
            if (pad & 0x800) {
                if (D_801ED540.sel != 0) {
                    D_801ED540.sel = 0;
                    func_0015DF10(2);
                }
            } else if (pad & 0x400) {
                if (D_801ED540.sel != 1) {
                    D_801ED540.sel = 1;
                    func_0015DF10(2);
                }
            }
        }
    }
    return 2;
}

/* === Text expansion and choice rendering === */
/*
 * Use the panel's alpha at index and its current Y, but place each line
 * relative to the final left edge. Expand the message one line at a time
 * using byte lengths recorded by stage_map_layout_dialog.
 */
void stage_map_draw_dialog_text(Panel *panel, s32 index) {
    Dialog134 *dialog = &D_801ED540;

    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 line;
        s32 length;
        s32 text_y;
        u8 *cursor;
        u8 *start;
        signed char *dst;
        signed char buffer[0x100];
        g_display_list_cursor->first = 0xE7000000;
        g_display_list_cursor->second = 0;
        g_display_list_cursor++;
        line = 0;
        func_000523b4(PANEL_ALPHA(panel, index));
        cursor = dialog->text;
        text_y = y + 4;
        for (start = cursor; line < dialog->lines; line++) {
            /* Copies append no terminator of their own. Leave space in this buffer. */
            bzero(buffer, 0x100);
            dst = buffer;
            length = 0;
            while (1) {
                if (func_00051450(*cursor)) {
                    s32 c = cursor[1] | (cursor[0] << 8);
                    /* 0x8197 ends the line. The next line starts after both bytes. */
                    if (c == 0x8197) {
                        bcopy(start, dst, length);
                        cursor += 2;
                        break;
                    }
                    /*
                     * Flush literal bytes before inserting a (0x8194),
                     * b (0x8190) or c (0x8193). Skip the token itself.
                     */
                    if (c == 0x8194) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->a, dst, dialog->lenA);
                        dst += dialog->lenA;
                        length = 0;
                        cursor++;
                    } else if (c == 0x8190) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->b, dst, dialog->lenB);
                        dst += dialog->lenB;
                        length = 0;
                        cursor++;
                    } else if (c == 0x8193) {
                        bcopy(start, dst, length);
                        start += length + 2;
                        dst += length;
                        bcopy(dialog->c, dst, dialog->lenC);
                        dst += dialog->lenC;
                        length = 0;
                        cursor++;
                    } else {
                        length += 2;
                        cursor++;
                    }
                } else if (*cursor == 0) {
                    bcopy(start, dst, length);
                    break;
                } else {
                    length++;
                }
                cursor++;
            }
            func_0004ef34(buffer, dialog->x2 + 4, text_y);
            text_y += 15;
            start = cursor;
        }
        /*
         * For nonzero d, extend the rectangle 12 pixels upward.
         * Values 1 and 2 choose different draws at the same offset.
         */
        if (dialog->d != 0) {
            stage_map_set_scissor(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1) - 12,
                       PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            g_display_list_cursor->first = 0xE3001001;
            g_display_list_cursor->second = 0x8000;
            g_display_list_cursor++;
            if (dialog->d == 1) {
                stage_map_draw_message_header_style_1(x + 6, y - 10);
            } else if (dialog->d == 2) {
                stage_map_draw_message_header_style_2(x + 6, y - 10);
            }
        }
    }
}

/* Draw both labels 15 pixels apart and move the marker beside the selected row. */
void stage_map_draw_dialog_choices(Panel *panel, s32 index) {
    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 text_x, text_y;
        signed char buffer[0x100];
        g_display_list_cursor->first = 0xE7000000;
        g_display_list_cursor->second = 0;
        g_display_list_cursor++;
        text_y = y + 1;
        func_000523b4(PANEL_ALPHA(panel, index));
        /*
         * These addresses correspond to opt0, opt1, len0 and len1
         * in the shared Dialog134. Copy exactly the measured bytes.
         */
        bzero(buffer, 0x100);
        bcopy(D_801ED540.opt0, buffer, D_801ED540.len0);
        text_x = x + 0x17;
        func_0004ef34(buffer, text_x, text_y);
        bzero(buffer, 0x100);
        text_y = y + 0x10;
        bcopy(D_801ED540.opt1, buffer, D_801ED540.len1);
        func_0004ef34(buffer, text_x, text_y);
        /*
         * D_801ED540.sel holds sel. The low nibble of D_801ED5A4 shifts
         * the marker horizontally and the high nibble selects direction.
         */
        panel_draw_selection_cursor(x + (D_801ED5A4 & 0xF) - 1, text_y + (D_801ED540.sel - 1) * 15 + 2);
        if (D_801ED5A4 & 0xF0) {
            D_801ED5A4++;
            if ((D_801ED5A4 & 0xF) >= 5) {
                D_801ED5A4 &= 0xF;
            }
        } else {
            D_801ED5A4--;
            if (!(D_801ED5A4 & 0xF)) {
                D_801ED5A4 |= 0xF0;
            }
        }
    }
}

/* === Measuring text and placing panels === */
/*
 * Return the substitution byte count and add its pixel width to *w.
 * A glyph measuring 11 consumes two bytes.
 */
static inline s32 TextLen134(u8 *s, s32 *w) {
    s32 n = 0;
    while (*s != 0) {
        s32 c = func_0004f2e4(*s, 0);
        if (c == 0xB) {
            s++;
            n += 2;
        } else {
            n++;
        }
        s++;
        *w += c;
    }
    return n;
}

/*
 * Measure the expanded message for d and write both panel rectangles.
 * The first is a small opening rectangle. The second stores left, top,
 * right and bottom in x2, y2, w2 and h2. Its width follows the longest
 * line and its height uses a 15 pixel line pitch.
 */
void stage_map_layout_dialog(Dialog134 *d) {
    s32 w0;
    s32 w1;
    s32 w2;
    s32 top;
    u8 *t;
    s32 alt;
    s32 max;
    s32 cur;
    s32 lines;
    s32 x;
    s32 y;
    s32 h;
    s32 right;
    s32 bottom;
    w2 = 0;
    w1 = 0;
    w0 = 0;
    /* Save the incoming vertical override before x2 becomes the left edge. */
    top = d->x2;
    /*
     * Only supplied arguments get fresh lengths. Match them to the
     * substitution codes present in this message.
     */
    if (d->a != 0) {
        d->lenA = TextLen134((u8 *)d->a, &w0);
    }
    if (d->b != 0) {
        d->lenB = TextLen134((u8 *)d->b, &w1);
    }
    if (d->c != 0) {
        d->lenC = TextLen134((u8 *)d->c, &w2);
    }
    t = (u8 *)D_801ED290[d->id];
    alt = 0;
    max = 0;
    cur = 0;
    lines = 1;
    while (*t != 0) {
        if (func_00051450(*t)) {
            u16 c = t[1] | (t[0] << 8);
            /*
             * Mirror the draw parser. A line break resets width but
             * leaves the current single byte measurement mode intact.
             */
            if (c == 0x8197) {
                lines++;
                if (max < cur) {
                    max = cur;
                }
                cur = 0;
            } else if (c == 0x8194) {
                cur += w0;
            } else if (c == 0x8190) {
                cur += w1;
            } else if (c == 0x8193) {
                cur += w2;
            } else {
                cur += 0xB;
            }
            t++;
        } else if (*t == 0xE) {
            /* 0x0E enables alternate widths until 0x0F resets them. */
            alt = 1;
        } else if (*t == 0xF) {
            alt = 0;
        } else {
            cur += func_0004f2e4(*t, alt);
        }
        t++;
    }
    if (max < cur) {
        max = cur;
    }
    d->unk04 = max;
    d->lines = lines;
    d->text = (u8 *)D_801ED290[d->id];
    /* Center within 320 by 240 before applying padding and the vertical shift. */
    x = (320 - max) / 2;
    h = lines * 15;
    y = (240 - h) / 2;
    right = 320 - x;
    bottom = 0xEE - y;
    /* Both update functions clear D_801F0B40 for this layout. */
    if (D_801F0B40 == 0) {
        d->y2 = y + 0x21;
        d->x2 = x - 4;
        d->w2 = right + 4;
        d->h2 = bottom + 0x25;
        d->x = 0x9C;
        d->w = 0xA4;
        d->y = d->y2;
        d->h = d->y + 4;
    } else {
        d->x2 = x - 4;
        d->w2 = right + 4;
        /* The alternate layout starts at the saved Y and ends at Y + h + 5. */
        d->y2 = D_801F0B48.y;
        d->h2 = d->y2 + h + 2;
        d->x = (d->x2 + d->w2) / 2 - 4;
        d->w = (d->x2 + d->w2) / 2 + 4;
        d->y = d->y2;
        d->h = d->y2 + 4;
    }
    d->h2 += 3;
    /* Move the top of both rectangles while preserving their heights. */
    if (top != -1) {
        s32 old = d->y2;
        d->y2 = top;
        d->h2 = top + (d->h2 - old);
        d->y = d->y2;
        d->h = d->y + 4;
    }
}

/* Return label bytes and accumulate pixel width, counting width 11 as two bytes. */
static inline s32 measure_option(u8 *text, s32 *width)
{
    s32 length = 0;
    while (*text) {
        s32 glyph_width = func_0004f2e4(*text, 0);
        if (glyph_width == 11) {
            ++text;
            length += 2;
        } else {
            ++length;
        }
        ++text;
        *width += glyph_width;
    }
    return length;
}

/* Reserve 16 pixels to the left of the wider of the two measured options. */
static inline s32 option_left(s32 right, s32 width, s32 second_width)
{
    if (width < second_width) width = second_width;
    return right - width - 16;
}

/*
 * Store the opening and final choice rectangles in eight consecutive
 * words below the message. The uninitialized width sums mean label
 * text alone does not determine the left edge in this C.
 */
static void func_001354FC(Dialog134 *dialog, s32 *rectangles)
{
    /* Retail accumulates into both stack words without clearing them. */
    s32 first_width, second_width;
    s32 left, right, bottom, center;
    dialog->len0 = measure_option((u8 *)dialog->opt0, &first_width);
    dialog->len1 = measure_option((u8 *)dialog->opt1, &second_width);
    right = dialog->w2;
    /* The 22 pixel inset here combines with the 16 in option_left. */
    left = option_left(right - 22, first_width, second_width);
    bottom = dialog->h2;
    center = (left + right) / 2;
    *rectangles++ = center - 2;
    *rectangles++ = bottom + 1;
    *rectangles++ = center + 2;
    *rectangles++ = bottom + 3;
    *rectangles++ = left;
    *rectangles++ = bottom + 1;
    *rectangles++ = right;
    *rectangles = bottom + 37;
}

/* Return the matching triple's word offset. Callers must supply a listed id. */
static s32 func_00135670(s32 a) {
    s32 *p = D_801ED4A4;
    s32 i = 0;
    while (*p != a) {
        p += 3;
        i += 3;
    }
    return i;
}
