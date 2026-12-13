/*
 * Cutscene panel text, title filters and dated event lists.
 * PanelSlot keeps the source strings (field08), row pointers (field04) and, for title
 * lists, original row numbers (field10). PanelContent holds the display copy and 48 row
 * pointers. The first 0x500 bytes are text, so several formatters accept its base address
 * as a string buffer.
 *
 * When editing archive 0x018855FE, pair title entries 3 and 6 with detail entries 4 and 7
 * respectively. Dated events use the same ID for a title in entry 1 and a paragraph in
 * entry 5. Keep the double CRLF delimiters and leave room for substitutions, line breaks
 * and terminators. The paragraph scans assume the requested section exists.
 *
 * List positions in g_cutscene_panel_params count different things. field1A selects a
 * month group or a filtered title, field1C counts event lines including headings, and
 * field67 preserves the source row for a filtered title.
 */

#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/types.h"
#include "game/boot_memory_copy.h"
#include "game/clock420.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/cutscene_panels.h"
#include "game/ovl02_dialogue.h"
#include "game/ovl14_names.h"
#include "game/resource_arena.h"

extern Clock420 D_80196A28;
extern u8 D_80196A2A;
extern u8 D_80196A2B;

/* Play time uses a string per digit and a shared separator after hours and minutes. */
static signed char *D_8023E0B0[10] = {
    (signed char *)0x8023E300, (signed char *)0x8023E2FC, (signed char *)0x8023E2F8,
    (signed char *)0x8023E2F4, (signed char *)0x8023E2F0, (signed char *)0x8023E2EC,
    (signed char *)0x8023E2E8, (signed char *)0x8023E2E4, (signed char *)0x8023E2E0,
    (signed char *)0x8023E2DC,
};
static signed char *D_8023E0D8 = (signed char *)0x8023E2D8;

extern s8 *D_8023E060[];

/* The group list includes the month number. Event rows align their titles at {X40}. */
static const char D_8023E304[28] = "   {C2}%s{X81}%2d{C0} %4d";
static const char D_8023E320[24] = "   {C2}%s{X81}%2d{C0}";
static const char D_8023E338[8] = "%s %4d.";
static const char D_8023E340[20] = "{C2}%s {X54}%4d{C0}";
static const char D_8023E354[12] = "{C2}%s{C0}";
static const char D_8023E360[16] = "   %2d{X40}%s";
static const char D_8023E370[8] = "{X40}%s";
static const char D_8023E378[20] = " %s %4d    %s %2d";
static const char D_8023E38C[8] = "{X%d}";
static const char D_8023E394[8] = "\"%s\"";

extern signed char D_8023E0A0[];
extern u8 D_8023E0DC[];
extern s8 D_8023E040[];
extern s8 D_80196A58[];

extern void *cutscene_load_archive_entry(s32 id, s32 mode);
extern void bzero(void *dst, s32 bytes);
extern void *resource_free(void *ptr);
extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 func_8007A7E0(const u8 *source);
extern void *resource_alloc(u32 bytes);
extern u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern s32 cutscene_panel_test_line_visibility(s16 index);
void *func_00001330(unsigned int size);
extern s32 sprintf(char *destination, const char *format, ...);
extern int strlen(const signed char *text);
int func_000238B0(char *, const char *, ...);
extern u16 func_0004f3c8(s8 *text);
extern void *cutscene_find_character_by_class(s32 class_id);
extern s16 cutscene_panel_calculate_subject_age(s16 id);
u16 D_801794C8(signed char *s);
void *func_000016C4(void *ptr);
u8 *D_80227A18(s32 id, s32 n);
s32 cutscene_panel_get_subject_paragraph(s32 id);
extern u8 *cutscene_panel_get_subject_name(s16);
extern unsigned char *func_8009C550(unsigned char *destination, const unsigned char *source);
extern u8 *func_8009C620(u8 *, const u8 *);

static s32 func_002962D8(s32 columns, signed char *text, signed char *end);

/* === Archive sections and title lists === */

/*
 * Copy a one based paragraph from archive entry mode to dst. Only the low byte of
 * paragraph participates. The caller supplies space for the text and two trailing zeros.
 */
void cutscene_panel_copy_archive_paragraph(u8 *dst, u16 paragraph, u8 mode)
{
    s16 wanted;
    u8 *message;
    s32 start;
    s32 count;
    s32 offset;

    wanted = paragraph & 255;
    message = cutscene_load_archive_entry(0x018855FE, mode);
    count = 0;
    start = 0;
    /* The scan bound is independent of the entry length. A blank line ends each paragraph. */
    for (offset = 0; offset < 0x0FFFFFFF; offset++) {
        if (message[offset] == '\r' && message[offset + 1] == '\n' &&
            message[offset + 2] == '\r' && message[offset + 3] == '\n') {
            count++;
            if ((u16)wanted == count) {
                s32 length = offset - start;
                bzero(dst, length + 2);
                memcpy_aligned(dst, message + start, length);
                break;
            }
            start = offset + 4;
        }
    }
    resource_free(message);
}

/*
 * Load and split a compressed title entry. Return the backing text and write the number of
 * retained rows to count. Each compact row in slot->field04 has a source row number at the
 * same index in slot->field10 for the detail lookup.
 */
