#include "common/os_message_queue.h"
#include "common/syncprintf.h"
#include "common/types.h"

/* Observed request prefix; later fields are outside this helper's view. */
typedef struct ResourceReadyRequest {
    unsigned int field_00;
    void *field_04;
    unsigned char field_08;
} ResourceReadyRequest;

typedef struct UnpackRequest {
    u32 field_00;
    MessageQueue *reply_queue;      /* +0x04: queue the finished request is sent back on */
    u8 format;              /* +0x08: 1 = LZ stream decoded by func_0000A510 */
    u8 pad_09[3];
    void *src;              /* +0x0C */
    void *dst;              /* +0x10 */
} UnpackRequest;

static unsigned char g_resource_callback_storage[32];
static MessageQueue g_boot_resource_lzss_table;

Thread g_resource_callback_context;

/* Format string at 0x800AE038, relative to the existing 0x800B0000 link anchor. */
extern const u8 g_boot_resource_lzss_error_anchor[];

extern u32 func_0000A510(u8 *dst, const u8 *src);

static u32 func_0000ABE0(const u8 *p);
void func_0000B030(void *unused);

/* Decode a size-prefixed stream; return its decoded size.
 * Copy/fill cases deliberately use their own working cursors. The pinned
 * compiler gives inlined helpers extra argument-to-local lifetimes, changing
 * register allocation and shared tails. Keep decoded lengths separate from
 * working counts and preserve each cursor binding order. */
