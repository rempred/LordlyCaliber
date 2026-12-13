/* Class projection shares the three roster output arrays. Bound both the
 * visible window and the total number of matrices, retaining grid indices. */
#include "class_menu_config.h"
typedef struct {
#if LC_DISABLED_FLAG == 128
    u8 choice, unused;
#else
    u16 choice;
#endif
    u16 visible;
} ProjectedClass;

typedef struct {
    u8 prefix[0x32c];
    ProjectedClass rows[LC_DRAW_ROW_CAPACITY];
    u32 used;
} ClassProjection;

typedef struct {
    u8 prefix[0x1b10];
    u8 matrices[LC_DRAW_ROW_CAPACITY][64];
} ClassMatrices;

void army_org_project_four_column_list_entry(float *x, float *y, s32 index);
void guTranslate(void *matrix, float x, float y, float z);

static inline u8 class_draw_style(u16 choice, u16 selected)
{
    if ((choice & LC_CLASS_MASK) == selected)
        return choice & LC_DISABLED_FLAG ? 5 : 0;
    return choice & LC_DISABLED_FLAG ? 6 : 4;
}

static inline void lc_class_render_rows(ClassMatrices *output)
{
    ClassWorkspace *work = CLASS_WORK;
    ClassProjection *projection = (ClassProjection *)work;
    u32 modes = work->menu.mode & 0x300;
#if LC_CLASS_COUNT > 81
    if (modes) {
#else
    while (modes) {
#endif
        u32 index = 0;
        u32 count = work->menu.count;
#if LC_CLASS_COUNT > 81
        if (count > LC_CLASS_COUNT)
            return;
        if (count > 81) {
            if (work->menu.cursor > 40)
                index = (work->menu.cursor - 40) & ~3U;
            if (count > index + 81)
                count = index + 81;
        }
#else
        if (modes & 0x100) {
            count = 21;
            modes &= ~0x100U;
        } else {
            if (count > LC_CLASS_COUNT)
                return;
            modes = 0;
        }
#endif
        for (; index < count && projection->used < LC_DRAW_ROW_CAPACITY; ++index) {
            float x, y;
            u32 row = projection->used;
            u16 choice = work->choices.values[index];
            if (!choice) {
                projection->rows[row].visible = 0;
                break;
            }
            projection->rows[row].choice = choice;
            projection->rows[row].visible = 1;
            army_org_project_four_column_list_entry(&x, &y, index);
            guTranslate(output->matrices[row], x, y, 0);
            projection->used = row + 1;
        }
    }
}