void *cutscene_panel_load_filtered_titles(s32 entry, u16 *count, PanelSlot *slot)
{
    u8 row_indices[256];
    u32 *archive = resource_alloc_tree_scan(resource_read_header_size(0x018855FE));
    s32 offset;
    s32 length;
    u8 *compressed;
    u8 *text;
    s16 rows = 1;
    s16 line = 1;

    /* The directory word selects a compressed resource with its own size header. */
    resource_dma_read(archive, 0x018855FE);
    offset = archive[entry];
    length = resource_read_header_size(offset);
    resource_free(archive);
    compressed = resource_alloc_tree_scan(length);
    resource_dma_read(compressed, offset);
    length = func_8007A7E0(compressed);
    text = resource_alloc(length);
    boot_lzss_decompress(text, compressed);
    resource_free(compressed);
    slot->field04 = resource_alloc(0x1F40);
    /* Physical row zero is always present. The first visibility bit controls row one. */
    ((u8 **)slot->field04)[0] = text;
    row_indices[0] = 0;
    for (offset = 0; offset < length; offset++) {
        u8 *cursor = text + offset;
        if (cursor[0] == 13 && cursor[1] == 10 && cursor[2] == 13 && cursor[3] == 10) {
            cursor[0] = 0;
            /* The terminal write needs one spare byte in row_indices. */
            row_indices[rows] = line;
            break;
        }
        if (cursor[0] == 13 && cursor[1] == 10) {
            cursor[0] = 0;
            /* Entry 1 retains all titles, even when this bit is clear. */
            if ((u8)cutscene_panel_test_line_visibility(line - 1) == 0 && entry != 1) {
                ((u8 **)slot->field04)[rows] = 0;
            } else {
                ((u8 **)slot->field04)[rows] = text + (offset + 2);
                row_indices[rows] = line;
                rows++;
            }
            /* Hidden lines advance only the physical index. */
            line++;
        }
    }
    *count = rows;
    slot->field10 = resource_alloc(rows + 2);
    memcpy_aligned(slot->field10, row_indices, rows);
    return text;
}

/*
 * Copy the window starting at compact row first. The full 0x500 byte source span and all
 * visible pointers are read before the draw callback checks the total.
 */
void cutscene_panel_copy_list_window(PanelContent *content, u16 first, PanelSlot *slot)
{
    u8 *source = ((u8 **)slot->field04)[first];
    s16 visible = content->field5F4;
    s32 row;
    bzero(content->text, sizeof(content->text));
    memcpy_aligned(content->text, source, sizeof(content->text));
    for (row = 0; row < visible; row++) {
        /* Rebase by byte distance so skipped titles can still occupy space between rows. */
        content->rows[row] = content->text + (((u8 **)slot->field04)[first + row] - ((u8 **)slot->field04)[first]);
    }
}

/*
 * Copy a zero based detail paragraph from entry into a new 0x500 byte buffer. Return the
 * buffer, store explicit line pointers in slot->field04 and write their count to *count.
 */
void *cutscene_panel_load_paragraph_rows(s32 entry, s32 paragraph, u16 *count, PanelSlot *slot)
{
    s16 line_count;
    s32 start;
    s32 section;
    u8 *message = cutscene_load_archive_entry(0x018855FE, entry);
    u8 *text;
    s32 offset;

    line_count = 1;
    start = 0;
    section = 0;
    slot->field04 = resource_alloc(0x1F40);
    text = resource_alloc(0x500);
    bzero(text, 0x500);
    ((u8 **)slot->field04)[0] = text;
    for (offset = 0; offset < 0x0FFFFFFF; offset++) {
        if (message[offset] == '\r' && message[offset + 1] == '\n' &&
            message[offset + 2] == '\r' && message[offset + 3] == '\n') {
            /* Section zero starts at byte zero. Skip all four bytes of each separator. */
            section++;
            if (paragraph == section) {
                start = offset + 4;
            } else if (paragraph + 1 == section) {
                memcpy_aligned(text, message + start, offset - start);
                break;
            }
            offset += 3;
        } else if (message[offset] == '\r' && message[offset + 1] == '\n') {
            if (paragraph == section) {
                /*
                 * Replace CRLF in place with the two byte break token. The next row starts
                 * at offset minus start plus two in the copy.
                 */
                message[offset] = 0x81;
                message[offset + 1] = 0x97;
                ((u8 **)slot->field04)[line_count] = text + ((long long)offset - (long long)(start - 2));
                line_count++;
            }
            offset++;
        }
    }
    *count = line_count;
    resource_free(message);
    return text;
}

/* === Play time === */

/*
 * Format hours, minutes and seconds into text with two digits each. At 100 hours the
 * display saturates at 99:59:59. Raising that limit also requires checking
 * calendar_read_play_time and the two digit layout.
 */
void cutscene_panel_format_play_time(void *text)
{
    s32 hours;
    s32 minutes;
    s32 seconds;
    if (D_80196A28.hours >= 100) {
        hours = 99;
        minutes = 59;
        seconds = 59;
    } else {
        hours = D_80196A28.hours;
        minutes = D_80196A2A;
        seconds = D_80196A2B;
    }
    *(u8 *)text = 0;
    /* Quotient and remainder index the tens and units strings, including leading zeros. */
    func_0002C950(text, (const unsigned char *)D_8023E0B0[hours / 10]);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0B0[hours % 10]);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0D8);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0B0[minutes / 10]);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0B0[minutes % 10]);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0D8);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0B0[seconds / 10]);
    strcat_0002ca20(text, (const unsigned char *)D_8023E0B0[seconds % 10]);
}

/* Return the initial play time buffer for preset 13. Its draw callback refreshes the text. */
void *cutscene_panel_alloc_play_time_text(void)
{
    void *text = func_00001330(0x500);
    bzero(text, 0x500);
    cutscene_panel_format_play_time(text);
    return text;
}

/* === Month groups and year labels === */

/*
 * Return the first logical timestamp index for zero based group section. A miss returns
 * the group count, so preset 6 requests 0x79 to count groups across at most 121 records.
 */
