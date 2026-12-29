// The menu features of syan's Better UX for Bloodborne 1.09 (bbport). Compiled to a flat blob that replaces code the game
// never runs (see game.ld); build.py turns it into patches, one for each feature, that can be switched on one by one.
//  1. HUD: a small preview of the next quick item, right of the current one.
//  2. Holding "next item" goes back to the first quick item.
//  3. Inventory: "Discard Selected" marks several items and discards them together.
//  4. Inventory: a first tab "Recent Items", the last things picked up, newest at the top; kept in the save.
// Every one of them brings this whole blob, so any mix of them writes the same bytes; what a feature alone adds are its
// hooks (build.py) and its mark in switches[], for the code that several features go through.
#pragma GCC visibility push(hidden)                        // everything by distance: the image can load anywhere
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long u64; typedef int i32;
#define AT(p, o, T) (*(T *)((u8 *)(p) + (o)))
#include "switches.h"

typedef struct { u64 q[7]; } Image;                       // picture of an item: movie frame, rectangle, texture
typedef struct { const u16 *raw; u64 string[6]; u64 flag; } Text; // raw wins over the string
typedef struct { void **vt; void *arg; u64 pad[2]; void *self; u64 pad2; } Function; // std::function, inline storage
typedef struct { u8 b[0x60]; } Clip;                      // reference to a movie clip
typedef struct { void **vt; u8 item[0x78]; i32 count; u32 pad[3]; } Mark; // the game's own discard callback object

// ---- the game (image offsets in game.ld) ----
extern u8 g_GameData[], g_ListDirty[], g_NextSound[], g_NextFlagA[], g_NextFlagB[], g_DiscardVt[];
void  g_WidgetUpdate(void *widget, void *data);
void *g_PlayerHudCtor(void *hud, void *clip);
void  g_Child(Clip *out, void *parent, const char *path, ...);
void  g_SetImage(void **clip, Image image);
void  g_ItemOfHandle(void *ref);
void  g_GoodsVariant(u32 *out, u32 *id);
void  g_ItemImage(Image *out, u32 *id, int male);
int   g_KeyPressed(void *pad, int key);
void  g_RowDraw(void *item, void *clip);
void  g_ItemCopy(void *dst, void *src);
i32   g_Discard(void *item, i32 count, int log);
void  g_DiscardDialog(void **out, void *host, void *item);
void  g_GoodsRow(void *ref, u32 id);
int   g_DiscardGrey(void *callback);                     // is the popup's Discard greyed out (reads the item at +8)
i32   g_GemCount(void *gems);
void  g_Text(Text *out, int file, int id);
void *g_AddLine(void *list, Text *texts, Function *f, u64 zero);
void  g_Job(void **out, Function *f, int result);
void  g_YesNo(void **out, void *host, Text *text);
void  g_Chain(void **out, void **dialog, void **job);
void  g_SquareButton(void *out, Text *label);
void  g_AddButton(void *page, void *button, Function *action, Function *enabled);
void *g_New(u64 size);
void  g_SortList(void **out, void **in, i32 key, int rising);  // a tab's items in order
void  g_SortValue(void *out, void *item, i32 key);             // one item's value for that
void  g_TabTitle(Text *out, void *tab);
int   g_SaveSlot(void *saves, u8 *slot, i32 size, i32 *used);
void  g_Delete(void *p);
// first instructions of hooked functions, then the rest of them (stubs.s)
void  o_ItemPopup(void **out, void *self, void *ctx, void *item, u64 x);
int   o_DisplayEnabled(void *self);
void  o_ReturnAction(void *self);
int   o_LoadSlot(void *saves, u8 *slot, i32 size);

// ---- state (zero at start; the unused end of the data segment) ----
#define MAX_MARKS 320
#define RECENT 100
static struct {
    u32 shown;            // preview: item id shown, 1 = nothing, 0 = not set since the HUD was built
    u32 have_x; double status_x;
    float held; u32 armed;
    u32 mode, count; void *page; Mark *pending;
    void *vt[5][8];
    u16 question[96], label[32];
    Mark *marks[MAX_MARKS];
    void *tab_vt[8];
    u32 time, recent_count, recent[RECENT];               // handles of the last items picked up, newest first
} S;

