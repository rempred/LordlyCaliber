#include "game/cutscene_panels.h"

#define STATE g_cutscene_panel_position_state
static inline u16 subject_key(PanelSubject *subject, s32 index) {
    return ((u16 *)(subject->pad00 + 0x14))[index];
}

void func_0028F918(u8 mode) {
    s32 slot, entry;
    if (mode == 1) {
        PanelSubject *focus;
        ((u8 *)STATE)[0x238] = 0;
        focus = STATE->subjects[STATE->field23D];
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (!subject) continue;
            focus->pad00[1] = 255;
            for (entry = 0; entry < focus->pad00[7]; entry++) {
                u16 key = subject_key(focus, entry);
                if (key & 0xF000) {
                    if (subject->pad00[0] == ((key >> 12) & 7)) {
                        subject->pad00[1] = 150;
                        break;
                    }
                } else if ((u16)subject->field2C == key) {
                    subject->pad00[1] = 150;
                    break;
                }
            }
            if (entry < focus->pad00[7]) continue;
            if (subject != focus) subject->pad00[1] = 60;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (!path) continue;
            for (entry = 0; entry < focus->pad00[7]; entry++) {
                if (slot == focus->pad00[8 + entry]) {
                    path[0x80] = 255;
                    break;
                }
            }
            if (entry >= focus->pad00[7]) path[0x80] = 0;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers = (u8 *)STATE->subjects[100 + slot];
            if (!area) break;
            if (focus->pad00[0] == area[8] && focus->pad00[0] != 0) {
                area[9] = 255;
                if (markers) markers[0x64] = 255;
            } else {
                for (entry = 0; entry < focus->pad00[7]; entry++) {
                    u16 key = subject_key(focus, entry);
                    if ((key & 0xF000) && area[8] == ((key >> 12) & 7)) {
                        area[9] = 255;
                        if (markers) markers[0x64] = 255;
                        break;
                    }
                }
                if (entry >= focus->pad00[7]) {
                    area[9] = 60;
                    if (markers) markers[0x64] = 60;
                }
            }
        }
    } else if (!mode) {
        ((u8 *)STATE)[0x238] = 0;
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (subject) subject->pad00[1] = 255;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (path) path[0x80] = 255;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers;
            if (!area) break;
            area[9] = 255;
            markers = (u8 *)STATE->subjects[100 + slot];
            if (markers) markers[0x64] = 255;
        }
    } else {
        ((u8 *)STATE)[0x238] = 1;
        for (slot = 0; slot < 50; slot++) {
            PanelSubject *subject = STATE->subjects[slot];
            if (subject) subject->pad00[1] = 60;
        }
        for (slot = 0; slot < 40; slot++) {
            u8 *path = (u8 *)STATE->subjects[50 + slot];
            if (path) path[0x80] = 0;
        }
        for (slot = 0; slot < 10; slot++) {
            u8 *area = (u8 *)STATE->subjects[90 + slot];
            u8 *markers;
            if (!area) break;
            area[9] = 60;
            markers = (u8 *)STATE->subjects[100 + slot];
            if (markers) markers[0x64] = 60;
        }
    }
}
