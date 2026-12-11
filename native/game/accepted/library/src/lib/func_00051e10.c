typedef unsigned char u8;
typedef unsigned short u16;
void *func_000016C4(void *ptr);
typedef struct Node {
    struct Node *prev;
    struct Node *next;
    u8 unk08[0xE];
    u16 id;
} Node;
extern Node *g_panel_list;
void func_00051e10(void) {
    Node *n;
    Node *t;
    Node *h;
    if (g_panel_list == ((void *)0)) {
        return;
    }
    n = g_panel_list->next;
    while (n != ((void *)0)) {
        t = n;
        if ((*(void * *)((u8 *)(n) + (0xD0))) != ((void *)0)) {
            func_000016C4((*(void * *)((u8 *)(n) + (0xD0))));
        }
        n = n->next;
        func_000016C4(t);
    }
    func_000016C4((*(void * *)((u8 *)(g_panel_list) + (0xCC))));
    func_000016C4((*(void * *)((u8 *)(g_panel_list) + (0xC8))));
    h = g_panel_list;
    (*(u16 *)((u8 *)(h) + (0))) = 0;
    h->next = ((void *)0);
    func_000016C4(h);
    g_panel_list = ((void *)0);
}