static void *player(void) { void *g = *(void **)g_GameData; return g ? AT(g, 8, void *) : 0; }

// ---- 1. next item preview ----
#define SLOTS 6
#define QUICK 0x3d0                                       // quick bar in the player's data
static i32 slot(u8 *q, int i) { return AT(q, 0x1c + 8 * i, i32); }

static i32 next_slot(u8 *q) {
    i32 now = AT(q, 0x48, i32);
    if (now == -1) return -1;
    int at = 0;
    while (at < SLOTS && slot(q, at) != now) ++at;
    if (at == SLOTS) return -1;
    for (int k = 1; k < SLOTS; ++k) {
        i32 s = slot(q, (at + k) % SLOTS);
        if (s != -1 && s != now) return s;
    }
    return -1;
}

static u32 *inventory(u8 *p, u32 i) {                     // {handle, item id, count, order}
    if (i >= AT(p, 0x3b0, u32) + 1) return 0;
    u32 keys = AT(p, 0x34c, u32);
    u32 *e = i < keys ? AT(p, 0x380, u32 *) + 4ul * i : AT(p, 0x370, u32 *) + 4ul * (i - keys);
    return e && e[0] ? e : 0;
}

static void drop(Clip *c) {
    if (AT(c, 0x48, u32) & 0x40) {
        void **o = AT(c, 0x40, void **);
        ((void (*)(void *, void *, u64))(*(void ***)o)[3])(o, c->b + 0x30, AT(c, 0x50, u64));
        AT(c, 0x40, u64) = 0;
    }
    AT(c, 0x48, u32) = 0;
}
static int is_clip(Clip *c) { return (AT(c, 0x48, u32) & 0x8f) == 10; }

#define PREVIEW_X 134.65                                  // build.py places the preview 4000 further left, out of sight
static void place_clip(Clip *c, double x, double y, double scale) { // x alone (scale 0), or the whole place
    double info[32];
    for (int i = 0; i < 32; ++i) info[i] = 0;
    info[0] = x; info[1] = y; info[3] = info[4] = scale;
    AT(info, 0xd4, u16) = scale > 0 ? 0x1b : 1;           // x, y, x scale, y scale
    void **o = AT(c, 0x40, void **);
    ((void (*)(void *, u64, void *))(*(void ***)o)[0xe8 / 8])(o, AT(c, 0x50, u64), info);
}
static void get_place(Clip *c, double *info) {
    void **o = AT(c, 0x40, void **);
    for (int i = 0; i < 32; ++i) info[i] = 0;
    ((void (*)(void *, u64, void *))(*(void ***)o)[0xe0 / 8])(o, AT(c, 0x50, u64), info);
}
static void move_status(void *root, int aside) {          // the status effect icons make room
    Clip c; double info[32];
    g_Child(&c, root, "PlayerHUD/SpEffect");
    if (is_clip(&c)) {
        if (!S.have_x) { get_place(&c, info); S.status_x = info[0]; S.have_x = 1; }
        place_clip(&c, S.status_x + (aside ? 44.0 : 0.0), 0, 0);
    }
    drop(&c);
}

void hud_active(void *widget, void *data, void *root) {
    g_WidgetUpdate(widget, data);
    u8 *p = player();
    u32 id = 1;
    if (p) {
        i32 s = next_slot(p + QUICK);
        u32 *e = s >= 0 ? inventory(p, s) : 0;
        if (e) {
            struct { u32 handle, z; u64 ins; i32 id, z2; } r = {e[0], 0, 0, -1, 0};
            g_ItemOfHandle(&r);
            if (r.id != -1) { u32 a = (r.id & 0xfffffff) | 0x40000000; g_GoodsVariant(&id, &a); }
        }
    }
    if (id == S.shown) return;
    Clip c;
    g_Child(&c, root, "PlayerHUD/NextItem");
    int there = is_clip(&c);
    if (there) { place_clip(&c, PREVIEW_X, 0, 0); ((void (*)(void *, int))(*(void ***)&c)[1])(&c, id != 1); }
    drop(&c);
    if (there) {
        move_status(root, id != 1);
        if (id != 1) {
            Image im; void *cp = &c; u32 a = id;
            g_ItemImage(&im, &a, AT(p, 0xca, u8) != 0);
            g_Child(&c, root, "PlayerHUD/NextItem/ItemIcon/IconImage");
            if (is_clip(&c)) g_SetImage(&cp, im);
            drop(&c);
        }
    }
    S.shown = id;
}