s16 cutscene_panel_event_group_start_or_count(s32 section)
{
    s32 group = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;
    for (index = 0; index < 121; index++) {
        /* The accessor includes any inserted record. A null ends the list. */
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            break;
        }
        /* A change of year or month starts one group even when both change together. */
        if (hi != stamp->hi) {
            hi = stamp->hi;
            mid = stamp->mid;
            group++;
        } else if (mid != stamp->mid) {
            group++;
            mid = stamp->mid;
        }
        if (section == group - 1) {
            return index;
        }
    }
    return group;
}

/* Inline group lookup for the formatters, with the same count on a miss. */
static inline s16 group_start(s32 section)
{
    s32 group = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;

    for (index = 0; index < 121; index++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            break;
        }
        if (hi != stamp->hi) {
            hi = stamp->hi;
            mid = stamp->mid;
            group++;
        } else if (mid != stamp->mid) {
            group++;
            mid = stamp->mid;
        }
        if (section == group - 1) {
            return index;
        }
    }
    return group;
}

/*
 * Fill the five row month window from group section and return the number of labels
 * written. The slot and panel have separate text buffers with matching offsets.
 */
s16 cutscene_panel_format_event_groups(PanelContent *content, s32 section, PanelSlot *slot)
{
    s8 buffer[100];
    s32 last_hi = 0;
    s32 last_mid = 1;
    s32 offset = 0;
    u8 *text = slot->field08;
    s32 index;
    s32 first;
    s32 rows;
    s32 has_room;
    TimeStamp *stamp;

    bzero(text, 0x500);
    bzero(content->text, 0x500);
    first = group_start(section);
    /* Only the prior year carries into this window. The previous month starts at 1. */
    if (first > 0) {
        last_hi = cutscene_panel_get_event_timestamp(first - 1)->hi;
    }
    index = 0;
    rows = 0;
    do {
        bzero(buffer, sizeof(buffer));
        stamp = cutscene_panel_get_event_timestamp(first + index);
        if (!stamp) {
            break;
        }
        /* Only a year change adds the year to the month name and number. */
        if (last_hi != stamp->hi) {
            last_mid = stamp->mid;
            last_hi = stamp->hi;
            sprintf((char *)buffer, D_8023E304, D_8023E060[last_mid], last_mid, last_hi);
        } else if (last_mid != stamp->mid) {
            sprintf((char *)buffer, D_8023E320, D_8023E060[stamp->mid], stamp->mid);
            last_mid = stamp->mid;
        } else {
            /* Another event in the same group does not consume a label row. */
            has_room = rows < 5;
            goto next_stamp;
        }
        ((u8 **)slot->field04)[rows] = text + offset;
        content->rows[rows] = content->text + offset;
        strcpy_0002c950((unsigned char *)text + offset, (const unsigned char *)buffer);
        /* Leave two bytes after each label in the cleared buffers. */
        offset += strlen(buffer);
        offset += 2;
        rows++;
        /* The KMC barrier keeps the row limit check in the branch that appends text. */
        do {
            has_room = rows < 5;
        } while (0);
next_stamp:
        index++;
    } while (has_room);
    memcpy_aligned(content->text, text, offset);
    return rows;
}

/*
 * Return content with the first timestamp's year for group section in row zero. The group
 * must resolve to a live timestamp.
 */
PanelContent *cutscene_panel_format_group_year(PanelContent *content, s32 section)
{
    signed char buffer[0x64];
    TimeStamp *stamp;
    bzero(content->text, sizeof(content->text));
    stamp = cutscene_panel_get_event_timestamp(group_start(section));
    bzero(buffer, sizeof(buffer));
    func_000238B0((char *)buffer, D_8023E338, D_8023E0A0, stamp->hi);
    content->rows[0] = content->text;
    func_0002C950(content->text, (const unsigned char *)buffer);
    return content;
}

/* === Dated event line numbers === */

/*
 * Map a display line to a logical timestamp index. Each year or month change inserts a
 * heading before its first event. Both lines point to that event. A miss returns the line
 * count, which presets 16 and 23 request with 0xFFFFFF.
 */
s16 cutscene_panel_event_index_for_line(s32 line)
{
    s32 row = 0;
    u8 last_mid = 0;
    u16 last_hi = 0;
    s32 index;
    TimeStamp *stamp;
    for (index = 0; index < 121; index++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            break;
        }
        if (last_hi != stamp->hi) {
            last_mid = stamp->mid;
            if (line == row) {
                return index;
            }
            last_hi = stamp->hi;
            row++;
        } else if (last_mid != stamp->mid) {
            if (line == row) {
                return index;
            }
            row++;
            last_mid = stamp->mid;
        }
        /* This row is the event itself, even if the preceding test also counted a heading. */
        if (line == row) {
            return index;
        }
        row++;
    }
    return row;
}

/*
 * Return the first selectable line of zero based group section, or the total line count on
 * a miss. With one heading per group, event index i opening group g is on line i + g + 1.
 */
s32 cutscene_panel_first_event_line_in_group(s32 section)
{
    s32 group = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 rows = 0;
    s32 index;
    TimeStamp *stamp;
    for (index = 0; index < 121; index++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            break;
        }
        if (hi != stamp->hi) {
            hi = stamp->hi;
            mid = stamp->mid;
            group++;
            rows++;
        } else if (mid != stamp->mid) {
            group++;
            rows++;
            mid = stamp->mid;
        }
        /* The group's heading has been counted. Stop before counting its first event. */
        if (section + 1 == group) {
            break;
        }
        rows++;
    }
    /* The caller consumes the complete sign-extended result. */
    return (s16)rows;
}