u32 boot_lzss_decompress(u8 *dst, const u8 *src)
{
    u32 size;
    u32 pos;
    u8 code;

    size = func_0000ABE0(src);
    src += 4;
    for (pos = 0; pos < size;) {
        code = *src++;
        if (code & 0x80) {
            /* short back-reference: 4-bit length, 11-bit distance */
            u8 *out;
            u32 run_length = ((code >> 3) & 0xF) + 3;
            u32 remaining = run_length;
            u32 low = *src++;
            const u8 *from;
            u32 words;

            out = dst + pos;
            from = out - ((code & 7) << 8) - low - 1;

            /* Work on the caller cursor directly. A callee parameter introduces
             * a distinct cursor lifetime in the pinned compiler. */
            if (remaining != 0) {
                if (((from - out) & 3) != 0) {
                    while (remaining--) {
                        *out++ = *from++;
                    }
                } else {
                    if ((u32)out & 1) {
                        *out++ = *from++;
                        remaining--;
                    }
                    if (remaining >= 2 && ((u32)out & 2)) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                        remaining -= 2;
                    }
                    for (words = remaining >> 2; words--;) {
                        *(u32 *)out = *(const u32 *)from;
                        out += 4;
                        from += 4;
                    }
                    if (remaining & 2) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                    }
                    if (remaining & 1) {
                        *out = *from;
                    }
                }
            }
            pos += run_length;
        } else if (code & 0x40) {
            /* literal run */
            const u8 *from = src;
            u32 run_length = (code & 0x3F) + 1;
            u32 remaining = run_length;
            u8 *base = dst + pos;
            u8 *out;
            u32 words;
            if (remaining != 0) {
                out = base;
                if (((from - out) & 3) != 0) {
                    while (remaining--) {
                        *out++ = *from++;
                    }
                } else {
                    if ((u32)out & 1) {
                        *out++ = *from++;
                        remaining--;
                    }
                    if (remaining >= 2 && ((u32)out & 2)) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                        remaining -= 2;
                    }
                    for (words = remaining >> 2; words--;) {
                        *(u32 *)out = *(const u32 *)from;
                        out += 4;
                        from += 4;
                    }
                    if (remaining & 2) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                    }
                    if (remaining & 1) {
                        *out = *from;
                    }
                }
            }
            pos += run_length;
            src += run_length;
        } else if (code & 0x20) {
            /* short zero run */
            u32 run_length = (code & 0x1F) + 2;
            u32 remaining = run_length;
            u8 *base = dst + pos;
            u8 *out;
            u32 words;
            u32 value;
            if (remaining != 0) {
                out = base;
                value = 0;
                if ((u32)out & 1) {
                    *out++ = 0;
                    remaining--;
                }
                if (remaining >= 2 && ((u32)out & 2)) {
                    *(u16 *)out = 0;
                    out += 2;
                    remaining -= 2;
                }
                for (words = remaining >> 2; words--;) {
                    *(u32 *)out = value;
                    out += 4;
                }
                if (remaining & 2) {
                    *(u16 *)out = 0;
                    out += 2;
                }
                if (remaining & 1) {
                    *out = value;
                }
            }
            pos += run_length;
        } else if (code & 0x10) {
            /* medium back-reference: 6-bit length, 14-bit distance */
            u32 run_length;
            u8 *base = dst + pos;
            u8 *out;
            const u8 *from;
            u32 remaining;
            u32 words;
            u32 high = *src++;
            u32 low = *src++;
            from = base - (((high & 0x3F) << 8) | low) - 1;
            run_length = ((code & 0xF) | ((high >> 2) & 0x30)) + 4;
            remaining = run_length;
            if (remaining != 0) {
                out = base;
                if (((from - out) & 3) != 0) {
                    while (remaining--) {
                        *out++ = *from++;
                    }
                } else {
                    if ((u32)out & 1) {
                        *out++ = *from++;
                        remaining--;
                    }
                    if (remaining >= 2 && ((u32)out & 2)) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                        remaining -= 2;
                    }
                    for (words = remaining >> 2; words--;) {
                        *(u32 *)out = *(const u32 *)from;
                        out += 4;
                        from += 4;
                    }
                    if (remaining & 2) {
                        *(u16 *)out = *(const u16 *)from;
                        out += 2;
                        from += 2;
                    }
                    if (remaining & 1) {
                        *out = *from;
                    }
                }
            }
            pos += run_length;
        } else {
            switch (code) {
            case 0: {
                /* long back-reference: 8-bit length, 16-bit distance */
                u8 *out = dst + pos;
                u32 run_length = *src++ + 5;
                u32 high = *src++;
                u32 low = *src++;
                const u8 *from = out - ((high << 8) | low) - 1;
                u32 remaining = run_length;
                u32 words;
                if (remaining != 0) {
                    if (((from - out) & 3) != 0) {
                        while (remaining--) {
                            *out++ = *from++;
                        }
                    } else {
                        if ((u32)out & 1) {
                            *out++ = *from++;
                            remaining--;
                        }
                        if (remaining >= 2 && ((u32)out & 2)) {
                            *(u16 *)out = *(const u16 *)from;
                            out += 2;
                            from += 2;
                            remaining -= 2;
                        }
                        for (words = remaining >> 2; words--;) {
                            *(u32 *)out = *(const u32 *)from;
                            out += 4;
                            from += 4;
                        }
                        if (remaining & 2) {
                            *(u16 *)out = *(const u16 *)from;
                            out += 2;
                            from += 2;
                        }
                        if (remaining & 1) {
                            *out = *from;
                        }
                    }
                }
                pos += run_length;
                break;
            }
            case 1: {
                u8 *base = dst + pos;
                u32 run_length = *src++ + 3;
                u32 remaining = run_length;
                u8 *out;
                u32 words;
                u32 value;
                if (remaining != 0) {
                    out = base;
                    value = 0xFFFFFFFF;
                    /* Signed leading stores retain the full -1 constant,
                     * avoiding separate narrow unsigned constants. */
                    if ((u32)out & 1) {
                        *(signed char *)out++ = -1;
                        remaining--;
                    }
                    if (remaining >= 2 && ((u32)out & 2)) {
                        *(short *)out = -1;
                        out += 2;
                        remaining -= 2;
                    }
                    for (words = remaining >> 2; words--;) {
                        *(u32 *)out = value;
                        out += 4;
                    }
                    if (remaining & 2) {
                        *(u16 *)out = value;
                        out += 2;
                    }
                    if (remaining & 1) {
                        *out = value;
                    }
                }
                pos += run_length;
                break;
            }
            case 2: {
                u8 *base = dst + pos;
                u32 run_length = *src++ + 3;
                u32 remaining = run_length;
                u8 *out;
                u32 words;
                u32 value;
                if (remaining != 0) {
                    out = base;
                    value = 0;
                    if ((u32)out & 1) {
                        *out++ = 0;
                        remaining--;
                    }
                    if (remaining >= 2 && ((u32)out & 2)) {
                        *(u16 *)out = 0;
                        out += 2;
                        remaining -= 2;
                    }
                    for (words = remaining >> 2; words--;) {
                        *(u32 *)out = value;
                        out += 4;
                    }
                    if (remaining & 2) {
                        *(u16 *)out = 0;
                        out += 2;
                    }
                    if (remaining & 1) {
                        *out = value;
                    }
                }
                pos += run_length;
                break;
            }
            default:
                break;
            }
        }
    }
    return size;
}