void *hud_built(void *hud, void *clip) { S.shown = 0; S.have_x = 0; return g_PlayerHudCtor(hud, clip); }

// ---- 2. hold to go back to the first item ----
static void end_mode(void);

int next_pressed(void *pad, int key, float dt) {          // every frame of play with the HUD's controls live
    if (S.mode || S.pending) end_mode();                  // nothing of the menus outlives them
    int now = g_KeyPressed(pad, key);
    if (!ON(FIRST_ITEM)) return now;
    u32 *bits = AT(AT(AT(pad, 0x10, void *), 8, void *), 0x58, u32 *);
    int down = bits[312 / 32] >> (312 % 32) & 1;          // D-pad down
    if (now & 1) { S.armed = 1; S.held = 0; }
    else if (!down) S.armed = 0;
    else if (S.armed && (S.held += dt) >= 0.45f) {
        S.armed = 0;
        u8 *p = player();
        if (p) for (int i = 0; i < SLOTS; ++i) {
            i32 s = slot(p + QUICK, i);
            if (s == -1) continue;
            if (AT(p, QUICK + 0x48, i32) != s) {
                AT(p, QUICK + 0x48, i32) = s;
                *g_NextSound = *g_NextFlagA = *g_NextFlagB = 1; // as after a press
            }
            break;
        }
    }
    return now;
}

// ---- 3. discard selected ----
static void unref(void **r) {
    i32 *o = *r;
    if (o && __atomic_fetch_sub(o + 2, 1, __ATOMIC_ACQ_REL) == 1) ((void (*)(void *))(*(void ***)o)[0])(o);
    *r = 0;
}
static void free_mark(Mark *m) { ((void (*)(void *, int))m->vt[4])(m, 1); }
static u32 id_of(void *item) { return AT(item, 0x4c, u32); }
static i32 index_of(void *item) { return AT(item, 0x48, i32); }

static int find(void *item) {
    for (u32 i = 0; i < S.count; ++i)
        if (index_of(S.marks[i]->item) == index_of(item) && id_of(S.marks[i]->item) == id_of(item)) return i;
    return -1;
}
static int discardable(void *item) {
    return index_of(item) >= 0 && id_of(item) != ~0u && !(g_DiscardGrey((u8 *)item - 8) & 1);
}
static int has_reason(void *item) {                       // equipped, or an item that can never be discarded
    if (AT(item, 2, u8) & 1) return 1;
    if ((id_of(item) & 0xf0000000) != 0x40000000) return 0;
    struct { i32 id, z; u8 *row; } r = {-1, 0, 0};
    g_GoodsRow(&r, id_of(item) & 0xfffffff);
    return r.row && !(AT(r.row, 0x42, u32) & 0x8000000);
}
static Mark *new_mark(void *item) {
    Mark *m = g_New(sizeof(Mark));
    if (m) { m->vt = (void **)g_DiscardVt; g_ItemCopy(m->item, item); m->count = 1; }
    return m;
}
static u16 *put(u16 *o, const u16 *s) { while (*s) *o++ = *s++; return o; }
static u16 *put_number(u16 *o, u32 n) {
    u32 d = 1;
    while (n / d >= 10) d *= 10;
    for (; d; d /= 10) *o++ = u'0' + n / d % 10;
    return o;
}
static void changed(void) {                               // the button's label carries the count; the list is redrawn
    u16 *o = put(put_number(put(S.label, u"Discard Selected ("), S.count), u")");
    *o = 0;
    *g_ListDirty = 1;
}
static void end_mode(void) {
    while (S.count) free_mark(S.marks[--S.count]);
    if (S.pending) { free_mark(S.pending); S.pending = 0; }
    S.mode = 0; S.page = 0; changed();
}