/* Return 1 only for a heading line. List navigation uses this as an extra step to skip it. */
s32 cutscene_panel_is_event_heading(s32 line)
{
    s32 row = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;
    for (index = 0; index < 121; index++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            return 0;
        }
        if (hi != stamp->hi) {
            mid = stamp->mid;
            hi = stamp->hi;
            if (line == row) {
                return 1;
            }
            row++;
        } else if (mid != stamp->mid) {
            if (line == row) {
                return 1;
            }
            row++;
            mid = stamp->mid;
        }
        if (line == row) {
            return 0;
        }
        row++;
    }
    return 0;
}

/* Return 1 for the first event immediately below a heading, zero for all other lines. */
s32 cutscene_panel_is_first_event_line_in_group(s32 line)
{
    s32 row = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;
    for (index = 0; index < 121; index++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            return 0;
        }
        if (hi != stamp->hi) {
            mid = stamp->mid;
            hi = stamp->hi;
            if (line == row) {
                return 0;
            }
            row++;
            if (line == row) {
            last:
                return 1;
            }
        } else {
            if (mid != stamp->mid) {
                if (line == row) {
                    return 0;
                }
                row++;
                mid = stamp->mid;
                if (line == row) {
                    goto last;
                }
            }
            if (line == row) {
                return 0;
            }
        }
        row++;
    }
    return 0;
}

/* Resolve a heading or event to its timestamp index, returning the line count on a miss. */
static inline s16 first_stamp_for_line(s32 line)
{
    s32 row = 0;
    u8 last_mid = 0;
    u16 last_hi = 0;
    s32 index;
    TimeStamp *record;

    for (index = 0; index < 121; index++) {
        record = cutscene_panel_get_event_timestamp(index);
        if (record == 0) {
            break;
        }
        if (last_hi != record->hi) {
            last_mid = record->mid;
            last_hi = record->hi;
            if (line == row) {
                return index;
            }
            row++;
        } else if (last_mid != record->mid) {
            if (line == row) {
                return index;
            }
            row++;
            last_mid = record->mid;
        }
        if (line == row) {
            return index;
        }
        row++;
    }
    return row;
}

/*
 * Despite the name, this tests the line just after a heading. The formatter uses it to
 * omit the heading when the window starts on the first event.
 */
static inline s32 line_is_heading(s32 line)
{
    s32 row = 0;
    u8 mid = 0;
    u16 hi = 0;
    s32 index;
    TimeStamp *stamp;

    for (index = 0; index < 121; index++, row++) {
        stamp = cutscene_panel_get_event_timestamp(index);
        if (stamp == 0) {
            return 0;
        }
        if (hi != stamp->hi) {
            mid = stamp->mid;
            hi = stamp->hi;
            if (line == row) {
                break;
            }
            row++;
            if (line == row) {
                return 1;
            }
            continue;
        }
        if (mid != stamp->mid) {
            if (line == row) {
                break;
            }
            row++;
            if (line == row) {
                return 1;
            }
            mid = stamp->mid;
        }
        if (line == row) {
            return 0;
        }
    }
    return 0;
}

/* === Dated event windows and detail headers === */

/*
 * Build at most eight display rows starting at line and return the number written.
 * Headings use a row, and several events on one day can share a single printed day number.
 * Keep this limit in sync with kind 16 in cutscene_panel_init_list_content and list input.
 */
s16 cutscene_panel_format_event_lines(PanelContent *content, s32 line, PanelSlot *slot)
{
    s8 buffer[100];
    s32 last_hi = 0;
    s32 last_mid = 1;
    s32 last_lo = 0;
    s32 offset = 0;
    s32 first;
    s32 started;
    s32 index;
    s32 rows;
    TimeStamp *stamp;
    s8 *title;

    bzero(content->text, 0x500);
    first = first_stamp_for_line(line);
    /* Carry the preceding date across a scroll so a repeated day stays blank. */
    if (first > 0) {
        stamp = cutscene_panel_get_event_timestamp(first - 1);
        last_hi = stamp->hi;
        last_mid = stamp->mid;
        last_lo = stamp->lo;
    }
    index = 0;
    rows = 0;
    started = 0;
    do {
        bzero(buffer, sizeof(buffer));
        stamp = cutscene_panel_get_event_timestamp(first + index);
        if (!stamp) {
            break;
        }
        /* The ID in byte zero selects a title in entry 1. */
        title = ((s8 **)slot->field04)[stamp->unk00[0]];
        /* A year change prints month and year. A month change alone prints only the month. */
        if (last_hi != stamp->hi) {
            last_hi = stamp->hi;
            last_mid = stamp->mid;
            last_lo = 0;
            sprintf((char *)buffer, D_8023E340, D_8023E060[last_mid], last_hi);
            /* Both headings cancel the increment to revisit this event. */
            index--;
        } else if (last_mid != stamp->mid) {
            last_mid = stamp->mid;
            last_lo = 0;
            sprintf((char *)buffer, D_8023E354, D_8023E060[last_mid]);
            index--;
        } else if (last_lo != stamp->lo) {
            /* Print a changed day. Both heading paths reset last_lo to zero. */
            last_lo = stamp->lo;
            sprintf((char *)buffer, D_8023E360, last_lo, title);
        } else {
            sprintf((char *)buffer, D_8023E370, title);
        }
        /* Skip the heading if the window begins on the event just below it. */
        if ((rows == 0) & (started == 0)) {
            s32 heading = line_is_heading(line);
            if (heading != 1) {
                goto copy_record;
            }
            started = 1;
        } else {
copy_record:
            content->rows[rows] = content->text + offset;
            strcpy_0002c950((unsigned char *)content->text + offset, (const unsigned char *)buffer);
            /* Leave two cleared bytes after each string. */
            offset += strlen(buffer);
            offset += 2;
            rows++;
        }
        index++;
    } while (rows < 8);
    return rows;
}

/*
 * Return content with the year label, year, month name and day for a valid display line. A
 * heading resolves to its first event. The timestamp is dereferenced directly.
 */
