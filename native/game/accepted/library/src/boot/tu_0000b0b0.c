#include "common/bcopy.h"
#include "game/boot_archive_record.h"
#include "game/boot_archive_stream.h"

#define INPUT_BYTE(input) ((input)->extent.buf[(input)->pos++])

typedef union ResourceArchiveInputOrCount {
    ResourceArchiveInput *input;
    u32 count;
} ResourceArchiveInputOrCount;

/* Observed slot/size pairs terminated by a null slot; no capacity implied. */
typedef struct ResourcePoolEntry {
    void **slot;
    unsigned int size;
} ResourcePoolEntry;

struct interfacing;

extern const u8 g_boot_resource_lzss_error_anchor[];
extern ArcFileExtent g_resource_archive_result; /* Views the write slot buffer and size words at 0x800AF360 and 0x800AF364. */
extern void *resource_pool;

void *D_800AF378;
void *D_800AF37C;
u32 D_800AF380;
u32 D_800AF384;
u32 D_800AF388;
u32 D_800AF38C;
u8 *D_800AF390;

extern const u8 D_800AE0E8[];
extern const u8 D_800AE108[];
extern const u8 g_resource_template[];
extern const u8 g_resource_default_path[];
extern const u8 g_resource_result_equal[];
extern const u8 g_resource_type_4000[];
extern const u8 g_resource_missing_entry[];
extern const u8 g_resource_other_type[];
extern void *g_resource_directory_table[];
extern u16 crc;

extern void func_0000C204(void); /* RAM8007C204, not symbol-text arithmetic. */
extern void func_0000BBC0(const u8 *message); /* RAM8007BBC0. */
extern s32 func_0000F47C(const u8 *name, const u8 *record_name);
extern void func_0000BF90(const u8 *name, const u8 *message);
extern void *func_00001330(unsigned int size);
extern void *func_000016C4(void *ptr);
extern void func_80093380(void *, u32);
extern void func_0000BFC0(const u8 *);
extern u8 *func_0000C938(u8 *, u8);
extern u8 *strcat(u8 *, u8 *);
extern u8 *func_0000F450(u8 *, const u8 *);
extern u32 func_0000BE98(void *context, void *output, u32 size, u32 record_value,
                       void *scratch_or_zero, u32 match_count_or_flag);
extern int func_00092F50(const u8 *record_suffix, const void *directory_entry, u32 limit);
extern long func_0000C990(void *, void *, long, int);
extern void func_0000C310(struct interfacing *);

static void func_0000B33C(unsigned int acquire);
static u16 func_0000BB10(void);
static u32 func_0000BB44(void);
static void func_0000BBA8(u8 *path, int length);
static void func_0000BC3C(u8 *path, int length);
static void func_0000BC8C(ArcFile *context, ResourceRecord *record);
static void func_0000BF48(u8 *path, int length);

void boot_resource_archive_load_many(ResourceArchiveInput *input,
                                    ResourceArchiveRequest *requests, s32 count)
{
    ResourceRecordScratch scratch;
    ArcFile *handle;
    ArcFileExtent *result;
    u32 position;
    s32 index;
    s32 record_index;
    s32 total;

    func_0000B33C(1);
    index = 0;
    func_0000C204();
    total = count;
    for (; index < total; index++) {
        *(u8 *volatile *)&requests[index].buffer = 0;
        requests[index].size = 0;
    }

    handle = func_0000F4E4((void *)input->field_00,
                           g_boot_resource_lzss_error_anchor - 0x1F58,
                           input->buffer, (s32)input->size);
    if (handle == 0) {
        func_0000BBC0((const u8 *)input->field_00);
    }
    /* This order schedules index initialization into the retail null-test delay slot. */
    record_index = 0;
    result = &g_resource_archive_result;

    while (func_0000B3E4(handle, &scratch.record) != 0) {
        position = handle->pos;
        for (index = 0; index < total; index++) {
            if (requests[index].name == 0
                    ? *(volatile s32 *)&requests[index].record_index == record_index
                    : func_0000F47C(requests[index].name, scratch.record.bytes16) == 0) {
                if (scratch.record.word0C != 0) {
                    u32 second_result;
                    func_0000BC8C(handle, &scratch.record);
                    /* The result and index stores keep their observed order here. */
                    *(u8 *volatile *)&requests[index].buffer = result->buf;
                    /* Preserve the second result read before the index store. */
                    second_result = ((volatile ArcFileExtent *)result)->size;
                    *(volatile s32 *)&requests[index].record_index = record_index;
                    requests[index].size = second_result;
                }
                break;
            }
        }
        if (index < total && --count == 0) {
            break;
        }
        record_index++;
        handle->pos = position + scratch.record.word08;
    }
    /* The assignment result is the release argument; KMC schedules the real
     * close store into the two exit delay slots in this expression form. */
    func_0000B33C(handle->open = 0);

    index = 0;
    count = 0;
    for (; index < total; index++) {
        if (*(u8 *volatile *)&requests[index].buffer == 0) {
            count++;
            func_0000BF90(requests[index].name, g_boot_resource_lzss_error_anchor - 0x1F54);
        }
    }
    if (count != 0) {
        func_0000BFF4((const u8 *)input->field_00, g_boot_resource_lzss_error_anchor - 0x1F38);
    }
}

