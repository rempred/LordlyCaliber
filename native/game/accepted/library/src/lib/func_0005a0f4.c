#include "game/cutscene_panels.h"

extern void *resource_free(void *);

typedef struct {
    u8 prefix[0x5C];
    float left, top, right, bottom;
    float dx0, dy0, dx1, dy1;
} PanelMotion;

#define MOTION ((PanelMotion *)panel)
#define CALLBACK(off) (*(PanelCallback *)((u8 *)panel + (off)))
#define SECOND_ALPHA (*(s16 *)((u8 *)panel + 0x1A))
#define ALPHA_STEP (*(s16 *)((u8 *)panel + 0x1C))
#define MOVE_TIME (*(u16 *)((u8 *)panel + 0x1E))
#define FADE_TIME (*(u16 *)((u8 *)panel + 0x20))

static __inline__ s16 increaseAlpha(s16 level, s16 step)
{
    if (level + step <= 255) {
        return level + step;
    }
    return 255;
}

static __inline__ s16 decreaseAlpha(s16 level, s16 step)
{
    if (level - step >= 0) {
        return level - step;
    }
    return 0;
}

static __inline__ void beginMotion(Panel *panel)
{
    float frames = MOVE_TIME;
    MOTION->left = panel->field2C;
    MOTION->top = panel->field30;
    MOTION->right = panel->field34;
    MOTION->bottom = panel->field38;
    MOTION->dx0 = (panel->field3C - panel->field2C) / frames;
    MOTION->dy0 = (panel->field40 - panel->field30) / frames;
    MOTION->dx1 = (panel->field44 - panel->field34) / frames;
    MOTION->dy1 = (panel->field48 - panel->field38) / frames;
}

static __inline__ void updateVertices(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 cx = 160;
    s32 cy = 120;
    s16 sw = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 sh = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;
    panel->vertices[0].x = cx - x1;
    panel->vertices[0].y = cy - y1;
    panel->vertices[0].u = 0;
    panel->vertices[0].v = (u32)(s32)sh << 6;
    panel->vertices[1].x = cx - x1;
    panel->vertices[1].y = cy - y0;
    panel->vertices[1].u = 0;
    panel->vertices[1].v = 0;
    panel->vertices[2].x = cx - x0;
    panel->vertices[2].y = cy - y0;
    panel->vertices[2].u = (u32)(s32)sw << 6;
    panel->vertices[2].v = 0;
    panel->vertices[3].x = cx - x0;
    panel->vertices[3].y = cy - y1;
    panel->vertices[3].u = (u32)(s32)sw << 6;
    panel->vertices[3].v = (u32)(s32)sh << 6;
}


static __inline__ void removePanel(Panel *n) {
    Panel *next;
    Panel *prev;
    /* Keep the pointer to release across unlinking the node. */
    Panel *removed = n;
    if (n->content != 0) {
        resource_free(n->content);
    }
    next = n->link04;
    prev = n->link00;
    if (next != 0) {
        next->link00 = prev;
    }
    if (g_panel_list->link04 == n) {
        g_panel_list->link04 = next;
    } else {
        prev->link04 = n->link04;
    }
    g_panel_list->count--;
    if (removed != 0) {
        resource_free(removed);
    }
}