PanelContent *cutscene_panel_format_event_date(PanelContent *content, s32 line)
{
    signed char buffer[0x64];
    TimeStamp *stamp;
    bzero(content->text, sizeof(content->text));
    stamp = cutscene_panel_get_event_timestamp(first_stamp_for_line(line));
    bzero(buffer, sizeof(buffer));
    func_000238B0((char *)buffer, D_8023E378, D_8023E0A0, stamp->hi, D_8023E060[stamp->mid], stamp->lo);
    content->rows[0] = content->text;
    func_0002C950(content->text, (const unsigned char *)buffer);
    return content;
}

/*
 * Format both preset 17 rows and return content. The date comes from line, while the
 * quoted title comes from the previous selection in g_cutscene_panel_params->field24.
 */
PanelContent *cutscene_panel_format_event_date_and_title(PanelContent *content, s32 line)
{
    s8 buffer[100];
    TimeStamp *stamp;
    s32 width;
    s32 offset;
    s32 selected;
    s32 row = 0;
    u8 last_mid = 0;
    u16 last_hi = 0;
    s32 index;
    TimeStamp *record;

    /* A heading and its first event both resolve to the same index. */
    for (index = 0; index < 121; index++) {
        record = cutscene_panel_get_event_timestamp(index);
        if (record == 0) {
            break;
        }
        if (last_hi != record->hi) {
            last_mid = record->mid;
            last_hi = record->hi;
            if (line == row) {
                goto matched;
            }
            row++;
        } else if (last_mid != record->mid) {
            if (line == row) {
                goto matched;
            }
            row++;
            last_mid = record->mid;
        }
        if (line == row) {
            selected = index;
            goto use_stamp;
        }
        row++;
    }
    /* Callers must supply a valid line. The fallback row count is used as an index here. */
    selected = row;
use_stamp:
    stamp = cutscene_panel_get_event_timestamp(selected);
    bzero(content->text, sizeof(content->text));
    bzero(buffer, sizeof(buffer));
    sprintf((char *)buffer, D_8023E378, D_8023E0A0, stamp->hi, D_8023E060[stamp->mid], stamp->lo);
    content->rows[0] = content->text;
    strcpy_0002c950((unsigned char *)content->text, (const unsigned char *)buffer);
    offset = strlen((s8 *)content->text) + 1;
    bzero(buffer, sizeof(buffer));
    /* Center the unquoted width in 242 units. Omit nonpositive X offsets. */
    width = func_0004f3c8((s8 *)g_cutscene_panel_params->field24);
    width = (242 - width) / 2;
    if (width > 0) {
        goto center_title;
    }
    goto append_title;

matched:
    selected = index;
    goto use_stamp;

center_title:
    sprintf((char *)buffer, D_8023E38C, width);
append_title:
    /* The quotation marks are added after measuring and positioning the title. */
    sprintf((char *)buffer + strlen(buffer), D_8023E394, g_cutscene_panel_params->field24);
    content->rows[1] = content->text + offset;
    strcpy_0002c950((unsigned char *)content->text + offset, (const unsigned char *)buffer);
    return content;
}

/* === Text substitution and wrapping === */

/*
 * Write a nonnegative value to out using the panel digit table, reversing the remainders
 * into display order. Zero yields an empty string. There is no sign handling.
 */
void cutscene_panel_write_decimal(s32 value, signed char *out)
{
    signed char reversed[20];
    u8 *digits = D_8023E0DC;
    s32 count;
    s32 digit;
    for (count = 0; count < 20; count++) {
        if (value == 0) {
            out[count] = 0;
            break;
        }
        digit = value % 10;
        value /= 10;
        reversed[count] = digits[digit];
    }
    for (value = 0; value < count; value++) {
        *out++ = reversed[count - value - 1];
    }
}

/*
 * PanelContent begins at data. row_offset counts bytes from rows[0] to the next free
 * pointer. Subtracting sizeof(u8 *) selects the current row.
 */
#define TEXT_LIMIT 0x500
#define ROWS_OFFSET ((s32)(u32)&((PanelContent *)0)->rows)
#define ROW_SLOT(bias) (*(u8 **)(data + row_offset + (ROWS_OFFSET + (bias))))
/* Explicit breaks consume two bytes and stop the scan once 48 rows have been registered. */
#define END_TEXT_LINE() { \
    *cursor = 0; \
    cursor += 2; \
    ROW_SLOT(0) = cursor; \
    row_offset += sizeof(u8 *); \
    row_count++; \
    offset += 2; \
    if (row_count >= 48) { \
        offset = TEXT_LIMIT; \
    } \
}
/*
 * Save the suffix beyond the token and reattach it after the replacement. The scan resumes
 * at the same address, so inserted text is processed too.
 */
#define INSERT_TEXT(text) { \
    memcpy_aligned(remaining, cursor + 2, TEXT_LIMIT - offset); \
    strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)(text)); \
    strcat_0002ca20(cursor, (const unsigned char *)remaining); \
}

/* Convert the age into buffer with the same digit table and empty result for zero. */
static inline void write_decimal(s32 value, s8 *buffer)
{
    s8 *out;
    u8 *digits;
    s32 number;
    s8 reversed[20];
    s32 count;
    s32 digit;

    out = buffer;
    digits = D_8023E0DC;
    number = value;
    for (count = 0; count < 20; count++) {
        if (number == 0) {
            out[count] = 0;
            break;
        }
        digit = number % 10;
        number /= 10;
        reversed[count] = digits[digit];
    }
    for (number = 0; number < count; number++) {
        out[number] = reversed[count - number - 1];
    }
}