u32 func_0000B29C(ResourceArchiveInput *input)
{
    ResourceRecordScratch scratch;
    ArcFile *record;
    ResourceArchiveInputOrCount state;

    state.input = input;
    func_0000B33C(1);
    func_0000C204();
    /* Archive table at 0x800AE0A8 relative to the 0x800B0000 anchor. */
    record = func_0000F4E4((void *)state.input->field_00,
                         g_boot_resource_lzss_error_anchor - 0x1F58,
                         state.input->buffer, (s32)state.input->size);
    if (record == 0) {
        func_0000BBC0((const u8 *)state.input->field_00);
    }
    state.count = 0;

    while (func_0000B3E4(record, &scratch.record) != 0) {
        state.count++;
        record->pos += scratch.record.word08;
    }
    record->open = 0;
    func_0000B33C(0);
    return state.count;
}

static void func_0000B33C(unsigned int acquire)
{
    if (acquire != 0) {
        unsigned int offset;
        ResourcePoolEntry *entry;

        if (resource_pool == 0) {
            return;
        }
        offset = 0;
        entry = (ResourcePoolEntry *)&resource_pool;
        do {
            *entry->slot = func_00001330(
                ((ResourcePoolEntry *)((u8 *)&resource_pool + offset))->size);
            offset += 8;
            entry++;
        } while (entry->slot != 0);
    } else {
        ResourcePoolEntry *entry;

        if (resource_pool == 0) {
            return;
        }
        entry = (ResourcePoolEntry *)&resource_pool;
        do {
            func_000016C4(*entry->slot);
            entry++;
        } while (entry->slot != 0);
    }
}

static inline u32 input_byte(ArcFile *input)
{
    return INPUT_BYTE(input);
}