// std::function objects of our own: {vtable, argument}
static void *f_clone(void **self, void **to) { if (!to) to = g_New(16); if (to) { to[0] = self[0]; to[1] = self[1]; } return to; }
static void f_destroy(void *self, int heap) { if (heap & 1) g_Delete(self); }
static void f_nothing(void) {}
static u64 f_zero(void) { return 0; }
static void f_free(void *self) { g_Delete(self); }
static void *f_target(u8 *self) { return self + 8; }
enum { LINE, START, CONFIRM, MARKING, DISCARD };         // one table each: a waiting dialog keeps its own
static void make_in(void **v, Function *f, void *op, void *arg) {
    v[0] = v[1] = f_clone; v[2] = op; v[3] = f_zero; v[4] = f_destroy; v[5] = f_nothing; v[6] = f_free; v[7] = f_target;
    f->vt = v; f->arg = arg; f->self = f;
}
static void make(Function *f, int n, void *op, void *arg) { make_in(S.vt[n], f, op, arg); }

static void op_start(void **self) {                       // the popup closes: marking begins with its item
    Mark *m = S.pending; S.pending = 0;
    end_mode();
    S.mode = 1; S.page = self[1];
    if (m && discardable(m->item)) S.marks[S.count++] = m; else if (m) free_mark(m);
    changed();
}
static void op_line(void **out, void **self, void *dialog) { Function f; make(&f, START, op_start, self[1]); g_Job(out, &f, 2); }

const u16 line_text[] = u"Discard Selected";              // also how the popup knows the line (s_decide)
void *popup_line(void *list, void *page, void *item) {    // after the popup's Discard line
    if (S.pending) free_mark(S.pending);
    S.pending = new_mark(item);
    Text t[2]; Function f;
    g_Text(&t[0], 200, 102011); g_Text(&t[1], 201, 102011);
    t[0].raw = line_text; t[1].raw = u"Mark several items, then discard them all at once.";
    make(&f, LINE, op_line, page);
    return g_AddLine(list, t, &f, 0);
}

void item_popup(void **out, void **self, void *ctx, void *item, u64 x) { // an item was chosen in the inventory
    if (!S.mode || self[1] != S.page) { o_ItemPopup(out, self, ctx, item, x); return; }
    int i = find(item);
    if (i >= 0) { free_mark(S.marks[i]); S.marks[i] = S.marks[--S.count]; }
    else if (!discardable(item)) {                        // the game's own message says why not
        if (has_reason(item)) g_DiscardDialog(out, (u8 *)S.page + 0x48, item); else *out = 0;
        return;
    }
    else if (S.count < MAX_MARKS) { Mark *m = new_mark(item); if (m) S.marks[S.count++] = m; }
    changed();
    *out = 0;
}

static void op_discard(void **self) {
    u8 *p = player();
    for (u32 i = 0; p && i < S.count; ++i) {
        void *item = S.marks[i]->item;
        u32 *e = inventory(p, index_of(item));
        if (e && e[0] == AT(item, 0x70, u32) && e[1] == id_of(item)) g_Discard(item, 0x7fffffff, 1); // the whole stack, if it is still the marked one
    }
    end_mode();
}
static void op_confirm(void **self) {                     // Square while marking
    u8 *page = self[1];
    if (!S.count || AT(page, 0x40, u64) >= 4) return;
    u32 gems = 0;
    for (u32 i = 0; i < S.count; ++i) { void *g = AT(S.marks[i]->item, 0x60, void *); if (g && g_GemCount(g) > 0) gems = 1; }
    u16 *o = put(S.question, S.count == 1 ? u"Discard the selected item?" : u"Discard ");
    if (S.count > 1) o = put(put_number(o, S.count), u" selected items?");
    o = put(o, gems ? u"\nFused blood gems will be lost." : u"\nStacks are discarded in full.");
    *o = 0;
    Text t; Function f; void *dialog = 0, *job = 0, *both = 0;
    g_Text(&t, 204, 102001);
    t.raw = S.question;
    g_YesNo(&dialog, page + 0x48, &t);
    make(&f, DISCARD, op_discard, page);
    g_Job(&job, &f, 2);
    g_Chain(&both, &dialog, &job);
    unref(&dialog); unref(&job);
    if (both) { u64 n = AT(page, 0x40, u64)++; AT(page, 0x18 + 8 * n, void *) = both; } // the page's dialog queue
}
static int op_marking(void **self) { return S.mode && S.page == self[1]; }

