/* Adapted from tu_000464d0. Both extension opcodes share the native frame. */
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/clock420.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/story_event.h"

typedef s32 (*EventReadFn)(s32, s32);
typedef void (*EventWriteFn)(s32, s32, s32);
typedef void (*EventIndexedWriteFn)(u16, s16, u16);

struct EventInstruction {
    s8 opcode;
    s8 operand;
};

/* The interpreter's eight opcode words follow the saved cursors in this frame. */
struct EventFrame {
    u16 savedCursor[32];
    u16 words[8];
    struct EventInstruction instruction;
};

extern u16 D_8018F1A0;
extern s32 D_80197B14;
extern u8 D_801936AA, D_801936A8, D_80196AE9, D_80197B20[];
extern u32 g_player_goth;
extern TimeStamp D_80197810[];
extern u16 D_80197B04;
extern u8 g_world_map_selector;
extern EventReadFn g_event_readers[], g_event_secondary_readers[];
extern EventWriteFn g_event_writers[], g_event_secondary_writers[];
extern EventIndexedWriteFn g_event_indexed_writer;
extern s16 g_event_scene_masks[];
extern s32 g_event_result_masks[];
extern u8 g_event_group, g_event_step, g_request_pending;
extern u8 *g_event_buffer;
extern u16 g_scene_request;
extern u8 D_801939D7;
extern u8 g_event_node;
extern u8 g_event_replacement;
extern u16 g_map_scroll_x;
extern s16 g_map_scroll_y;
extern u8 D_80197B62;
extern u8 D_8022A999;
extern u16 D_80197B60;
extern u8 g_staged_scenario;
extern u8 D_801936A7;
extern u8 D_8023DF10;
extern u16 D_801936B0;
extern u8 D_801936AE;
extern u16 g_story_year;
extern u8 g_story_month;
extern u8 g_story_day;
extern u16 D_80196A72;
extern u8 D_80196A74;
extern u8 D_80196A75;
extern u16 g_campaign_year;
extern u8 g_campaign_month;
extern u8 g_campaign_day;
extern u16 g_event_word;
extern u8 g_chaos_frame;
extern Clock420 g_stage_clock;

void lc_campaign_action(u16 *words, u32 operation);
int lc_event_gate_lookup(const u8 *program, u16 *words, u32 selector);

void func_00023780(void *, u32);
s32 rand(void);
void *memmove_0002cc00(void *destination, const void *source, unsigned int count);
void func_8016FE78(s32, s32);
u8 func_0004890C(u8);
void army_remove_class_or_queue_roster_request(s32 mode, s32 kind, s32 value, u8 extra);
void character_promote_matching_class(u8, u8, u8);
void legion_init_first_event_record(void);
void calendar_shift_days_with_story_events(s16);
s32 story_event_read_scene_trailer_code(s32);
void func_000493d4(u16 *, u16 *, u8);
void cutscene_panel_set_line_visibility(s32 unused, s32 index, u8 set);
void cutscene_panel_set_subject_text_variant(u8, u8);
void cutscene_panel_set_grid_scene_id(u8);
/* === Story instruction execution === */

/*
 * Execute from program at the current instruction cursor. Return 0 to finish a step,
 * 1 for a request or 2 to reselect the script in the group runner. These returns
 * bypass the ordinary cursor advance.
 *
 * The comments below use w0 through w7 for frame.words. A combined operand uses the
 * instruction operand as its high byte and the low byte of the indicated word.
 * Relative offsets count instructions from the next instruction.
 */
