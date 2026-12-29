// The menu movies are changed as the game loads them (no replaced files, so any other mod's movies work too):
// the HUD gets the clip NextItem, made of the active item's own background, frame and icon, and the rows of the
// item lists get a picture for their empty "Selected" mark. The inventory gets a tenth tab and one more tab picture,
// the game's own suitcase. movie_data.h (build.py) has the ready-made tags.
#pragma GCC visibility push(hidden)
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long u64;
#include "movie_data.h"
#include "switches.h"
extern void *g_Heap;                                      // Scaleform's memory
extern u8 g_MemoryFileVt[];
void g_MakeString(void *string, const char *text);
void g_Release(void *counted);
u64  g_ReadHeader(void *loader, void *file, void *a, void *b, void *c, u32 d);

typedef struct { const u8 *at, *body, *next; u32 code, size; } Tag;
enum { END, SHOW_FRAME, PLACE2 = 26, SPRITE = 39, PLACE3 = 70, MOVIE_NAME = 1000, TEXTURE = 1009, EXTRA = 1024 };

static u32 r16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 r32(const u8 *p) { return r16(p) | r16(p + 2) << 16; }
static int next(const u8 **p, const u8 *end, Tag *t) {
    const u8 *a = *p;
    if (end - a < 2) return 0;
    t->at = a; t->code = r16(a) >> 6; t->size = r16(a) & 63; t->body = a + 2;
    if (t->size == 63) { if (end - a < 6) return 0; t->size = r32(a + 2); t->body = a + 6; }
    if (t->size > (u64)(end - t->body)) return 0;
    *p = t->next = t->body + t->size;
    return 1;
}
static const u8 *first(const u8 *movie) { return movie + 8 + (5 + 4 * (movie[8] >> 3) + 7) / 8 + 4; } // frame size, rate, count
static int is_place(const Tag *t) { return (t->code == PLACE2 || t->code == PLACE3) && t->size >= 6; }
static u32 depth(const Tag *t) { return r16(t->body + 1 + (t->code == PLACE3)); }
static u32 character(const Tag *t) { return t->body[0] & 2 ? r16(t->body + 3 + (t->code == PLACE3)) : 0; }
static int named(const Tag *t, const char *name) {
    u32 n = 0;
    while (name[n]) ++n;
    if (!is_place(t) || !(t->body[0] & 0x20)) return 0;
    for (const u8 *p = t->body + 3; p + n < t->next; ++p) {
        u32 i = 0;
        while (i < n && p[i] == (u8)name[i]) ++i;
        u8 before = p[-1] | 32;
        if (i == n && !p[n] && !(before >= 'a' && before <= 'z') && p[-1] != '_') return 1;
    }
    return 0;
}
static int find_name(const u8 *p, const u8 *end, const char *name, Tag *t) {
    while (next(&p, end, t)) if (named(t, name) && character(t)) return 1;
    return 0;
}
static int find_sprite(const u8 *p, const u8 *end, u32 id, Tag *t) {
    while (next(&p, end, t)) if (t->code == SPRITE && t->size >= 4 && r16(t->body) == id) return 1;
    return 0;
}
static u8 *copy(u8 *o, const u8 *a, const u8 *end) { while (a < end) *o++ = *a++; return o; }
static u8 *w16(u8 *o, u32 v) { o[0] = v; o[1] = v >> 8; return o + 2; }
static u8 *w32(u8 *o, u32 v) { return w16(w16(o, v), v >> 16); }
static u8 *sprite(u8 *o, u32 size, u32 id, u32 frames) { return w16(w16(w32(w16(o, SPRITE << 6 | 63), size), id), frames); }

