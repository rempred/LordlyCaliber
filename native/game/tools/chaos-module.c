#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct Task {
    u32 header[12];
    u32 physical_list;
    u32 bytes;
} Task;

typedef struct ArmyAssets {
    u32 reserved;
    u8 *image, *palette;
} ArmyAssets;

typedef struct Vertex {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u32 color;
} Vertex;

extern ArmyAssets *g_army_org_workspace;
extern ArmyAssets lc_roster_owner;
extern u8 g_chaos_frame;
extern const u32 lc_digit_positions[10];
extern const CombatDrawCommand lc_plate[94];
extern CombatDrawCommand lc_title[];
void osWritebackDCache(void *, int);

static inline void *uncached(u32 address)
{
    return (void *)(address | 0xa0000000U);
}

static inline int roster_header(const CombatDrawCommand *load)
{
    u32 offset = load->second & 0x1fffffff;
    const Vertex *v = uncached(offset);
    if (load->first != 0x01004008 || (offset & 7) || offset > 0x800000 - 4 * sizeof(Vertex))
        return 0;
    return v[0].x == -72 && v[0].y == 68 && v[1].x == -72 && v[1].y == 96 &&
           v[2].x == 136 && v[2].y == 96 && v[3].x == 136 && v[3].y == 68;
}

static inline int funds_tail(const CombatDrawCommand *cmd)
{
    return cmd->first == 0xed064324 && cmd->second == 0x001b437c;
}

static inline void insert_plate(CombatDrawCommand *end, CombatDrawCommand *start,
                                const ArmyAssets *assets, u32 value)
{
    unsigned i;
    CombatDrawCommand *title = uncached((u32)lc_title);
    while (end > start) {
        --end;
        end[94] = *end;
    }
    for (i = 0; i < 94; i++) start[i] = lc_plate[i];
    start[79].second = lc_digit_positions[value / 100];
    start[84].second = lc_digit_positions[value / 10 % 10];
    start[89].second = lc_digit_positions[value % 10];
    start[70].second = (u32)(assets->image + 0x948);
    title[2].second = (u32)(assets->palette + 0x320);
}

void lc_chaos_draw(Task *task, int bytes)
{
    const ArmyAssets *assets = g_army_org_workspace;
    u32 offset = task->physical_list & 0x1fffffff;
    u32 length = task->bytes;
    if (assets == &lc_roster_owner && !(offset & 7) && offset >= 0x200000 && offset < 0x300000 &&
        length >= 0x1198 && length <= 0x3400 && !(length & 7)) {
        CombatDrawCommand *end = uncached(offset + length);
        CombatDrawCommand *tail = end - 94;
        if (!funds_tail(tail)) tail = end - 290;
        if (funds_tail(tail) && roster_header(tail - 273)) {
            insert_plate(end, tail, assets, g_chaos_frame);
            task->bytes = (length + sizeof(lc_plate) + 63) & ~63U;
        }
    }
    osWritebackDCache(task, bytes);
}