static int boot_resource_tag_record_decode(ArcFile *input, ResourceRecord *record)
{
    u8 raw[0x1000];
    u8 prefix[0x400];
    int prefix_length = 0;
    int tag;
    int name_length;
    int extension_length;
    int count;
    u8 *extension_start;
    u8 *prefix_base;
    const u8 *failure_message;
    int extension_marker;

    func_80093380(record, 0x12C);
    tag = input->pos < input->extent.size ? INPUT_BYTE(input) : -1;
    if (tag == -1) {
        goto invalid_record;
    }
    if (tag == 0) {
        goto invalid_record;
    }
    if (tag & 0x80) {
        u32 first_value;
        u32 second_value;
        record->byte00 = tag;
        /* Each call sequences its byte read; the pinned KMC compiler evaluates
         * this expression in the observed low-to-high byte order. */
        first_value = input_byte(input) | (input_byte(input) << 8) |
                      (input_byte(input) << 16) | (input_byte(input) << 24);
        record->word08 = first_value;
        {
            u32 byte0 = input_byte(input);
            u32 byte1 = input_byte(input);
            u32 byte2 = input_byte(input);
            u32 byte3 = input_byte(input);
            byte1 <<= 8;
            byte2 <<= 16;
            byte3 <<= 24;
            second_value = byte0 | byte1 | byte2 | byte3;
        }
        record->word0C = second_value;
        return 1;
    }

    if ((u32)func_0000F970(raw + 1, 1, tag - 1, input) < (u32)(tag - 1)) {
        failure_message = D_800AE0E8;
        goto report_read_error;
    }
    D_800AF390 = raw + 0x15;
    record->byte15 = raw[0x14];
    if (record->byte15 != 2) {
        if ((u32)func_0000F970(raw + tag, 1, 2, input) < 2u) {
            /* This is the same 0x800AE0E8 message as the first read failure.
             * Distinct existing address forms keep KMC from combining the two
             * setup stubs before their shared reporting call. */
            failure_message = g_boot_resource_lzss_error_anchor - 0x1F18;
            goto report_read_error;
        }
    }
    D_800AF390 = raw + 2;
    record->byte00 = tag;
    func_00023460(raw + 2, record->bytes01, 5);
    D_800AF390 = raw + 7;
    record->word08 = func_0000BB44();
    record->word0C = func_0000BB44();
    record->word10 = func_0000BB44();
    record->byte14 = *D_800AF390++;
    record->byte15 = *D_800AF390++;
    if (record->byte15 != 2) {
        name_length = *D_800AF390++;
        for (count = 0; count < name_length; count++) {
            record->bytes16[count] = *D_800AF390++;
        }
        record->bytes16[name_length] = 0;
    } else {
        name_length = 0;
        record->word120 = record->word10;
    }
    record->half124 = 0x81B6;
    extension_length = tag - name_length;
    record->half128 = 0;
    record->half126 = 0;
    if (extension_length >= 24) {
        record->half116 = func_0000BB10();
        record->byte11C = *D_800AF390++;
        record->word118 = 1;
    } else if (extension_length == 22) {
        record->half116 = func_0000BB10();
        record->byte11C = 0;
        record->word118 = 1;
    } else {
        if (extension_length != 20) {
invalid_record:
            /* Separate zero returns let KMC merge this branch into the later
             * reporting tail and change the required annulled branch. */
            return 0;
        }
        record->byte11C = 0;
        record->word118 = 0;
    }

    if (record->byte11C == 'U' && record->byte15 == 0) {
        record->byte11D = *D_800AF390++;
        record->word120 = func_0000BB44();
        record->half124 = func_0000BB10();
        record->half126 = func_0000BB10();
        record->half128 = func_0000BB10();
        return 1;
    }
    if (record->byte15 != 0) {
        if (record->byte15 != 2) {
            D_800AF390 = raw + record->byte00;
        }
        extension_start = D_800AF390;
        prefix_base = prefix;
        /* Keep this real marker live across the dispatch calls. With the
         * shared reporting label, KMC otherwise rematerializes it in each arm
         * and drops the retail saved-register slot. */
        extension_marker = 'U';
        for (;;) {
            tag = func_0000BB10();
            if (tag == 0) {
                break;
            }
            if (record->byte15 != 2) {
                if (((int)raw - (int)D_800AF390) + (int)sizeof(raw) < tag ||
                    (u32)func_0000F970(D_800AF390, 1, tag, input) < (u32)tag) {
                    failure_message = D_800AE108;
report_read_error:
                    func_0000BFC0(failure_message);
                    goto invalid_record;
                }
            }
            switch (*D_800AF390++) {
            case 1:
                for (count = 0; count < tag - 3; count++) {
                    record->bytes16[count] = *D_800AF390++;
                }
                record->bytes16[tag - 3] = 0;
                break;
            case 2:
                {
                    int payload_length = tag - 3;
                    count = 0;
                    if (count < payload_length) {
                        u8 *destination = prefix_base;
                        do {
                            *destination++ = *D_800AF390++;
                            count++;
                        } while (count < payload_length);
                    }
                    prefix[tag - 3] = 0;
                }
                func_0000C938(prefix, '/');
                prefix_length = tag - 3;
                break;
            case 64:
                if ((record->byte11C == 'M') | (record->byte11C == 'H') || record->byte11C == 0) {
                    record->byte14 = func_0000BB10();
                }
                break;
            case 80:
                if (record->byte11C == extension_marker) {
                    record->half124 = func_0000BB10();
                }
                break;
            case 81:
                if (record->byte11C == extension_marker) {
                    record->half128 = func_0000BB10();
                    record->half126 = func_0000BB10();
                }
                break;
            case 84:
                if (record->byte11C == extension_marker) {
                    record->word120 = func_0000BB44();
                }
                break;
            /* These are the original table's 79 shared-handler entries. */
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 11:
            case 12:
            case 13:
            case 14:
            case 15:
            case 16:
            case 17:
            case 18:
            case 19:
            case 20:
            case 21:
            case 22:
            case 23:
            case 24:
            case 25:
            case 26:
            case 27:
            case 28:
            case 29:
            case 30:
            case 31:
            case 32:
            case 33:
            case 34:
            case 35:
            case 36:
            case 37:
            case 38:
            case 39:
            case 40:
            case 41:
            case 42:
            case 43:
            case 44:
            case 45:
            case 46:
            case 47:
            case 48:
            case 49:
            case 50:
            case 51:
            case 52:
            case 53:
            case 54:
            case 55:
            case 56:
            case 57:
            case 58:
            case 59:
            case 60:
            case 61:
            case 62:
            case 63:
            case 65:
            case 66:
            case 67:
            case 68:
            case 69:
            case 70:
            case 71:
            case 72:
            case 73:
            case 74:
            case 75:
            case 76:
            case 77:
            case 78:
            case 79:
            case 82:
            case 83:
            default:
                D_800AF390 = D_800AF390 + tag - 3;
                break;
            }
        }
        if (record->byte15 != 2) {
            int consumed = D_800AF390 - extension_start;
            if (consumed != 2) {
                u32 record_size = record->word08 + 2;
                int old_tag = record->byte00;
                record_size -= consumed;
                record->word08 = record_size;
                record->byte00 = old_tag + (consumed - 2);
            }
        }
    }
    if (prefix_length != 0) {
        strcat(prefix, record->bytes16);
        func_0000F450(record->bytes16, prefix);
        name_length += prefix_length;
    }
    switch (record->byte11C) {
    case 'M':
        func_0000BC3C(record->bytes16, name_length);
    case 'H':
        if (record->byte15 == 2) {
            record->word120 = record->word10;
        } else {
            record->word120 = 0;
        }
        break;
    case 'U':
        break;
    case 'm':
        func_0000BF48(record->bytes16, name_length);
        record->word120 = 0;
        break;
    default:
        func_0000BBA8(record->bytes16, name_length);
        if (record->byte15 == 2) {
            record->word120 = record->word10;
        } else {
            record->word120 = 0;
        }
        break;
    }
    return 1;
}