// ---- 4. recent items ----
// The inventory keeps no order of its own (an entry's last field is the item's sort number and its place), so what
// is picked up is written down here: the handles, one per stack or piece of gear. The save keeps the list too, in the
// last 1024 bytes of the character's slot: the game's own data ends far before and it never looks there. Gear gets
// new handles with every load, its place in the inventory stays: the save has the places.
enum { TAB_SIZE = 0x150, TAB_COUNT = 0x1e40, SORT_RECENT = 0x7ec3, SLOT_SIZE = 0x140000, KEPT_SIZE = 1024, KEPT_MAGIC = 0x32524d42 };
#define TAB_FRAME 61                                      // the picture movies.c adds to the tabs; tells our tab from the others
#define TABS_FIT 0.9                                      // ten tabs in the room of nine
typedef struct { u32 magic, count, sum, spare; struct { i32 place; u32 id; } item[RECENT]; } Kept;

static u8 *tabs_of(void *model) { return (u8 *)(((u64)model + 15) & ~15ul); }
static int is_recent(void *tab) { return AT(tab, 8, i32) == TAB_FRAME; }
static int rank(u32 handle) {
    for (u32 i = 0; i < S.recent_count; ++i) if (S.recent[i] == handle) return i;
    return -1;
}
static void same_character(void) {                        // a new game starts its clock, and this list, at zero
    void *g = *(void **)g_GameData;
    if (!g) return;
    u32 now = AT(g, 0x94, u32);
    if (now < S.time) S.recent_count = 0;
    S.time = now;
}
static int still_held(int forget) {                       // how many of them are in the inventory; forget the rest
    u8 *p = player(), held[RECENT]; u32 n = 0;
    for (u32 i = 0; i < RECENT; ++i) held[i] = 0;
    for (u32 i = 0, end = p ? AT(p, 0x3b0, u32) + 1 : 0; i < end; ++i) {
        u32 *e = inventory(p, i); int r = e ? rank(e[0]) : -1;
        if (r >= 0 && !held[r]) { held[r] = 1; ++n; }
    }
    if (forget) {
        u32 k = 0;
        for (u32 i = 0; i < S.recent_count; ++i) if (held[i]) S.recent[k++] = S.recent[i];
        S.recent_count = k;
    }
    return n;
}
void picked_up(i32 index) {                               // the game put an item into the inventory at this place
    u8 *p = player();
    u32 *e = p && index >= 0 ? inventory(p, index) : 0;
    if (!e) return;
    same_character();
    u32 handle = e[0]; int i = rank(handle);
    if (i < 0) {
        if (S.recent_count == RECENT) still_held(1);
        i = S.recent_count < RECENT ? (int)S.recent_count++ : RECENT - 1;
    }
    for (; i > 0; --i) S.recent[i] = S.recent[i - 1];
    S.recent[0] = handle;
}