/*
 * Expand two byte tokens in a PanelContent buffer and return its new row count. Mode 1
 * leaves room for the subject sprite on the first three lines. The age token uses id.
 * Insertions and automatic line breaks grow the text in place.
 */
u8 cutscene_panel_expand_and_wrap_text(u8 mode, u8 *data, s16 id)
{
    PanelContent *content = (PanelContent *)data;
    s8 remaining[TEXT_LIMIT];
    s8 digits[16];
    u8 *cursor = data;
    s8 *name;
    u8 *next;
    u8 line_action;
    s32 row_offset;
    s32 row_count;
    s32 offset;

    row_count = 1;
    row_offset = sizeof(u8 *);
    offset = 0;
    content->rows[0] = data;
    while (offset < TEXT_LIMIT) {
        /* Byte zero is the high byte. Two zero bytes stop the scan. */
        s32 code = cursor[1] | (cursor[0] << 8);
        switch (code) {
        case 0:
            offset = TEXT_LIMIT;
            break;
        /* The archive break marker and a literal CRLF both start a new row. */
        case 0x8197:
            END_TEXT_LINE();
            break;
        case 0x0D0A:
            END_TEXT_LINE();
            break;
        case 0x83C4:
            /* If all three classes miss, the cursor stays on this token. */
            name = cutscene_find_character_by_class(0x51);
            if (!name) {
                name = cutscene_find_character_by_class(0x52);
            }
            if (!name) {
                name = cutscene_find_character_by_class(0x53);
            }
            if (name) {
                INSERT_TEXT(name);
            }
            break;
        case 0x83C3:
            /* This token inserts the same string for every subject ID. */
            name = D_80196A58;
            if (name) {
                INSERT_TEXT(name);
            }
            break;
        case 0x814F: {
            s32 row;
            PanelParameters *params;

            /*
             * Pad to a multiple of seven using one empty string. There is no row limit
             * here. Counts from 43 through 47 round up to 49, past the 48 pointer array.
             */
            *cursor++ = 0;
            row = row_count;
            while (row_count % 7 != 0) {
                row_count++;
                content->rows[row] = cursor;
                row++;
                row_offset += sizeof(u8 *);
            }
            *cursor++ = 0;
            /*
             * Replace the last row even on a full page. field64 enables the extra last
             * page input for preset 18.
             */
            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)D_8023E040);
            params = g_cutscene_panel_params;
            ROW_SLOT(-(s32)sizeof(u8 *)) = cursor;
            offset = TEXT_LIMIT;
            params->field64 = 1;
            break;
        }
        case 0x81E3: {
            /*
             * Add one to the year difference if the reference value of 30 * month + day is
             * at most the current value. Clamp only the upper end to 99.
             */
            s32 number = cutscene_panel_calculate_subject_age(id);
            if (number >= 100) {
                number = 99;
            }
            memset_00023780(digits, sizeof(digits));
            write_decimal(number, digits);
            INSERT_TEXT(digits);
            break;
        }
        default:
            if (*cursor == '{') {
                u8 *delimiter;
                s32 count;

                /* Retain the directive and skip to its required closing brace. */
                delimiter = cursor + 1;
                count = 0;
                while (*delimiter != '}') {
                    delimiter++;
                    count++;
                }
                cursor += count + 2;
                offset += 2 + count;
            } else {
                line_action = 1;
                /* Include both bytes when measuring a two byte character. */
                if (func_00051450(*cursor)) {
                    next = cursor + 2;
                } else {
                    next = cursor + 1;
                }
                /* Test 198 units for subject rows 1 to 3, then 253 in general. */
                if (((row_count < 4) & ((u8)mode == 1)) &&
                    func_002962D8(18, (s8 *)ROW_SLOT(-(s32)sizeof(u8 *)), (s8 *)next)) {
                    line_action = 2;
                } else if (func_002962D8(23, (s8 *)ROW_SLOT(-(s32)sizeof(u8 *)), (s8 *)next)) {
                    line_action = 2;
                }
                if (line_action == 2) {
                    /* Insert a zero and retry this character on the new row. */
                    strcpy_0002c950((unsigned char *)remaining, (const unsigned char *)cursor);
                    *cursor++ = 0;
                    strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)remaining);
                    ROW_SLOT(0) = cursor;
                    row_offset += sizeof(u8 *);
                    row_count++;
                    offset++;
                    if (row_count >= 48) {
                        offset = TEXT_LIMIT;
                    }
                } else if (func_00051450(*cursor)) {
                    cursor += 2;
                    offset += 2;
                } else {
                    cursor++;
                    offset++;
                }
            }
        }
    }
    return (u8)row_count;
}

#undef TEXT_LIMIT
#undef ROWS_OFFSET
#undef ROW_SLOT
#undef END_TEXT_LINE
#undef INSERT_TEXT

/*
 * Temporarily terminate text at end and restore that byte after measuring. Return 1 only
 * when the nonempty span exceeds columns * 11. An exact fit stays on the row.
 */
static s32 func_002962D8(s32 columns, signed char *text, signed char *end)
{
    u8 saved = *end;
    s32 width;
    s32 length;
    *end = 0;
    length = strlen(text);
    width = 0;
    if (length != 0) {
        width = D_801794C8(text);
    }
    *end = saved;
    if (length != 0) {
        return columns * 11 < width;
    }
    return 0;
}

/* === Panel content constructors === */

/*
 * Allocate and return the focused subject's detail text for preset 9. Store mode as the
 * key, then wrap entry 2 in mode 1 using the subject's original ID for the age token.
 */