static u16 func_0000BB10(void)
{
    u32 first = *D_800AF390++;
    u32 second = *D_800AF390++;
    return (second << 8) | first;
}

static u32 func_0000BB44(void)
{
    u32 byte0 = *D_800AF390++;
    u32 byte1 = *D_800AF390++;
    u32 byte2 = *D_800AF390++;
    u32 byte3 = *D_800AF390++;
    return ((byte3 << 24) + (byte2 << 16) + (byte1 << 8)) | byte0;
}

static void func_0000BBA8(u8 *path, int length)
{
    u32 have_characters = length > 0;
    union { int scan_end; int slash; } phase;
    int contains_lowercase = 0;
    if (have_characters == 1) {
        u8 *scan = path;
        phase.scan_end = length + (int)path;
scan_character:
        if ((u32)(*scan - 'a') < 26) {
            contains_lowercase = 1;
            goto normalize_path;
        }
        scan++;
        if ((int)scan < phase.scan_end) {
            goto scan_character;
        }
    }
normalize_path:
    if (length > 0) {
        int backslash = '\\';
        phase.slash = '/';
        length += (int)path;
        do {
            int character = *path;
            if (character == backslash) {
                *path = phase.slash;
            } else if (!contains_lowercase && (u32)(character - 'A') < 26) {
                *path = character + 32;
            }
            path++;
        } while ((int)path < length);
    }
}