static u32 func_0000ABE0(const u8 *p)
{
    return ((u32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

static u32 func_0000AC0C(u8 *out, u8 **archive, int index)
{
    u8 *dst;
    u8 *dict;
    u8 *in;
    u32 pos;
    u32 size;
    u16 mask;
    u8 mode;
    int bits;
    int shift;
    u16 flags;
    u8 code;
    u8 run_length;
    u8 references;
    u32 copy_length;
    u32 dict_offset;

    dict = archive[0];
    in = archive[1 + index];
    dst = out;
    pos = 0;
    mask = 0xFFFF;
    mode = dict[0];
    bits = dict[1];
    if (mode < 2 || mode == 2) {
        size = (dict[2] << 8) + dict[3];
        dict += 4;
    } else {
        dict += 2;
        size = (in[0] << 8) + in[1];
        in += 2;
    }
    if (mode == 0 || mode == 3) {
        mask = mask >> (bits + 1);
    } else {
        mask = mask >> bits;
    }
    if (mode == 0 || mode == 3) {
        if (pos == size) {
            return size;
        }
        bits = 8 - bits;
        do {
            code = *in;
            if (code & 0x80) {
                u32 literal = (code & 0x7F) + 1;
                pos += literal;
                in++;
                while (literal-- > 0) {
                    *dst++ = *in++;
                }
            } else {
                u32 word = code;
                u32 offset;
                copy_length = word << 1;
                copy_length >>= bits;
                copy_length += 3;
                pos += copy_length;
                offset = ((word << 8) + in[1]) & mask;
                while (copy_length-- > 0) {
                    *dst++ = dict[offset++];
                }
                in += 2;
            }
        } while (pos != size);
    } else if (mode == 1 || mode == 4) {
        flags = 0;
        if (pos == size) {
            return size;
        }
        shift = 8 - bits;
        do {
            flags <<= 1;
            if ((flags & 0xFE) == 0) {
                flags = (*in++ << 8) | 0xFF;
            }
            if (flags & 0x8000) {
                *dst++ = *in++;
                pos++;
            } else {
                copy_length = (in[0] >> shift) + 3;
                dict_offset = (in[0] << 8) + in[1];
                dict_offset &= mask;
                pos += copy_length;
                while (copy_length-- > 0) {
                    *dst++ = dict[dict_offset++];
                }
                in += 2;
            }
        } while (pos != size);
    } else {
        if (pos == size) {
            return size;
        }
        shift = 8 - bits;
        while (pos != size) {
            u8 group = *in;
            u32 literal = group;
            if (literal == 0) {
                break;
            }
            literal >>= 3;
            references = group & 7;
            run_length = literal;
            in++;
            pos += run_length;
            while (run_length--) {
                *dst++ = *in++;
            }
            while (references--) {
                copy_length = (in[0] >> shift) + 3;
                dict_offset = (in[0] << 8) + in[1];
                dict_offset &= mask;
                pos += copy_length;
                while (copy_length-- > 0) {
                    *dst++ = dict[dict_offset++];
                }
                in += 2;
            }
        }
    }
    return size;
}

static u32 func_0000AF30(u8 **archive, int index)
{
    const u8 *header;
    const u8 *entry;
    u32 mode;
    header = archive[0];
    mode = header[0];
    entry = archive[1 + index];
    /* The separate tests preserve KMC branch order and register allocation. */
    if (mode < 2) {
        goto header_size;
    }
    if (mode != 2) {
        goto entry_size;
    }
header_size:
    return (header[2] << 8) | header[3];
entry_size:
    return (entry[0] << 8) | entry[1];
}

void boot_resource_record_mark_ready(ResourceReadyRequest *request)
{
    request->field_08 = 1;
    func_00023C10(&g_boot_resource_lzss_table, request, 1);
}

void boot_resource_loader_callback_register(unsigned int thread_id, unsigned int priority)
{
    Thread *context;

    /* The existing 800B0000 anchor addresses storage at -0xD00. The separate
     * view keeps its address from living across the initialization call. */
    func_00023970(&g_boot_resource_lzss_table,
                 (void **)(g_boot_resource_lzss_error_anchor - 0xD00), 8);
    context = &g_resource_callback_context;
    func_00024C60(context, thread_id, func_0000B030, 0, g_resource_callback_storage, priority);
    func_00024E20(context);
}

void func_0000B030(void *unused)
{
    UnpackRequest *request = 0;

    for (;;) {
        func_00023AE0(&g_boot_resource_lzss_table, (void **)&request, 1);
        if (request->format == 1) {
            func_0000A510(request->dst, request->src);
            func_00023C10(request->reply_queue, request, 1);
        } else {
            func_00023940((const char *)g_boot_resource_lzss_error_anchor - 0x1FC8, request->format);
        }
    }
}
