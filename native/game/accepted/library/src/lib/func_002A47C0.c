#include "common/bcopy.h"
#include "game/cutscene_panels.h"
#include "game/loader_scene.h"

extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *allocation);
extern void bzero(void *destination, s32 bytes);
#include "game/boot_memory_copy.h"
extern void *cutscene_load_archive_entry(s32 key, s32 mode);

static inline void copy_panel_section(u8 *destination, u8 *archive, s32 start, s32 end)
{
    s32 length = end - start;

    bzero(destination, length + 2);
    memcpy_aligned(destination, archive + start, length);
}

PanelContent *func_002A47C0(Panel *panel, s32 key)
{
    u8 scratch[0x500];
    PanelContent *content;
    u8 *first_archive;
    u8 *first_buffer;
    s32 offset;
    s32 first_start;
    u16 first_section;
    u32 section_count;
    u32 panel_kind = (u32)key >> 16;
    u8 *second_archive;
    s32 second_start;
    u16 second_section;
    u8 *second_buffer;
    s32 rows;
    u8 *cursor;
    s32 index;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    bzero(scratch, sizeof(scratch));
    first_buffer = scratch;
    first_section = key & 0xFF;
    content = panel->content;
    content->key = key;
    content->field5F3 = 0x17;
    content->field5F6 = 15;
    content->field5F0 = 0;
    content->field5FE = 2;
    first_archive = cutscene_load_archive_entry(0x018855FE, 0);
    section_count = 0;
    first_start = 0;
    offset = 0;
    do {
        u8 *cursor = first_archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1]) == 10 && cursor[2] == cr && cursor[3] == lf) {
            section_count++;
            if (first_section == section_count) {
                goto copy_first;
            }
            first_start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);

release_first:
    resource_free(first_archive);
    if ((panel_kind << 16) == 0x20000) {
        goto scan_second;
    }
    goto split_rows;

copy_first:
    copy_panel_section(first_buffer, first_archive, first_start, offset);
    goto release_first;
copy_second:
    copy_panel_section(second_buffer, second_archive, second_start, offset);
    goto release_second;
scan_second:
    second_buffer = scratch;
    second_section = key & 0xFF;
    second_archive = cutscene_load_archive_entry(0x018855FE, 0);
    section_count = 0;
    second_start = 0;
    offset = 0;
    do {
        u8 *cursor = second_archive + offset;
        u8 cr = cursor[0];
        u8 lf;

        if (cr == 13 && (lf = cursor[1]) == 10 && cursor[2] == cr && cursor[3] == lf) {
            section_count++;
            if (second_section == section_count) {
                goto copy_second;
            }
            second_start = offset + 4;
        }
    } while (++offset <= 0x0FFFFFFE);

release_second:
    resource_free(second_archive);
    content->field5F0 = 6;
    content->field5F6 = 16;
    goto split_rows;

split_rows:
    bcopy(scratch, content->text, sizeof(scratch));
    /* The two-byte lookahead may read the first padding byte after text. */
    cursor = (u8 *)content;
    content->rows[0] = cursor;
    panel->field25 = 1;
    content->field5F4 = 1;
    rows = 1;
    index = 0;
    do {
        u32 first = cursor[0], second = cursor[1];
        if ((u16)first <= 0x80 || (((u32)first - 0xA0 < 64u) | ((u16)first >= 0xFD))) {
            if (((u16)first == 0x40) & ((u16)second == 0x6E)) {
                *cursor = 0;
                cursor += 2;
                content->rows[rows++] = cursor;
                panel->field25++;
                content->field5F4++;
                index += 2;
                if (rows >= 48) {
                    index = 0x500;
                }
                continue;
            }
            if (((u16)first == 0x40) & ((u16)second == 0x5C)) {
                *cursor = 0;
                cursor += 2;
                index += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
            } else {
                cursor++;
                index++;
            }
        } else {
            switch (second | (first << 8)) {
            case 0x8197:
                *cursor = 0;
                cursor += 2;
                content->rows[rows++] = cursor;
                panel->field25++;
                content->field5F4++;
                index += 2;
                if (rows >= 48) {
                    index = 0x500;
                }
                break;
            case 0x818F:
                *cursor = 0;
                cursor += 2;
                index += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
                /* This marker also consumes the following two bytes. */
            default:
                cursor += 2;
                index += 2;
                break;
            }
        }
    } while (index < 0x500);
    content->field5F5 = rows;
    return content;
}