void func_0005a0f4(void)
{
    Panel *panel, *next;
    if (!g_panel_list || g_panel_list->fieldD2) {
        return;
    }
    panel = g_panel_list->link04;
    while (panel) {
        next = panel->link04;
        switch ((u16)panel->field28) {
        case 1:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 0;
                ALPHA_STEP = 32;
                FADE_TIME = 8;
                panel->field26 |= 1;
            }
            if (MOVE_TIME < 4) {
                if (FADE_TIME) {
                    panel->field18 = increaseAlpha(panel->field18, ALPHA_STEP);
                } else {
                    panel->field18 = 255;
                    panel->field28 = 0;
                }
                FADE_TIME--;
            }
            break;

        case 2:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 255;
                ALPHA_STEP = 32;
                FADE_TIME = 8;
            }
            if (FADE_TIME) {
                if (FADE_TIME == 4) {
                    panel->field26 |= 0x4001;
                }
                panel->field18 = decreaseAlpha(panel->field18, ALPHA_STEP);
            } else {
                panel->field18 = 0;
            }
            FADE_TIME--;
            break;

        case 3:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 255;
                SECOND_ALPHA = 0;
                ALPHA_STEP = 32;
                FADE_TIME = 14;
            }
            if (FADE_TIME) {
                if (FADE_TIME == 10) {
                    MOVE_TIME = 8;
                    panel->field26 |= 1;
                }
                panel->field18 = decreaseAlpha(panel->field18, ALPHA_STEP);
                if (FADE_TIME <= 10) {
                    SECOND_ALPHA = increaseAlpha(SECOND_ALPHA, ALPHA_STEP);
                }
            } else {
                CALLBACK(8) = CALLBACK(0x10);
                CALLBACK(0x10) = 0;
                panel->field18 = 255;
                panel->field28 = 0;
            }
            FADE_TIME--;
            break;

        case 4:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 255;
                SECOND_ALPHA = 0;
                ALPHA_STEP = 32;
                FADE_TIME = 8;
                panel->field26 |= 1;
            }
            if (MOVE_TIME < 4) {
                if (FADE_TIME) {
                    SECOND_ALPHA = increaseAlpha(SECOND_ALPHA, ALPHA_STEP);
                } else {
                    CALLBACK(8) = CALLBACK(0xC);
                    CALLBACK(0x10) = 0;
                    CALLBACK(0xC) = 0;
                    panel->field28 = 0;
                }
                FADE_TIME--;
            }
            break;

        case 5:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 255;
                SECOND_ALPHA = 255;
                ALPHA_STEP = 32;
                FADE_TIME = 14;
            }
            if (FADE_TIME) {
                if (FADE_TIME == 10) {
                    MOVE_TIME = 8;
                    panel->field26 |= 1;
                }
                SECOND_ALPHA = decreaseAlpha(SECOND_ALPHA, ALPHA_STEP);
            } else {
                CALLBACK(0x10) = 0;
                panel->field28 = 0;
            }
            FADE_TIME--;
            break;

        case 6:
            if (panel->field26 & 0x8000) {
                MOVE_TIME = 8;
                beginMotion(panel);
                panel->field18 = 0;
                SECOND_ALPHA = 255;
                ALPHA_STEP = 32;
                FADE_TIME = 14;
            }
            if (FADE_TIME) {
                if (FADE_TIME == 10) {
                    MOVE_TIME = 8;
                    panel->field26 |= 1;
                }
                SECOND_ALPHA = decreaseAlpha(SECOND_ALPHA, ALPHA_STEP);
                if (FADE_TIME < 8) {
                    panel->field18 = increaseAlpha(panel->field18, ALPHA_STEP);
                }
            } else {
                CALLBACK(0x10) = 0;
                panel->field28 = 0;
                panel->field26 &= ~2;
            }
            FADE_TIME--;
            break;
        }

        if (panel->field26) {
            if (panel->field26 & 1) {
                if (MOVE_TIME) {
                    MOTION->left += MOTION->dx0;
                    MOTION->top += MOTION->dy0;
                    MOTION->right += MOTION->dx1;
                    MOTION->bottom += MOTION->dy1;
                    panel->field2C = MOTION->left;
                    panel->field30 = MOTION->top;
                    panel->field34 = MOTION->right;
                    panel->field38 = MOTION->bottom;
                } else {
                    panel->field2C = panel->field3C;
                    panel->field30 = panel->field40;
                    panel->field34 = panel->field44;
                    panel->field38 = panel->field48;
                    panel->field26 &= ~1;
                }
                updateVertices(panel, panel->field2C, panel->field30, panel->field34, panel->field38);
            } else if (panel->field26 & 4) {
                updateVertices(panel, panel->field2C, panel->field30, panel->field34, panel->field38);
                panel->field26 &= ~4;
            }
            if (panel->field26 & 0x8000) {
                panel->field26 &= ~0x8000;
            }
            if (MOVE_TIME) {
                MOVE_TIME--;
            }
            if (panel->field26 == 0x4000) {
                removePanel(panel);
            }
        }
        panel = next;
    }
    g_panel_list->fieldD0++;
}