PanelContent *cutscene_panel_load_subject_text(Panel *panel, s32 mode)
{
    u8 scratch[0x500];
    u8 *destination;
    PanelContent *content;
    PanelSubject *subject;
    u16 wanted;
    u8 *archive;
    s32 start;
    s32 section;
    s32 offset;
    {
        PanelContent *storage = func_00001330(sizeof(*storage));
        panel->content = storage;
        bzero(storage, sizeof(*storage));
    }
    bzero(scratch, 0x500);
    content = panel->content;
    content->field5F3 = 0x3F;
    content->field5F6 = 0x11;
    content->field5F0 = 0;
    content->field5FE = 2;
    {
        PanelPositionState *state = g_cutscene_panel_position_state;
        content->key = mode;
        subject = state->subjects[state->field23D];
    }
    destination = scratch;
    start = 0;
    /*
     * For a known subject with a nonzero variant, the paragraph is the low byte of base +
     * variant minus one. This scan counts from one, so it needs a nonzero result.
     */
    wanted = cutscene_panel_get_subject_paragraph((u8)subject->field2C) & 0xFF;
    archive = D_80227A18(0x018855FE, 2);
    section = 0;
    for (offset = 0; offset < 0x0FFFFFFF; offset++) {
        if (archive[offset] == '\r' && archive[offset + 1] == '\n' && archive[offset + 2] == '\r' && archive[offset + 3] == '\n') {
            section++;
            if (wanted == section) {
                s32 length = offset - start;
                bzero(destination, length + 2);
                memcpy_aligned(destination, archive + start, length);
                break;
            }
            start = offset + 4;
        }
    }
    func_000016C4(archive);
    bcopy(scratch, content->text, sizeof(scratch));
    /* The draw callback uses field5F5 and renders at most seven rows. */
    panel->field25 = 1;
    content->field5F4 = 1;
    content->field5F5 = cutscene_panel_expand_and_wrap_text(1, (u8 *)content, subject->field2C);
    return content;
}

/*
 * Allocate entry 0 content for panel and return it. The low key byte selects a one based
 * section, while the upper halfword selects the initial input state. The full key stays
 * available for slot lookup.
 */
PanelContent *cutscene_panel_load_content(Panel *panel, s32 key)
{
    u8 scratch[0x500];
    PanelContent *content;
    u8 *archive;
    u8 *scan;
    u8 *buffer;
    s32 offset;
    s32 start;
    u16 section;
    s32 seen;
    u32 kind = (u32)key >> 16;
    s32 rows;
    s32 index;
    s32 stop_marker;
    s32 newline_marker;
    s32 initial_flag;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    bzero(scratch, sizeof(scratch));
    buffer = scratch;
    section = key & 0xFF;
    content = panel->content;
    /* Write the key first to reproduce KMC's scheduling before the archive call. */
    content->key = key;
    content->field5F3 = 0x3F;
    content->field5F0 = 0;
    content->field5FE = 2;
    archive = cutscene_load_archive_entry(0x018855FE, 0);
    start = 0;
    seen = 0;
    offset = 0;
    do {
        u8 *cursor = archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1], lf == 10) && cursor[2] == cr && cursor[3] == lf) {
            seen++;
            if (section == seen) {
                goto found;
            }
            start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);

release:
    resource_free(archive);

    /* Upper halfword 2 starts the choice handler in state 6. Other keys keep state zero. */
    if ((kind << 16) == 0x20000) {
        goto alternate;
    }
    goto fill;

found:
    {
        u8 *destination = buffer;
        s32 length = offset - start;

        bzero(destination, length + 2);
        func_80080998(destination, archive + start, length);
    }
    goto release;

alternate:
    content->field5F0 = 6;
fill:
    bcopy(scratch, content->text, 0x500);

    /* The last two-byte lookahead can reach offset 0x500 in the content object. */
    scan = (u8 *)content;
    rows = 1;
    index = 0;
    stop_marker = 0x818F;
    newline_marker = 0x8197;
    initial_flag = 1;
    content->rows[0] = scan;
    panel->field25 = 1;
    content->field5F4 = 1;
    do {
        s32 marker = scan[1] | (scan[0] << 8);

        /*
         * 0x818F ends this string, marks a choice and resets the selection. The two byte
         * skip here is followed by the common one byte advance.
         */
        if (marker == stop_marker) {
            scan[0] = 0;
            scan += 2;
            index += 2;
            content->field5F7 = initial_flag;
            panel->field22 = 0;
        } else if (marker == newline_marker) {
            /* 0x8197 adds a row to both the choice and visible counts. */
            scan[0] = 0;
            scan += 2;
            content->rows[rows] = scan;
            panel->field25++;
            rows++;
            content->field5F4++;
            index += 2;
            if (rows >= 48) {
                index = 0x500;
            }
            continue;
        }
        scan++;
        index++;
    } while (index < 0x500);
    content->field5F5 = rows;
    content->field5F6 = 17;
    return content;
}

/*
 * Replace the text in an existing panel and return its content without changing the key.
 * Use the low byte of section to count entry 0 paragraphs from one. This pass expands
 * names and selected titles and splits rows on 0x8197.
 */