static u64 op_recent(void **self, i32 *index) {           // which items our tab shows
    u8 *p = player();
    u32 *e = p && *index >= 0 ? inventory(p, *index) : 0;
    return e && rank(e[0]) >= 0;
}
void add_tab(u8 *model) {                                 // the inventory is about to list its nine tabs: ours goes first
    same_character();
    if (AT(model, TAB_COUNT, u64) || !still_held(0)) return;
    u8 *t = tabs_of(model);
    for (int i = 0; i < TAB_SIZE; i += 8) AT(t, i, u64) = 0;
    AT(t, 0, i32) = 1; AT(t, 8, i32) = TAB_FRAME;         // of the consumables' kind, with the plain rows
    AT(t, 0x44, i32) = AT(t, 0x48, i32) = AT(t, 0x4c, i32) = -1;
    AT(t, 0x50, i32) = 1; AT(t, 0x54, i32) = 13;          // every category the other tabs show
    make_in(S.tab_vt, (Function *)(t + 0x120), op_recent, 0);
    AT(model, TAB_COUNT, u64) = 1;
}
void tab_title(Text *out, void *tab) { g_TabTitle(out, tab); if (is_recent(tab)) out->raw = u"Recent Items"; }
void *tab_for(void *tab, void *model, i32 category) {     // the details of an item in our tab are its usual tab's
    if (!is_recent(tab)) return tab;
    u8 *t = tabs_of(model);
    for (u64 i = 1; i < AT(model, TAB_COUNT, u64); ++i)
        if (category >= AT(t, i * TAB_SIZE + 0x50, i32) && category < AT(t, i * TAB_SIZE + 0x54, i32)) return t + i * TAB_SIZE;
    return tab;
}
void sort_list(void **out, void **in, i32 key, int rising, void *tab) {
    if (is_recent(tab)) { key = SORT_RECENT; rising = 0; }
    g_SortList(out, in, key, rising);
}
void sort_value(u8 *out, void *item, i32 key) {
    if (key != SORT_RECENT) { g_SortValue(out, item, key); return; }
    AT(out, 0x10, i32) = RECENT - rank(AT(item, 0x70, u32)); // the highest first
    out[0x14] = 1;                                        // a whole number
    AT(out, 0x40, u64) = 7;                               // its text: empty, nothing to free
}
static void fit_tabs(u8 *page) {
    Clip c; double info[32];
    if (!is_recent(tabs_of(AT(page, 0xad0, void *)))) return;
    g_Child(&c, page + 0xa70, "ItemCategory/Item_0_9");
    int tenth = is_clip(&c);
    drop(&c);
    if (!tenth) return;                                   // another mod's movie: the row scrolls instead
    g_Child(&c, page + 0xa70, "ItemCategory");
    if (is_clip(&c)) {
        get_place(&c, info);
        if (info[3] > 99) place_clip(&c, info[0] + 89.8 * (1 - TABS_FIT), info[1] + 40 * (1 - TABS_FIT), 100 * TABS_FIT);
    }
    drop(&c);
}

static u32 sum_of(const Kept *k) {
    u32 s = k->count;
    for (u32 i = 0; i < k->count; ++i) s = (s * 31 + k->item[i].place) * 31 + k->item[i].id;
    return s;
}
static void to_places(Kept *k) {                          // the list as places in the inventory
    u8 *p = player(); u32 n = 0;
    for (u32 i = 0; i < RECENT; ++i) k->item[i].place = -1;
    for (u32 i = 0, end = p ? AT(p, 0x3b0, u32) + 1 : 0; i < end; ++i) {
        u32 *e = inventory(p, i); int r = e ? rank(e[0]) : -1;
        if (r >= 0) { k->item[r].place = i; k->item[r].id = e[1]; }
    }
    for (u32 i = 0; i < S.recent_count; ++i)
        if (k->item[i].place >= 0) { k->item[n].place = k->item[i].place; k->item[n].id = k->item[i].id; ++n; }
    k->count = n; k->sum = sum_of(k); k->magic = KEPT_MAGIC;
}
static void from_places(const Kept *k) {
    u8 *p = player();
    S.recent_count = 0;
    for (u32 i = 0; p && i < k->count; ++i) {
        u32 *e = inventory(p, k->item[i].place);
        if (e && e[1] == k->item[i].id && rank(e[0]) < 0) S.recent[S.recent_count++] = e[0];
    }
}
int save_slot(void *saves, u8 *slot, i32 size, i32 *used) { // the character is written out for the save file
    i32 end = 0;
    int ok = g_SaveSlot(saves, slot, size, &end);
    if (used) *used = end;
    if ((ok & 1) && size == SLOT_SIZE && end > 0 && end <= SLOT_SIZE - KEPT_SIZE) {
        Kept *k = (Kept *)(slot + SLOT_SIZE - KEPT_SIZE);
        for (int i = 0; i < KEPT_SIZE; i += 4) AT(k, i, u32) = 0;
        same_character();
        to_places(k);
    }
    return ok;
}
int load_slot(void *saves, u8 *slot, i32 size) {          // a character is read: from a file, or a copy the game kept in memory (shorter)
    Kept k, *f = (Kept *)(slot + SLOT_SIZE - KEPT_SIZE);
    if (size != SLOT_SIZE) to_places(&k);
    else {
        k.count = S.recent_count = S.time = 0;
        if (f->magic == KEPT_MAGIC && f->count <= RECENT && f->sum == sum_of(f))
            for (; k.count < f->count; ++k.count) { k.item[k.count].place = f->item[k.count].place; k.item[k.count].id = f->item[k.count].id; }
    }
    int ok = o_LoadSlot(saves, slot, size);
    from_places(&k);
    return ok;
}