s32 story_event_run_program(const struct EventInstruction *program)
{
    struct EventFrame frame;
    volatile u16 *programCursor;
    volatile u8 *requestPending;
    u16 *sceneRequest;
    u32 emptyRecordId;
    EventReadFn readCallback;
    u16 requestCode;
    s16 sceneFlags;
    s32 readArgument;
    s32 readIndexOrSelector;
    s32 immediateWordIndex;
    s32 readSelectorKind;
    s32 writeSelectorKind;
    s32 arithmeticWordIndex;
    s32 arithmeticImmediate;
    s32 arithmeticSourceIndex;
    s32 writeWordIndex;
    s32 recordIndex;
    s32 sceneStatus;
    s32 requestOperand;
    s32 rangeIndex;
    s32 readWordIndex;
    u16 stackDepth;
    u16 *readObjectWord;
    u16 *writeObjectWord;
    u32 immediateOperation;
    u32 readSelector;
    s16 callbackSelector;
    u32 arithmeticOperation;
    u8 *nextEventByte;
    TimeStamp *recordSlot;

    /*
     * Only stack depth is initialized. Scripts must supply word values before use and
     * keep pushes and pops within the shared 32 halfwords.
     */
    stackDepth = 0;
    for (;;) {
        sceneRequest = &D_8018F1A0;
        programCursor = &D_80197B04;
        /*
         * Pending is context byte +2. The cursor at +4 is read as signed for this
         * fetch.
         */
        requestPending = &g_request_pending;
        emptyRecordId = 0xFF;
        frame.instruction = program[(s16)*programCursor];
        switch ((u8) frame.instruction.opcode) {
#ifdef LC_EVENT_GATES
        case 0x08: {
            int cursor = lc_event_gate_lookup((const u8 *)program, frame.words,
                                              (u8)frame.instruction.operand);
            if (cursor >= 0) *programCursor = (u16)cursor;
            break;
        }
#endif
#ifdef LC_NEW_CAMPAIGN
        case 0x09:
            lc_campaign_action(frame.words, (u8)frame.instruction.operand);
            break;
#endif
        /*
         * 0x03 saves the current cursor and takes the 0x02 jump. The combined
         * displacement uses w0. Both paths advance once before fetching again.
         */
        case 0x3:
            frame.savedCursor[stackDepth++] = *programCursor;
            /* fallthrough */
        case 0x2:
            *programCursor = (s16) ((u16)*programCursor + ((u8)frame.words[0] + ((u8)frame.instruction.operand << 8)));
            break;
        /* Popping a saved cursor resumes after the instruction that pushed it. */
        case 0x4:
            *programCursor = frame.savedCursor[--stackDepth];
            break;
        /* 0x05 and 0x06 push and pop a selected word on that same stack. */
        case 0x5:
            frame.savedCursor[stackDepth++] = frame.words[(u8)frame.instruction.operand & 7];
            break;
        case 0x6: {
            u8 operand = (u8)frame.instruction.operand;
            frame.words[operand & 7] = frame.savedCursor[--stackDepth];
            break;
        }
        /*
         * 0x10 requests scene w0 and marks it pending. The group row selects a signed
         * mask that seeds the result at context offset +0x14.
         */
        case 0x10: {
            u16 scene = frame.words[0];
            g_scene_request = 0x8002;
            *requestPending = 1;
            sceneRequest[0] = scene;
            sceneFlags = g_event_scene_masks[g_event_group];
            D_80197B14 = (s32) sceneFlags;
            /*
             * Only mask 0x10 sets scene bit 0x4000 here. Trailer codes 2 and 7
             * suppress result bit 0x800. Operand bit 0x80 adds result bit 0x400.
             */
            if (sceneFlags == 0x10) {
                sceneRequest[0] = scene | 0x4000;
                sceneStatus = story_event_read_scene_trailer_code(scene);
                if (sceneStatus != 2) {
                    if (sceneStatus != 7) {
                        D_80197B14 |= 0x800;
                    }
                }
                if ((u8)frame.instruction.operand & 0x80) {
                    s32 *flags = &D_80197B14;
                    *flags |= 0x400;
                }
            }
            {
                s32 *flags = &D_80197B14;
                /*
                 * All groups add one of four result masks selected by operand bits 0
                 * and 1.
                 */
                *flags |= g_event_result_masks[(u8)frame.instruction.operand & 3];
            }
            /* Operand bit 0x40 clears the scene bit last, even if just set above. */
            if ((u8)frame.instruction.operand & 0x40) {
                sceneRequest[0] = (u16) (sceneRequest[0] & 0xBFFF);
            }
            return 1;
        }
        /*
         * 0x11 compares the full combined operand to 1. On equality, set step to 0xFF
         * so the next byte increment wraps to step zero. Direct 0x2F skips that
         * store.
         */
        case 0x11:
            requestOperand = (u8)frame.words[0] + ((u8)frame.instruction.operand << 8);
            if (requestOperand == 1) {
                g_event_step = emptyRecordId;
            case 0x2F:
                return 0;
            }
            /*
             * Otherwise map only the low byte and return without marking a request
             * pending.
             */
            sceneRequest[0] = 0U;
            g_scene_request = story_event_map_scene_request(requestOperand & 0xFF);
            D_80197B14 = 0;
            return 1;
        /*
         * 0x12 clears event flags from the low byte of w0 up to but excluding its
         * high byte. Store the new selector and return without stepping the cursor.
         */
        case 0x12: {
            u16 range = frame.words[0];
            rangeIndex = range & 0xFF;
            while (rangeIndex < (s32)(range >> 8)) {
                func_8016FE78(rangeIndex, 0);
                range = frame.words[0];
                rangeIndex++;
            }
            D_801936A8 = (u8)frame.instruction.operand;
            return 2;
        }
        /*
         * 0x13 maps the operand directly. Even the fallback code 0xFFFE passes the
         * pending test.
         */
        case 0x13:
            requestCode = story_event_map_scene_request((u8)frame.instruction.operand);
            g_scene_request = requestCode;
            if (requestCode & 0xFFFF) {
                *requestPending = 1;
                D_80197B14 = 0;
                return 1;
            }
            break;
        /*
         * 0x15 inserts a dated event. Search all 121 IDs for a duplicate before
         * looking for the insertion position. ID 0xFF is also the free slot marker.
         */
        case 0x15: {
            s16 index = 0;
            u8 id = (u8)frame.instruction.operand;
            u8 found;
            s32 value;

    scan_records:
            found = D_80197810[index].unk00[0];
            if (found == id) {
                goto after_scan;
            }
            index++;
            if (index < 121) {
                goto scan_records;
            }
    after_scan:
            if (index < 121) {
                goto next_instruction;
            }

            index = 0;
            /*
             * Compare 600 * w0 + 40 * w1 + w2 before narrowing month and day for
             * storage. These are ordering weights, independent of actual month
             * lengths.
             */
            value = frame.words[2] + frame.words[1] * 40 + frame.words[0] * 600;
            do {
                recordIndex = index;
                recordSlot = &D_80197810[recordIndex];
                if (recordSlot->unk00[0] == emptyRecordId) {
                    goto insert_record;
                }
                /*
                 * Equal keys stay ahead of the new row. A full table with no larger
                 * key is unchanged.
                 */
                if (value < recordSlot->lo + recordSlot->mid * 40 + recordSlot->hi * 600) {
                    goto shift_records;
                }
                index++;
            } while (index < 121);
            break;
        }
        /*
         * 0x16 removes a class or queues a roster request. For exact operands 5
         * through 8, let j = operand minus 5. The request index is 0x1AE + j + 4 *
         * func_0004890C(j).
         */
        case 0x16: {
            u8 operand = (u8)frame.instruction.operand;
            u32 argument = operand & 0xFF;
            if (argument >= 5 && argument <= 8) {
                u8 index = argument - 5;
                army_remove_class_or_queue_roster_request(0, 0, 0x1AE + index + 4 * func_0004890C(index), 1);
            } else {
                /*
                 * Bit 7 selects removal, bit 6 supplies the option, and bits 0
                 * through 5 supply kind. w0 carries the class or request value.
                 */
                army_remove_class_or_queue_roster_request(argument >> 7, operand & 0x3F, frame.words[0], (argument >> 6) & 1);
            }
            break;
        }
        case 0x17:
            /*
             * Interpret the combined w0 operand as signed days. Even zero runs the
             * daily entry once.
             */
            calendar_shift_days_with_story_events((s16) ((u8)frame.words[0] + ((u8)frame.instruction.operand << 8)));
            break;
        case 0x18:
            D_801939D7 = (u8)frame.instruction.operand;
            break;
        case 0x19:
            /* Save a node number and its replacement byte for 0x29. */
            g_event_node = (u8)frame.instruction.operand;
            g_event_replacement = (u8)frame.words[0];
            break;
        case 0x1A:
            /* Map coordinates use all of w0 for x and the unsigned operand for y. */
            g_map_scroll_x = frame.words[0];
            g_map_scroll_y = (s16) (u8)frame.instruction.operand;
            break;
        case 0x1B:
            /*
             * Append one byte at w7, then use the incremented index next time. The
             * 0x40 byte context buffer has no bounds check here.
             */
            g_event_buffer = D_80197B20;
            nextEventByte = D_80197B20 + frame.words[7];
            frame.words[7] += 1;
            *nextEventByte = (u8)frame.instruction.operand;
            break;
        case 0x1C:
        case 0x1D:
            /*
             * 0x1C sets and 0x1D clears a bit in D_8023E5FF. The helper ignores w0,
             * subtracts 1 from the combined w1 operand and uses the low byte as the
             * bit index.
             */
            cutscene_panel_set_line_visibility((u8)frame.words[0], (s16) ((u8)frame.words[1] + ((u8)frame.instruction.operand << 8)), (u8)frame.instruction.opcode == 0x1C);
            break;
        case 0x1E:
            /*
             * Find the low byte of w0 in D_8023DF18 before its 0xFF terminator. Store
             * the operand at the first matching index in D_8023E5D0.
             */
            cutscene_panel_set_subject_text_variant((u8)frame.words[0], (u8)frame.instruction.operand);
            break;
        case 0x1F:
            /* Store the operand byte at 0x8023DF0C. */
            cutscene_panel_set_grid_scene_id((u8)frame.instruction.operand);
            break;
        case 0x20:
            legion_init_first_event_record();
            break;
        case 0x21:
            if ((D_80196AE9 = (u8)frame.instruction.operand) == 0) {
                /* A zero operand also clears all ten 11 byte LegionRecord rows. */
                func_00023780(g_legion_records, 0x6E);
            }
            break;
        case 0x22:
            /*
             * Match the operand against primary classes. w0 packs the new primary
             * above the new secondary.
             */
            character_promote_matching_class((u8)frame.instruction.operand, frame.words[0] & 0xFF, frame.words[0] >> 8);
            break;
        case 0x28:
            /* Use the low byte of w5 to look up group and offset in w6 and w7. */
            func_000493d4(&frame.words[6], &frame.words[7], (u8)frame.words[5]);
            break;
        case 0x29: {
            u8 *target = &D_801936AA;
            /*
             * Compare the low six selector bits with the node from 0x19. A match
             * substitutes its replacement byte. World map script selection uses seven
             * bits.
             */
            u32 masked = g_world_map_selector & 0x3F;
            u8 value = masked;
            if (g_event_node == masked) {
                value = g_event_replacement;
                *target = value;
            } else {
                *target = value;
            }
            break;
        }
        case 0x2D:
            /*
             * Branch on an unsigned goth balance below w0. This instruction spends
             * nothing.
             */
            if (g_player_goth < frame.words[0]) {
                goto apply_relative_offset;
            }
            break;
        case 0x2E: {
            u32 *value = &g_player_goth;
            /*
             * Subtract a signed amount from the unsigned balance, with no clamp.
             * 0xFFFF adds one. Subtracting one at zero wraps to 0xFFFFFFFF.
             */
            s16 decrement = ((u8)frame.instruction.operand << 8) + (u8)frame.words[0];
            *value -= decrement;
            break;
        }
        /*
         * 0x60 through 0x67 read into the word selected by the low three opcode bits.
         * The operand selects a source.
         */
        case 0x60:
        case 0x61:
        case 0x62:
        case 0x63:
        case 0x64:
        case 0x65:
        case 0x66:
        case 0x67: {
            u16 *words;
            u8 opcode = frame.instruction.opcode;
            u8 operand = (u8)frame.instruction.operand;
            readWordIndex = opcode & 7;
            readSelector = operand & 0xFF;
            /*
             * Special reads start at 0xE5. The 0xE4 case inside this switch is
             * unreachable. A read of 0xE4 uses the callback table below.
             */
            if (readSelector >= 0xE5U) {
                switch (readSelector) {
                case 0xE4:
                    frame.words[readWordIndex] = (u16) D_80197B62;
                    break;
                case 0xE5:
                    frame.words[readWordIndex] = (u16) D_8022A999;
                    break;
                case 0xE6:
                    frame.words[readWordIndex] = D_80197B60;
                    break;
                case 0xE7:
                    frame.words[readWordIndex] = (u16) g_staged_scenario;
                    break;
                case 0xE8:
                    frame.words[readWordIndex] = (u16) D_801936A8;
                    break;
                case 0xE9:
                    frame.words[readWordIndex] = (u16) D_801936A7;
                    break;
                case 0xEA:
                    /* Store only the low 16 bits of the random result. */
                    frame.words[readWordIndex] = rand();
                    break;
                case 0xEB:
                    frame.words[readWordIndex] = (u16) D_8023DF10;
                    break;
                case 0xEC:
                    frame.words[readWordIndex] = D_801936B0;
                    break;
                case 0xED:
                    frame.words[readWordIndex] = (u16) D_801936AE;
                    break;
                /*
                 * 0xEE through 0xF0 read the separate year, month and day initialized
                 * at 0x80193678.
                 */
                case 0xEE:
                    frame.words[readWordIndex] = g_story_year;
                    break;
                case 0xEF:
                    frame.words[readWordIndex] = (u16) g_story_month;
                    break;
                case 0xF0:
                    frame.words[readWordIndex] = (u16) g_story_day;
                    break;
                case 0xF1:
                    frame.words[readWordIndex] = D_80196A72;
                    break;
                case 0xF2:
                    frame.words[readWordIndex] = (u16) D_80196A74;
                    break;
                case 0xF3:
                    frame.words[readWordIndex] = (u16) D_80196A75;
                    break;
                /*
                 * 0xF4 through 0xF6 read the current campaign date. There is no 0xF7
                 * assignment.
                 */
                case 0xF4:
                    frame.words[readWordIndex] = g_campaign_year;
                    break;
                case 0xF5:
                    frame.words[readWordIndex] = (u16) g_campaign_month;
                    break;
                case 0xF6:
                    frame.words[readWordIndex] = (u16) g_campaign_day;
                    break;
                case 0xF8:
                    /*
                     * Unlike 0xFD, add one to the second battle side's squad index.
                     * The destination word can hold 256.
                     */
                    frame.words[readWordIndex] = (s16) (g_battle_clash_descriptor.side1.squad_index + 1);
                    break;
                case 0xF9:
                    frame.words[readWordIndex] = (u16) g_world_map_selector;
                    break;
                case 0xFA:
                    frame.words[readWordIndex] = g_event_word;
                    break;
                /*
                 * BattleClashDescriptor starts with flags and terrain. The next two
                 * selectors read squad indices for side 1 at +0x10 and side 0 at +4.
                 */
                case 0xFB:
                    frame.words[readWordIndex] = (u16) g_battle_clash_descriptor.flags;
                    break;
                case 0xFC:
                    frame.words[readWordIndex] = (u16) g_battle_clash_descriptor.terrain;
                    break;
                case 0xFD:
                    frame.words[readWordIndex] = (u16) g_battle_clash_descriptor.side1.squad_index;
                    break;
                case 0xFE:
                    frame.words[readWordIndex] = (u16) g_battle_clash_descriptor.side0.squad_index;
                    break;
                case 0xFF:
                    /* Read the current chaos frame byte. */
                    frame.words[readWordIndex] = (u16) g_chaos_frame;
                    break;
                default:
                    break;
                }
                break;
            }
            words = frame.words;
            /*
             * Operand bits 0 through 2 choose a word. The upper five bits select the
             * operation.
             */
            readObjectWord = &words[operand & 7];
            readSelectorKind = operand & 0xF8;
            switch (readSelectorKind) {
            case 0:
                /*
                 * Selectors 0 through 7 copy just the low byte, clearing the high
                 * byte.
                 */
                frame.words[readWordIndex] = (u16) (u8)*readObjectWord;
                goto next_instruction;
            case 8:
                /*
                 * Selectors 8 through 15 pass w7 first and the signed selected word
                 * second.
                 */
                readArgument = frame.words[7];
                readIndexOrSelector = (s16) *readObjectWord;
                readCallback = g_event_readers[1];
                goto invoke_read_callback;
            default:
                /*
                 * All remaining ordinary reads pass the signed word first and zero
                 * second.
                 */
                readArgument = (s16) *readObjectWord;
                readCallback = g_event_readers[(u8)frame.instruction.operand >> 3];
                readIndexOrSelector = 0;
                goto invoke_read_callback;
            }
        }
        /*
         * 0x68 through 0x6F load an unsigned byte into a full word. Pair with 0x88
         * through 0x8F to build a 16 bit constant.
         */
        case 0x68:
        case 0x69:
        case 0x6A:
        case 0x6B:
        case 0x6C:
        case 0x6D:
        case 0x6E:
        case 0x6F: {
            u16 result = (u8)frame.instruction.operand;
            frame.words[(u8)frame.instruction.opcode & 7] = result;
            break;
        }
        /*
         * 0x70 through 0x77 write the selected word. Unlike reads, special writes
         * include selector 0xE4.
         */
        case 0x70:
        case 0x71:
        case 0x72:
        case 0x73:
        case 0x74:
        case 0x75:
        case 0x76:
        case 0x77: {
            u32 selector;
            u16 *words;
            u8 opcode = frame.instruction.opcode;
            selector = (u8)frame.instruction.operand;
            writeWordIndex = opcode & 7;
            if ((u8)selector >= 0xE4U) {
                switch ((u8)selector) {
                case 0xE4:
                    D_80197B62 = (u8) frame.words[writeWordIndex];
                    break;
                case 0xE5:
                    D_8022A999 = (u8) frame.words[writeWordIndex];
                    break;
                case 0xE6:
                    D_80197B60 = (u16) frame.words[writeWordIndex];
                    break;
                case 0xE7:
                    g_staged_scenario = (u8) frame.words[writeWordIndex];
                    break;
                case 0xE8:
                    D_801936A8 = (u8) frame.words[writeWordIndex];
                    break;
                case 0xE9:
                    D_801936A7 = (u8) frame.words[writeWordIndex];
                    break;
                case 0xEB:
                    D_8023DF10 = (u8) frame.words[writeWordIndex];
                    break;
                case 0xEC:
                    D_801936B0 = (u16) frame.words[writeWordIndex];
                    break;
                case 0xED:
                    D_801936AE = (u8) frame.words[writeWordIndex];
                    break;
                case 0xEE:
                    /*
                     * The date at 0x80193678 is writable here. Writing the current
                     * date selectors below would loop forever.
                     */
                    g_story_year = (u16) frame.words[writeWordIndex];
                    break;
                case 0xEF:
                    g_story_month = (u8) frame.words[writeWordIndex];
                    break;
                case 0xF0:
                    g_story_day = (u8) frame.words[writeWordIndex];
                    break;
                case 0xF9:
                    g_world_map_selector = (u8) frame.words[writeWordIndex];
                    break;
                case 0xFA:
                    g_event_word = (u16) frame.words[writeWordIndex];
                    break;
                case 0xFB:
                    g_battle_clash_descriptor.flags = (u8) frame.words[writeWordIndex];
                    break;
                case 0xFD:
                    g_battle_clash_descriptor.side1.squad_index = (u8) frame.words[writeWordIndex];
                    break;
                case 0xFE:
                    g_battle_clash_descriptor.side0.squad_index = (u8) frame.words[writeWordIndex];
                    break;
                case 0xFF:
                    /*
                     * Store only the low byte of the word, bypassing the 0 through
                     * 100 clamp in chaos_frame_adjust.
                     */
                    g_chaos_frame = (u8) frame.words[writeWordIndex];
                    break;
                /*
                 * These selectors never return to the fetch loop. They include the
                 * random source, calendar fields and terrain byte.
                 */
                case 0xEA:
                case 0xF1:
                case 0xF2:
                case 0xF3:
                case 0xF4:
                case 0xF5:
                case 0xF6:
                case 0xF7:
                case 0xF8:
                case 0xFC:
                default:
                    for (;;) {
                    }
                }
                break;
            }
            words = frame.words;
            {
                u8 operand = frame.instruction.operand;
                writeObjectWord = &words[operand & 7];
                writeSelectorKind = operand & 0xF8;
            }
            /*
             * Selectors below 8 also stall. Selectors 8 through 15 pass w7 and a
             * signed index. Other callbacks receive the signed index, zero and the
             * value.
             */
            switch (writeSelectorKind) {
            case 0:
                for (;;) {
                }
            case 8:
                g_event_indexed_writer(frame.words[7], (s16) *writeObjectWord, frame.words[writeWordIndex]);
                goto next_instruction;
            default: {
                s32 argument = (s16)*writeObjectWord;
                u32 selector = (u8)frame.instruction.operand;
                u32 value = frame.words[writeWordIndex];
                EventWriteFn write = g_event_writers[selector >> 3];
                write(argument, 0, value);
                goto next_instruction;
            }
            }
        }
        /*
         * 0x78 through 0x7F use a second read table below 0xE5. Above that range only
         * 0xFD, 0xFE and 0xFF change the destination.
         */
        case 0x78:
        case 0x79:
        case 0x7A:
        case 0x7B:
        case 0x7C:
        case 0x7D:
        case 0x7E:
        case 0x7F:
            readWordIndex = (u8)frame.instruction.opcode & 7;
            readIndexOrSelector = (u8)frame.instruction.operand;
            callbackSelector = readIndexOrSelector & 0xFF;
            if (callbackSelector >= 0xE5U) {
                if (callbackSelector == 0xFE) {
                    goto read_byte_6A2E;
                }
                if ((s32)callbackSelector >= 0xFF) {
                    goto read_ff;
                }
                if (callbackSelector == 0xFD) {
                    goto read_word_6A2C;
                }
                goto next_instruction;
    read_ff:
                if (callbackSelector == emptyRecordId) {
                    goto read_byte_6A2F;
                }
                goto next_instruction;
    /*
     * The three clock selectors return stage hours, minutes and seconds in that
     * order.
     */
    read_word_6A2C:
                    frame.words[readWordIndex] = g_stage_clock.hours;
                    goto next_instruction;
    read_byte_6A2E:
                    frame.words[readWordIndex] = (u16) g_stage_clock.minutes;
                    goto next_instruction;
    read_byte_6A2F:
                    frame.words[readWordIndex] = g_stage_clock.seconds;
                    goto next_instruction;
            } else {
                readArgument = ((s16 *)frame.words)[readIndexOrSelector & 7];
                readCallback = g_event_secondary_readers[(u32)readIndexOrSelector >> 3];
                readIndexOrSelector = 0;
    invoke_read_callback:
                /*
                 * Both read tables converge here. Keep the low halfword of the
                 * callback result.
                 */
                frame.words[readWordIndex] = readCallback(readArgument, readIndexOrSelector);
            }
            break;
        /*
         * 0x80 through 0x87 use the second write table. Selectors at least 0xE5 do
         * nothing.
         */
        case 0x80:
        case 0x81:
        case 0x82:
        case 0x83:
        case 0x84:
        case 0x85:
        case 0x86:
        case 0x87: {
            u8 opcode = frame.instruction.opcode;
            u32 selector = (u8)frame.instruction.operand;
            s32 index = (u32)opcode & 7;
            s32 argument;
            s32 value;
            EventWriteFn writer;
            if (selector < 0xE5U) {
                argument = ((s16 *)frame.words)[selector & 7];
                value = frame.words[index];
                writer = g_event_secondary_writers[selector >> 3];
                writer(argument, 0, value);
            }
            break;
        }
        /* Replace the high byte of the selected word and retain its low byte. */
        case 0x88:
        case 0x89:
        case 0x8A:
        case 0x8B:
        case 0x8C:
        case 0x8D:
        case 0x8E:
        case 0x8F:
        {
            u8 index = (u8)frame.instruction.opcode & 7;
            frame.words[index] = (u8)frame.words[index] + ((u8)frame.instruction.operand << 8);
        }
            break;
        /*
         * 0x90 through 0x97 combine two words and store a 16 bit result. The
         * operand's upper five bits choose AND, OR, add, subtract, multiply, divide
         * or remainder in order from 0 to 6. Other codes leave the word alone.
         */
        case 0x90:
        case 0x91:
        case 0x92:
        case 0x93:
        case 0x94:
        case 0x95:
        case 0x96:
        case 0x97:
            arithmeticSourceIndex = (u8)frame.instruction.operand & 7;
            arithmeticWordIndex = (u8)frame.instruction.opcode & 7;
            arithmeticOperation = (u8)frame.instruction.operand >> 3;
            switch (arithmeticOperation) {
            case 0:
                frame.words[arithmeticWordIndex] &= frame.words[arithmeticSourceIndex];
                break;
            case 1:
                frame.words[arithmeticWordIndex] |= frame.words[arithmeticSourceIndex];
                break;
            case 2:
                frame.words[arithmeticWordIndex] += frame.words[arithmeticSourceIndex];
                break;
            case 3:
                frame.words[arithmeticWordIndex] -= frame.words[arithmeticSourceIndex];
                break;
            case 4:
                frame.words[arithmeticWordIndex] *= frame.words[arithmeticSourceIndex];
                break;
            case 5:
                frame.words[arithmeticWordIndex] /= frame.words[arithmeticSourceIndex];
                break;
            case 6:
                frame.words[arithmeticWordIndex] %= frame.words[arithmeticSourceIndex];
                break;
            }
            break;
        /*
         * 0x98 through 0x9F use the same operations with a five bit immediate. The
         * top three bits select the operation. Code 7 does nothing. Division and
         * remainder need an immediate other than zero.
         */
        case 0x98:
        case 0x99:
        case 0x9A:
        case 0x9B:
        case 0x9C:
        case 0x9D:
        case 0x9E:
        case 0x9F:
            arithmeticImmediate = (u8)frame.instruction.operand & 0x1F;
            immediateWordIndex = (u8)frame.instruction.opcode & 7;
            immediateOperation = (u8)frame.instruction.operand >> 5;
            switch (immediateOperation) {
            case 0:
                frame.words[immediateWordIndex] &= arithmeticImmediate;
                break;
            case 1:
                frame.words[immediateWordIndex] |= arithmeticImmediate;
                break;
            case 2:
                frame.words[immediateWordIndex] += arithmeticImmediate;
                break;
            case 3:
                frame.words[immediateWordIndex] -= arithmeticImmediate;
                break;
            case 4:
                frame.words[immediateWordIndex] *= arithmeticImmediate;
                break;
            case 5:
                frame.words[immediateWordIndex] /= arithmeticImmediate;
                break;
            case 6:
                frame.words[immediateWordIndex] %= arithmeticImmediate;
                break;
            }
            break;
        /*
         * Conditional branches use only w0 through w3. High nibbles A through F test
         * equality, inequality, greater, less, greater or equal, and less or equal.
         * Ordered tests treat both words as signed halfwords.
         */
        case 0xA1:
        case 0xA2:
        case 0xA3:
        case 0xA6:
        case 0xA7:
        case 0xAB:
            /*
             * For low nibbles 1, 2, 3, 6, 7 and B, bits 2 and 3 select the left word
             * and bits 0 and 1 select the right word.
             */
            if (frame.words[((u8)frame.instruction.opcode & 0xC) >> 2] == frame.words[(u8)frame.instruction.opcode & 3]) {
                goto apply_relative_offset;
            }
            break;
        case 0xAC:
        case 0xAD:
        case 0xAE:
        case 0xAF:
            /*
             * Low nibbles C through F compare the word selected by bits 0 and 1
             * against zero.
             */
            if (frame.words[(u8)frame.instruction.opcode & 3] == 0) {
                goto apply_relative_offset;
            }
            break;
        case 0xB1:
        case 0xB2:
        case 0xB3:
        case 0xB6:
        case 0xB7:
        case 0xBB:
            if (frame.words[((u8)frame.instruction.opcode & 0xC) >> 2] != frame.words[(u8)frame.instruction.opcode & 3]) {
                goto apply_relative_offset;
            }
            break;
        case 0xBC:
        case 0xBD:
        case 0xBE:
        case 0xBF:
            if (frame.words[(u8)frame.instruction.opcode & 3] != 0) {
                goto apply_relative_offset;
            }
            break;
        case 0xC1:
        case 0xC2:
        case 0xC3:
        case 0xC6:
        case 0xC7:
        case 0xCB: {
            u8 opcode = frame.instruction.opcode;
            s16 left = frame.words[(opcode >> 2) & 3];
            s16 right = frame.words[opcode & 3];
            if (right < left) {
                goto apply_relative_offset;
            }
            break;
        }
        case 0xCC:
        case 0xCD:
        case 0xCE:
        case 0xCF:
            if ((s16)frame.words[(u8)frame.instruction.opcode & 3] > 0) {
                goto apply_relative_offset;
            }
            break;
        case 0xD1:
        case 0xD2:
        case 0xD3:
        case 0xD6:
        case 0xD7:
        case 0xDB: {
            u8 opcode = frame.instruction.opcode;
            s16 left = frame.words[(opcode >> 2) & 3];
            s16 right = frame.words[opcode & 3];
            if (left < right) {
                goto apply_relative_offset;
            }
            break;
        }
        case 0xDC:
        case 0xDD:
        case 0xDE:
        case 0xDF:
            if ((s16)frame.words[(u8)frame.instruction.opcode & 3] < 0) {
                goto apply_relative_offset;
            }
            break;
        case 0xE1:
        case 0xE2:
        case 0xE3:
        case 0xE6:
        case 0xE7:
        case 0xEB: {
            u8 opcode = frame.instruction.opcode;
            s16 left = frame.words[(opcode >> 2) & 3];
            s16 right = frame.words[opcode & 3];
            if (left >= right) {
                goto apply_relative_offset;
            }
            break;
        }
        case 0xEC:
        case 0xED:
        case 0xEE:
        case 0xEF:
            if ((s16)frame.words[(u8)frame.instruction.opcode & 3] >= 0) {
                goto apply_relative_offset;
            }
            break;
        case 0xF1:
        case 0xF2:
        case 0xF3:
        case 0xF6:
        case 0xF7:
        case 0xFB: {
            u8 opcode = frame.instruction.opcode;
            s16 left = frame.words[(opcode >> 2) & 3];
            s16 right = frame.words[opcode & 3];
            if (right >= left) {
                goto apply_relative_offset;
            }
            break;
        }
    shift_records:
            /*
             * 0x15 moves rows through index 119 forward by one. In a full table this
             * discards the former last row.
             */
            memmove_0002cc00(recordSlot + 1, recordSlot, (0x78 - recordIndex) * sizeof(*recordSlot));
    insert_record:
            /* Leave the second byte untouched. Only the year keeps all 16 input bits. */
            recordSlot->unk00[0] = (u8)frame.instruction.operand;
            recordSlot->hi = frame.words[0];
            recordSlot->mid = (u8)frame.words[1];
            recordSlot->lo = (u8)frame.words[2];
            break;
        case 0xFC:
        case 0xFD:
        case 0xFE:
        case 0xFF:
            if ((s16)frame.words[(u8)frame.instruction.opcode & 3] <= 0) {
                goto apply_relative_offset;
            }
            break;
        case 0x01:
    apply_relative_offset:
            /*
             * 0x01 and all taken short branches add a signed byte before the common
             * increment. An offset of -1 therefore repeats the current instruction.
             */
            *programCursor = (u16)(*programCursor + (s8)frame.instruction.operand);
        default:
            break;
        }
    next_instruction:
        /*
         * A normal step or an unhandled opcode advances by one instruction, wrapping
         * at 16 bits.
         */
        *programCursor = (u16)(*programCursor + 1);
    }
}
