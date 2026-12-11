typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef float f32;
typedef struct {
    f32 persp[5];
    f32 eye[3];
    f32 at[3];
    f32 up[3];
    s32 rest[8];
} Camera;
typedef struct {
    u32 w0;
    u32 w1;
} Gfx;
typedef struct {
    void *p0;
    void *p1;
    u8 (*mtx)[0x40];
} FbSet;
typedef struct {
    Camera *cam;
    Camera *saved;
} CamSave;
typedef struct {
    void *image;
} TexRef;
typedef struct {
    s16 unk00;
    CamSave cs;
    TexRef tex;
    s16 unk10;
    s16 unk12;
    s16 unk14;
    s16 unk16;
    s16 unk18;
    f32 scaleX;
    f32 scaleY;
    u8 unk24[0xC];
    void *unk30;
    u8 unk34[6];
    s16 alpha;
    f32 unk3C;
    f32 unk40;
    u8 unk44[0x10];
} FadeCtx;
extern FbSet *g_active_frame_buffers;
extern Gfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;
extern u8 D_80216BF0[];
extern void *D_80216EE8[];
extern FadeCtx *D_80216BE0;
extern u16 D_80216F70;
void func_00028F60(f32 mf[4][4], f32 x, f32 y, f32 z);
void guTranslateF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void guMtxF2L(f32 mf[4][4], void *m);
void func_001A39D0(void);
void func_001A39D0(void) {
    FadeCtx *ctx = D_80216BE0;
    TexRef *tex = &ctx->tex;
    f32 mf[4][4];
    f32 scale[4][4];
    s16 i;
    if (!(D_80216F70 & 1)) {
        return;
    }
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xDE000000); _g->w1 = ((u32)D_80216BF0); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xFA000000); _g->w1 = (-1); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xFD100000); _g->w1 = ((u32)ctx->tex.image); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xE8000000); _g->w1 = (0); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF5000100); _g->w1 = (0x07000000); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xE6000000); _g->w1 = (0); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF0000000); _g->w1 = (0x073FC000); };
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xE7000000); _g->w1 = (0); };
    func_00028F60(scale, ctx->scaleX, ctx->scaleY, 0.0f);
    guTranslateF(mf, 160.0f, 120.0f, 0.0f);
    guMtxCatF(scale, mf, mf);
    guMtxF2L(mf, g_active_frame_buffers->mtx[gCardMatrixCount]);
    { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xDA380003); _g->w1 = ((u32)g_active_frame_buffers->mtx[gCardMatrixCount++] - 0x80000000); };
    for (i = 0; i < 4; i++) {
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xFD480087); _g->w1 = ((u32)tex->image + 0x200); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF5480A00); _g->w1 = (0x07000000); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xE6000000); _g->w1 = (0); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF4000000 | ((((i * 34) << 2) & 0xFFF) << 12)); _g->w1 = (0x0700007C | ((((i * 34 + 33) << 2) & 0xFFF) << 12)); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xE7000000); _g->w1 = (0); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF5480A00); _g->w1 = (0); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF2000000 | ((((i * 34) << 2) & 0xFFF) << 12)); _g->w1 = (((((i * 34 + 33) << 2) & 0xFFF) << 12) | 0x7C); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xF2000000); _g->w1 = (0x0008407C); };
        { Gfx *_g = gTitleCardDisplayListCursor++; _g->w0 = (0xDE000000); _g->w1 = ((u32)D_80216EE8[i]); };
    }
}
