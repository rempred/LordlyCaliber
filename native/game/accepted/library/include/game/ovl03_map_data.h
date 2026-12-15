#ifndef OB64_GAME_OVL03_MAP_DATA_H
#define OB64_GAME_OVL03_MAP_DATA_H

typedef struct {
    signed short x, y, z, flag, s, t;
    unsigned char color[4];
} Ovl03Vertex;

typedef struct {
    unsigned char firstColor[4];
    Ovl03Vertex remaining[3];
} Ovl03VertexColors;

typedef struct {
    unsigned char acol[4], acolc[4], col[4], colc[4];
    signed char dir[4];
} Ovl03Lights;

typedef struct {
    unsigned char delta;
    signed char triangle;
} Ovl03Crossing;

#endif