static void func_0000BC3C(u8 *path, int length)
{
    if (length > 0) {
        int backslash = '\\';
        int slash = '/';
        length += (int)path;
        do {
            int character = *path;
            if (character == backslash) {
                *path = slash;
            } else if ((u32)(character - 'A') < 26) {
                *path = character + 32;
            }
            path++;
        } while ((int)path < length);
    }
}

static void func_0000BC8C(ArcFile *context, ResourceRecord *record)
{
    u8 scratch[0x108];
    ArcFile *output;
    void **directory;
    u32 match_count;
    const u8 *path;
    const u8 *message;
    u32 status;
    u32 type;

    path = record->bytes16;
    if (record->byte00 & 0x80) {
        output = func_0000F4E4(scratch, g_resource_template,
                             func_00001330(record->word0C),
                             (s32)record->word0C);
        func_0000BE98(context, output, record->word0C,
                     record->word08, 0, record->byte00 & 0x7F);
        output->open = 0;
        return;
    }

    if (record->bytes16[0] == '/') {
        u8 flags = record->byte11C;
        path = record->bytes16 + 1;
        if ((flags == 'K') | (flags == 'X')) {
            u8 character;
            do {
                character = *path++;
            } while ((character != 0) & (character != '/'));
            if (character == 0 || *path == 0) {
                path = g_resource_default_path;
            }
        }
    }
    func_0000F450(scratch, path);
    type = record->half124 & 0xF000;
    if (type == 0x8000) {
        match_count = 0;
        directory = g_resource_directory_table;
        for (;;) {
            void *entry = *directory;
            if (entry == 0) {
                message = g_resource_missing_entry;
                goto report;
            }
            status = func_00092F50(record->bytes01, entry, 5);
            directory++;
            if (!status) {
                break;
            }
            match_count++;
        }
        output = func_0000F4E4(scratch, g_resource_template,
                             func_00001330(record->word0C),
                             (s32)record->word0C);
        {
            /* Keeping the first guard as a Boolean-result phase prevents KMC's
               first CSE pass from deleting the later retail null check. */
            u32 available = output != 0;
            if (available != 1) {
                return;
            }
        }
        status = func_0000BE98(context, output, record->word0C,
                              record->word08, scratch, match_count);
        /* Clear before the repeated guard so KMC places this real store in the
           branch delay slot, after the dispatch-result copy. */
        output->open = 0;
        if ((u32)output == 0) {
            return;
        }
        if (record->word118 == 0 ||
            status == record->half116) {
            return;
        }
        message = g_resource_result_equal;
    } else if (type == 0x4000) {
        func_0000BFC0(g_resource_type_4000);
        return;
    } else {
        message = g_resource_other_type;
    }
report:
    func_0000BF90(message, scratch);
}

static u32 boot_resource_op_dispatch(void *context, void *output, u32 size, u32 record_value,
                              void *scratch, u32 operation)
{
    u32 mode_value;
    D_800AF388 = 13;
    D_800AF378 = context;
    D_800AF37C = output;
    D_800AF380 = size;
    D_800AF384 = record_value;
    D_800AF38C = operation;
    switch (operation) {
    case 0:
    case 8:
        func_0000C990(context, output, (long)size, 2);
        break;
    case 6:
        /* The incoming pointer is dead on these decode paths; its next phase
         * addresses the actual mode word, preserving KMC's argument register. */
        context = &D_800AF388;
        mode_value = 11;
        goto set_mode;
    case 1:
    case 4:
    case 7:
        context = &D_800AF388;
        mode_value = 12;
set_mode:
        *(u32 *)context = mode_value;
    case 2:
    case 3:
    case 5:
    default:
        func_0000C310((struct interfacing *)&D_800AF378);
        break;
    }
    return crc;
}

static void func_0000BF48(u8 *path, int length)
{
    if (length > 0) {
        int colon = ':';
        int slash = '/';
        length += (int)path;
        do {
            int character = *path;
            if (character == colon) {
                *path = slash;
            } else if (character == slash) {
                *path = colon;
            }
            path++;
        } while ((int)path < length);
    }
}