static u8 *hud(u8 *o, const u8 *m, const u8 *end) {
    Tag t, H, A, x; const u8 *p;
    if (!find_name(first(m), end, "PlayerHUD", &t) || !find_sprite(first(m), end, character(&t), &H)) return 0;
    if (find_name(H.body + 4, H.next, "NextItem", &x) || !find_name(H.body + 4, H.next, "ActiveItem", &t)) return 0;
    if (!find_sprite(first(m), end, character(&t), &A)) return 0;
    u32 inner = 0, icon = 0;
    for (p = A.body + 4; next(&p, A.next, &t) && t.code != SHOW_FRAME;)
        if (is_place(&t) && (depth(&t) == 1 || depth(&t) == 3 || named(&t, "ItemIcon"))) { inner += t.next - t.at; icon |= named(&t, "ItemIcon"); }
    if (!icon || inner > EXTRA / 2) return 0;
    o = copy(o, m, H.at);
    o = sprite(o, 4 + inner + 4, NEXT_ITEM, 1);
    for (p = A.body + 4; next(&p, A.next, &t) && t.code != SHOW_FRAME;)
        if (is_place(&t) && (depth(&t) == 1 || depth(&t) == 3 || named(&t, "ItemIcon"))) o = copy(o, t.at, t.next);
    o = w16(w16(o, SHOW_FRAME << 6), END);
    o = sprite(o, H.size + sizeof next_item_place, r16(H.body), r16(H.body + 2));
    for (p = H.body + 4; next(&p, H.next, &t) && t.code != SHOW_FRAME;) {}
    o = copy(o, H.body + 4, t.at);
    o = copy(o, next_item_place, next_item_place + sizeof next_item_place);
    o = copy(o, t.at, H.next);
    return copy(o, H.next, end);
}

static u8 *item_list(u8 *o, const u8 *m, const u8 *end) {
    Tag row, t, M; const u8 *p = first(m);
    while (next(&p, end, &t) && !is_place(&t)) {}          // the inventory's lists hold ItemList alone; other menus with such rows stay
    if (!named(&t, "ItemList")) return 0;
    p = first(m);
    while (next(&p, end, &row)) {
        const u8 *b = row.body + 4;
        if (row.code != SPRITE || row.size < 4 || !find_name(b, row.next, "ItemName", &t) || !find_name(b, row.next, "ItemIcon", &t)) continue;
        if (!find_name(b, row.next, "Selected", &t) || !find_sprite(first(m), end, character(&t), &M) || r16(M.body + 2) != 1) return 0;
        for (b = M.body + 4; next(&b, M.next, &t);) if (is_place(&t)) return 0;    // it has a picture
        o = copy(o, m, M.at);
        o = copy(o, mark_shape, mark_shape + sizeof mark_shape);
        o = sprite(o, 4 + sizeof mark_place + 4, r16(M.body), 1);
        o = copy(o, mark_place, mark_place + sizeof mark_place);
        o = w16(w16(o, SHOW_FRAME << 6), END);
        return copy(o, M.next, end);
    }
    return 0;
}

static int holds(const Tag *t, const char *text) {        // a text with its length before it
    u32 n = 0;
    while (text[n]) ++n;
    for (const u8 *p = t->body; p + 1 + n <= t->next; ++p) {
        u32 i = 0;
        while (i < n && p[1 + i] == (u8)text[i]) ++i;
        if (i == n && p[0] == n) return 1;
    }
    return 0;
}
static u8 *tabs(u8 *o, const u8 *m, const u8 *end) {
    Tag t, x, row, tab, last, show; const u8 *p = first(m); u32 texture = 0, cell; int inventory = 0;
    while (next(&p, end, &t)) {
        if (t.code == MOVIE_NAME && holds(&t, "inventory")) inventory = 1;
        if (t.code == TEXTURE && t.size > 2 && holds(&t, "MENU_Common_00100")) texture = r16(t.body);
    }
    if (!inventory || !texture || !find_name(first(m), end, "ItemCategory", &t) || !find_sprite(first(m), end, character(&t), &row)) return 0;
    if (!find_name(row.body + 4, row.next, "Item_0_8", &t) || find_name(row.body + 4, row.next, "Item_0_9", &x)) return 0;
    cell = character(&t);
    if (!find_sprite(first(m), end, cell, &tab) || tab.at >= row.at || r16(tab.body + 2) != TAB_FRAME - 1) return 0;
    for (p = tab.body + 4; ;) { if (!next(&p, tab.next, &last)) return 0; if (last.code == END) break; }
    for (p = row.body + 4; ;) { if (!next(&p, row.next, &show)) return 0; if (show.code == SHOW_FRAME) break; }
    o = copy(o, m, tab.at);
    u8 *shape = o;
    o = copy(o, suitcase_shape, suitcase_shape + sizeof suitcase_shape);
    w16(shape + SUITCASE_TEXTURE_AT, texture);
    o = sprite(o, tab.size + sizeof suitcase_place + 2, cell, TAB_FRAME);      // the tab's pictures are its frames: one more
    o = copy(o, tab.body + 4, last.at);
    o = copy(o, suitcase_place, suitcase_place + sizeof suitcase_place);
    o = w16(o, SHOW_FRAME << 6);
    o = copy(o, last.at, tab.next);
    o = copy(o, tab.next, row.at);
    o = sprite(o, row.size + sizeof tenth_tab, r16(row.body), r16(row.body + 2));
    o = copy(o, row.body + 4, show.at);
    u8 *tenth = o;
    o = copy(o, tenth_tab, tenth_tab + sizeof tenth_tab);
    w16(tenth + TENTH_CELL_AT, cell);
    o = copy(o, show.at, row.next);
    return copy(o, row.next, end);
}

