#include "game/cold_boot_loader_79730.h"

extern u8 D_801A6890[][5];
int func_0007d960(int edge);
int func_0007d994(int node);

typedef struct {
    s32 distance[64];
    s32 previous[64];
    s32 path[64];
    u8 cost[40][40];
    u8 visited[64];
} LoaderRouteSearch;

void func_0007d450(u8 start, u8 end, u8 *route)
{
    LoaderRouteSearch search;
    u8 *out;
    s32 i, j, best;
    u8 from, to;
    s32 current;

    for (i = 0; i < 40; i++) {
        search.visited[i] = 0;
        search.distance[i] = 255;
        search.previous[i] = 255;
        for (j = 39; j >= 0; j--) search.cost[i][j] = 255;
    }
    for (i = 0; i < 31; i++) {
        u8 *row = D_801A6890[i];
        from = *row++;
        if ((u8)func_0007d994(from)) {
            for (j = 0; j < 4; j++) {
                to = *row++;
                if (to == 255) break;
                if ((u8)func_0007d994(to) &&
                    (u8)func_0007d960((u8)(func_0007dc08(from, to) > 0 ?
                        func_0007dc08(from, to) : -func_0007dc08(from, to)))) {
                    if (((u8)func_0007d994(to) == 2 && ((to != start) & (to != end))) ||
                        ((u8)func_0007d994(from) == 2 && ((from != start) & (from != end)))) {
                        search.cost[from][to] = 40;
                        search.cost[to][from] = 40;
                    } else {
                        search.cost[from][to] = 1;
                        search.cost[to][from] = 1;
                    }
                }
            }
        }
    }
    search.distance[start] = 1;
    current = start;
    do {
        i = current;
        search.visited[i] = 1;
        best = 255;
        for (j = 1; j < 40; j++) {
            if (!search.visited[j]) {
                if (search.cost[i][j] < 255 &&
                    search.distance[i] + search.cost[i][j] < search.distance[j]) {
                    search.distance[j] = search.distance[i] + search.cost[i][j];
                    search.previous[j] = i;
                }
                if (search.distance[j] < best) {
                    best = search.distance[j];
                    current = j;
                }
            }
        }
    } while (best < 255);
    out = route;
    i = 0;
    search.path[0] = end;
    if (search.distance[end] != 255) {
        do {
            i++;
            search.path[i] = search.previous[search.path[i - 1]];
        } while (search.path[i] != start);
        while (i >= 0) *out++ = search.path[i--];
    }
    *out = 0;
}