PanelContent *cutscene_panel_load_section(Panel *panel, s32 section)
{
    u8 scratch[0x500];
    u8 *buffer;
    PanelContent *content;
    u8 *archive;
    u8 *scan;
    s32 offset;
    s32 seen;
    s32 start;
    s32 rows;
    s32 subject_marker;
    s32 buffer_size;
    u16 wanted;
    s32 index;
    const u8 *name;

    bzero(scratch, sizeof(scratch));
    buffer = scratch;
    wanted = section & 0xff;
    content = panel->content;
    archive = cutscene_load_archive_entry(0x018855FE, 0);
    seen = 0;
    start = 0;
    offset = 0;
    do {
        u8 *cursor = archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1], lf == 10) && cursor[2] == cr && cursor[3] == lf) {
            seen++;
            if (wanted == seen) {
                u8 *destination = buffer;
                s32 length = offset - start;

                bzero(destination, length + 2);
                func_80080998(destination, archive + start, length);
                break;
            }
            start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);
    resource_free(archive);

    bcopy(scratch, content->text, 0x500);
    /* The last two-byte lookahead can reach offset 0x500 in the content object. */
    scan = (u8 *)content;
    content->rows[0] = scan;
    rows = 1;
    index = 0;
    subject_marker = 0x878D;
    buffer_size = 0x500;

    do {
        s32 marker = scan[1] | (scan[0] << 8);

        if (marker != subject_marker) {
            if (marker <= subject_marker) {
                if (marker == 0x8197) {
                    goto newline;
                }
                scan++;
                index++;
                continue;
            }
            if (marker > 0x878F) {
                goto ordinary;
            }
            goto selected;
        }

        /* 0x878D uses the focused subject, even if the grid candidate has since changed. */
        {
            PanelPositionState *state = g_cutscene_panel_position_state;
            s16 id = state->subjects[state->field23D]->field2C;

            name = cutscene_panel_get_subject_name(id);
        }
        func_80080998(scratch, scan + 2, buffer_size - index);
        func_8009C550(scan, name);
        goto append;

selected:
        /* Both 0x878E and 0x878F insert the same saved selection text. */
        func_80080998(scratch, scan + 2, buffer_size - index);
        func_8009C550(scan, g_cutscene_panel_params->field24);
append:
        /* Append the saved suffix and rescan from the start of the insertion. */
        func_8009C620(scan, scratch);
        continue;

newline:
        scan[0] = 0;
        scan += 2;
        content->rows[rows] = scan;
        rows++;
        index += 2;
        if (rows >= 48) {
            index = 0x500;
        }
        continue;
ordinary:
        scan++;
        index++;
    } while (index < 0x500);

    /* Use the new row count for choices, visible rows and total rows. */
    panel->field25 = rows;
    content->field5F4 = rows;
    content->field5F5 = rows;
    return content;
}

/*
 * Attach and return a wrapped copy of src. The incoming selection is unused. Recount after
 * expansion, with seven visible rows for detail presets 12 and 18 and one for the clock.
 */
PanelContent *cutscene_panel_init_wrapped_content(Panel *panel, s32 kind, void *src, unsigned short selection)
{
    PanelContent *content;
    (void)selection;
    panel->content = func_00001330(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    content = panel->content;
    content->field5F3 = 0x3F;
    content->field5F6 = 0xF;
    content->key = kind;
    content->field5F0 = 0;
    content->field5FE = 2;
    bzero(content->text, sizeof(content->text));
    memcpy_aligned(content->text, src, sizeof(content->text));
    panel->field25 = 0;
    switch ((u32)(kind & 0xFF)) {
        case 13:
            content->field5F4 = 1;
            break;
        case 12:
        case 18:
            content->field5F4 = 7;
            break;
    }
    /* Clear the previous page action before scanning. Token 0x814F can set it again. */
    g_cutscene_panel_params->field64 = 0;
    content->field5F5 = cutscene_panel_expand_and_wrap_text(0, (u8 *)content, 0);
    return content;
}

/*
 * Create a selectable list in state 6 and return its content. The low key byte in field5FD
 * chooses the formatter. field5F1 is the first displayed row and field5FC is the absolute
 * selection.
 */
PanelContent *cutscene_panel_init_list_content(Panel *panel, s32 key, PanelSlot *slot)
{
    PanelContent *content;
    s32 row;
    u32 kind;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    /* The KMC barrier keeps the key setup ordered before the byte initializers. */
    do {
        content = panel->content;
        content->key = key;
        kind = (u8)key;
        content->field5F0 = 6;
    } while (0);
    content->field5F3 = 20;
    content->field5F6 = 17;
    content->field5FE = 2;
    content->field5FD = kind;
    switch (kind) {
    case 6:
        /* Group labels are generated from timestamps, so allocate both slot buffers here. */
        slot->field08 = resource_alloc(0x500);
        slot->field04 = resource_alloc(0x1F40);
        content->field5F4 = 5;
        cutscene_panel_format_event_groups(content, 0, slot);
        break;
    case 11: {
        u8 *text;
        s16 visible;
        /* The title window needs seven source pointers, including on the first draw. */
        content->field5F4 = 7;
        text = *(u8 **)slot->field04;
        visible = content->field5F4;
        bzero(content->text, sizeof(content->text));
        memcpy_aligned(content->text, text, sizeof(content->text));
        for (row = 0; row < visible; row++) {
            u8 **lines = slot->field04;
            content->rows[row] = content->text + (lines[row] - lines[0]);
        }
        break;
    }
    case 16:
        /* Line zero is the initial heading. Put the cursor on the first event below it. */
        content->field5F4 = 8;
        cutscene_panel_format_event_lines(content, 0, slot);
        content->field5FC = 1;
        break;
    }
    /* The opener replaces field5F5 with the full list count. */
    panel->field25 = 5;
    content->field5F5 = 5;
    content->field5F2 = 0x30;
    return content;
}

/*
 * Attach and return cleared fixed row storage for a year, date or date with title. Both
 * counts start at rows. The caller fills the strings and row pointers.
 */
PanelContent *cutscene_panel_alloc_content(Panel *panel, s32 key, u8 rows)
{
    PanelContent *content;
    panel->content = content = func_00001330(sizeof(PanelContent));
    bzero(content, sizeof(PanelContent));
    content = panel->content;
    content->key = key;
    content->field5F3 = 0x3F;
    content->field5F6 = 0xF;
    content->field5F0 = 0;
    content->field5FE = 2;
    bzero(content->text, sizeof(content->text));
    content->field5F4 = rows;
    content->field5F5 = rows;
    return content;
}
