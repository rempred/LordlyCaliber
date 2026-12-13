/* Authored sprite placement/motion. Native sprite records and pose sweeps stay
 * owned by the game; this adds an independent position trajectory afterwards.
 * Called by the existing scene pose-sweep call in func_002A0680. */
typedef struct SceneSprite {
    u8 pose[0x24];
    s32 x, y;
} SceneSprite;
typedef struct {
    CutsceneSceneManager *owner;
    SceneSprite *record;
    s32 from_x, from_y, to_x, to_y, duration, elapsed, last_x, last_y;
} LcSceneSpriteMotion;
extern LcSceneSpriteMotion lc_scene_sprite_motion[30];
void lc_original_scene_poses(void);

void lc_scene_sprite_cancel(int slot) {
    int i;
    for(i=0;i<30;i++) if(slot<0 || slot==i) {
        lc_scene_sprite_motion[i].record=0;
        lc_scene_sprite_motion[i].duration=0;
    }
}
static SceneSprite *lc_scene_sprite_record(int slot) {
    if(slot<0 || slot>=30 || !g_cutscene_scene_manager) return 0;
    return g_cutscene_scene_manager->edge_records[slot];
}
void lc_scene_sprite_command(u32 command,u32 value) {
    int slot=command&0xffff;
    u32 kind=command&0xffff0000U;
    SceneSprite *record=lc_scene_sprite_record(slot);
    LcSceneSpriteMotion *motion;
    if(!record) return;
    motion=&lc_scene_sprite_motion[slot];
    if(kind==0x4c500000U) {
        lc_scene_sprite_cancel(slot);
        record->x=(s32)value;
    } else if(kind==0x4c510000U) {
        lc_scene_sprite_cancel(slot);
        record->y=-(s32)value;
    } else if(kind==0x4c4d0000U) {
        motion->owner=g_cutscene_scene_manager;motion->record=record;
        motion->to_x=(s32)value;
        motion->duration=0;
    } else if(kind==0x4c4e0000U && motion->owner==g_cutscene_scene_manager && motion->record==record) {
        motion->to_y=-(s32)value;
    } else if(kind==0x4c540000U && motion->owner==g_cutscene_scene_manager && motion->record==record && value>0 && value<=1800) {
        motion->from_x=motion->last_x=record->x;
        motion->from_y=motion->last_y=record->y;
        motion->elapsed=0;motion->duration=value;
    }
}
int lc_scene_sprite_busy(int slot) {
    SceneSprite *record=lc_scene_sprite_record(slot);
    LcSceneSpriteMotion *motion;
    if(!record) return 0;
    motion=&lc_scene_sprite_motion[slot];
    return motion->owner==g_cutscene_scene_manager && motion->record==record && motion->duration>0;
}
void lc_scene_sprites_update(void) {
    int i,x,y;
    SceneSprite *record;
    LcSceneSpriteMotion *motion;
    lc_original_scene_poses();
    if(!g_cutscene_scene_manager || g_cutscene_scene_manager->field_1CB1) return;
    for(i=0;i<30;i++) {
        motion=&lc_scene_sprite_motion[i];
        if(!lc_scene_sprite_busy(i)) continue;
        record=lc_scene_sprite_record(i);
        ++motion->elapsed;
        x=motion->from_x+(motion->to_x-motion->from_x)*motion->elapsed/motion->duration;
        y=motion->from_y+(motion->to_y-motion->from_y)*motion->elapsed/motion->duration;
        record->x+=x-motion->last_x;
        record->y+=y-motion->last_y;
        motion->last_x=x;motion->last_y=y;
        if(motion->elapsed>=motion->duration)motion->duration=0;
    }
}