static void add_confirm(void *page) {                     // the button that discards what is marked
    u64 mine[0x18]; Text t; Function a, e;
    if (S.mode) end_mode();                               // a new page
    g_Text(&t, 200, 102011); t.raw = S.label;
    g_SquareButton(mine, &t);
    make(&a, CONFIRM, op_confirm, page); make(&e, MARKING, op_marking, page);
    g_AddButton(page, mine, &a, &e);
    void **k = (void **)mine[4];                          // the button's key test and its two strings
    if (k) ((void (*)(void *, int))(*(void ***)k)[4])(k, (void *)k != (void *)mine);
    for (int s = 0x38; s <= 0x78; s += 0x40)
        if (AT(mine, s + 0x28, u64) >= 8) { void **al = AT(mine, s + 0x30, void **); ((void (*)(void *, void *))(*(void ***)al)[0x70 / 8])(al, AT(mine, s + 0x10, void *)); }
}
void page_button(void *page, void *button, Function *action, Function *enabled) { // the page adds its Display button
    if (ON(RECENT_ITEMS)) fit_tabs(page);
    if (ON(DISCARD_SELECTED)) add_confirm(page);
    g_AddButton(page, button, action, enabled);
}
int display_enabled(void **self) { return S.mode && S.page == self[1] ? 0 : o_DisplayEnabled(self); }
void return_action(void **self) { if (S.mode && S.page == self[1]) end_mode(); else o_ReturnAction(self); }

static int plain_row(void *row, const char *part, int shown) { // a part of a row, shown or not; is there one
    Clip c;
    g_Child(&c, row, part);
    int there = is_clip(&c);
    if (there) ((void (*)(void *, int))(*(void ***)&c)[1])(&c, shown);
    drop(&c);
    return there;
}
static void mark_row(void *item, void *clip) {
    u8 *flags = (u8 *)item + 2;                           // bit 2: the row's "Selected" mark, whose picture movies.c adds
    if (S.mode && find(item) >= 0) {
        Clip c;
        *flags |= 4;
        g_Child(&c, clip, "Selected");                     // each list places the empty mark elsewhere: over the whole row
        if (is_clip(&c)) place_clip(&c, 0, 0, 100);
        drop(&c);
    } else *flags &= ~4;
}
void row_draw(void *item, void *clip) {
    // Only our tab draws gear in plain rows. The game fills in what a kind of item has and leaves the rest of the row
    // as the last item left it: gear has numbers but no description, a gem not even a second number.
    int kind = id_of(item) >> 28, plain = ON(RECENT_ITEMS) && plain_row(clip, "Param_0_T", 1);
    if (plain) plain_row(clip, "Param_1", 1);
    if (ON(DISCARD_SELECTED)) mark_row(item, clip);
    g_RowDraw(item, clip);
    if (plain && kind != 4) plain_row(clip, "Param_0_T", 0);
    if (plain && kind == 8) plain_row(clip, "Param_1", 0);
}