u64 edit_movie(u8 *out, const u8 *m, u64 size) {          // out has size + EXTRA bytes; the new size
    const u8 *end = m + size; u8 *o = 0;
    if (size > 64 && m[0] == 'G' && m[1] == 'F' && m[2] == 'X') { // none of the three finds its place in another's movie
        if (ON(NEXT_PREVIEW)) o = hud(out, m, end);
        if (!o && ON(DISCARD_SELECTED)) o = item_list(out, m, end);
        if (!o && ON(RECENT_ITEMS)) o = tabs(out, m, end);
    }
    if (!o) { copy(out, m, end); return size; }
    w32(out + 4, o - out);
    return o - out;
}

// Scaleform opens every movie as a file object and reads its header first. There a movie that needs changes is
// replaced by Scaleform's own kind of file in memory, holding the changed movie right behind the object: the game
// frees both together, as any such file.
typedef struct { void **vt; int refs, pad; u64 name; u8 *data; int size, at; u8 valid, pad2[7]; } MemoryFile; // 0x30 bytes
#define CALL(o, slot, type) ((type)(*(void ***)(o))[(slot) / 8])

static MemoryFile *changed_movie(void *file) {
    int size = CALL(file, 0x38, int (*)(void *))(file);
    if (size < 64 || size > 1 << 20 || CALL(file, 0x28, int (*)(void *))(file)) return 0;
    u8 *room = CALL(g_Heap, 0x50, u8 *(*)(void *, u64, void *))(g_Heap, sizeof(MemoryFile) + 2ul * size + EXTRA, 0);
    if (!room) return 0;
    u8 *out = room + sizeof(MemoryFile), *in = out + size + EXTRA;
    int got = 0, n;
    while (got < size && (n = CALL(file, 0x58, int (*)(void *, void *, int))(file, in + got, size - got)) > 0) got += n;
    u64 now = got == size ? edit_movie(out, in, size) : (u64)size;
    if (now == (u64)size) {                               // nothing to change: the game goes on with its own file
        CALL(g_Heap, 0x68, void (*)(void *, void *))(g_Heap, room);
        CALL(file, 0x78, int (*)(void *, int, int))(file, 0, 0);
        return 0;
    }
    MemoryFile *m = (MemoryFile *)room;
    m->vt = (void **)(g_MemoryFileVt + 0x10); m->refs = 1; m->pad = 0;
    g_MakeString(&m->name, "BetterUX");
    m->data = out; m->size = now; m->at = 0; m->valid = 1;
    return m;
}

u64 read_header(void *loader, void *file, void *a, void *b, void *c, u32 d) {
    MemoryFile *m = file ? changed_movie(file) : 0;
    u64 ok = g_ReadHeader(loader, m ? m : file, a, b, c, d);
    if (m) g_Release(m);                                  // the loader holds it from here on
    return ok;
}
