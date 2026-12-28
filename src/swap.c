/*
 * swap.c - the collection of GlowIcons, the icons to replace, and what to
 * do with them.
 *
 * Before an icon is written, the old file goes into IconSwapGlow.undo<n> in
 * the directory that was fixed (one file per replacement run), so a run can
 * be taken back, also after a crash in the middle.  Format, big endian:
 *   "ISU1", then for every icon: UWORD path length, path (relative),
 *   ULONG size, the old file, ULONG CRC-32 of the new file, ULONG CRC-32
 *   of this record so far.
 * After swap_tidy it is "ISU2": then only the positions go back.
 */
#include "iconswapglow.h"
#include "locale_support.h"

struct Block { struct Block *next; ULONG used; char mem[8000]; };

static char *keep(struct Block **chain, const char *str)
{
    ULONG l = strlen(str) + 1;
    struct Block *b = *chain;
    if (!b || b->used + l > sizeof(b->mem)) {
        b = (struct Block *)mem_alloc(sizeof(struct Block));
        if (!b) return NULL;
        b->next = *chain;
        *chain = b;
    }
    memcpy(b->mem + b->used, str, l);
    b->used += l;
    return b->mem + b->used - l;
}

static BOOL grow(void ***list, ULONG n, ULONG *room)
{
    void **p;
    ULONG want = *room ? *room * 2 : 128;
    if (n < *room) return TRUE;
    p = (void **)mem_alloc(want * sizeof(void *));
    if (!p) return FALSE;
    if (*list) { memcpy(p, *list, n * sizeof(void *)); mem_free(*list); }
    *list = p;
    *room = want;
    return TRUE;
}

UBYTE type_kind(UBYTE type)
{
    switch (type) {
    case ICT_DRAWER:  return K_DRAWERS;
    case ICT_TOOL:    return K_PROGRAMS;
    case ICT_PROJECT: return K_DOCUMENTS;
    case ICT_DISK: case ICT_TRASH: return K_DISKS;
    }
    return 0;
}

/* The default icons are ordinary files in a drawer of their own, so they can
 * also be put there by hand.  The name says what a file is for: some drawer
 * pictures come as program icons. */
static const char *const defname[ICT_TRASH + 1] = {
    NULL, "def_disk.info", "def_drawer.info", "def_tool.info", "def_project.info", "def_trashcan.info"
};

static void load_default(Swap *s, UBYTE type)
{
    char dir[IS_PATHLEN];
    Coll *c = &s->def[type];
    Icon ic;
    ULONG len;
    UBYTE *d;
    memset(c, 0, sizeof(*c));
    plat_defdir(dir, sizeof(dir));
    is_join(s->defpath[type], IS_PATHLEN, dir, defname[type]);
    d = plat_load(s->defpath[type], &len);
    if (d && icon_parse(&ic, d, len) && ic.fmt == FMT_GLOW && ic.img1.len) {
        c->path = s->defpath[type];
        c->name = is_basename(c->path);
        c->type = type;
        c->crc = icon_piccrc(&ic);
    }
    mem_free(d);
}

/* An icon file to take a picture from: a NewIcon becomes a GlowIcon. */
static UBYTE *load_glow(const char *path, ULONG *len)
{
    Icon ic;
    UBYTE *d = plat_load(path, len), *g;
    if (!d || !icon_parse(&ic, d, *len) || ic.fmt != FMT_NEWICON) return d;
    g = icon_to_glow(&ic, len);
    if (!g) return d;                                         /* rubbish in it; is refused later */
    mem_free(d);
    return g;
}

void swap_init(Swap *s)
{
    UBYTE t;
    memset(s, 0, sizeof(*s));
    s->newicons = TRUE;
    for (t = 1; t <= ICT_TRASH; t++) load_default(s, t);
}

BOOL swap_set_default(Swap *s, UBYTE type, const Coll *c)
{
    char dir[IS_PATHLEN];
    ULONG len;
    UBYTE *d = load_glow(c->path, &len);
    BOOL ok;
    if (!d) return FALSE;
    plat_defdir(dir, sizeof(dir));
    ok = plat_mkdir(dir) && plat_save(s->defpath[type], d, len);
    mem_free(d);
    if (ok) load_default(s, type);
    return ok;
}

static void free_blocks(struct Block **chain)
{
    struct Block *b, *next;
    for (b = *chain; b; b = next) { next = b->next; mem_free(b); }
    *chain = NULL;
}

static Coll *new_pick(Swap *s, const char *path, UBYTE type)
{
    Coll *c = (Coll *)mem_alloc(sizeof(Coll));
    if (!c) return NULL;
    c->path = keep(&s->iblocks, path);
    if (!c->path) { mem_free(c); return NULL; }
    c->name = c->rel = is_basename(c->path);
    c->hash = is_hash(c->name);
    c->type = type;
    c->pick = TRUE;
    c->next = s->picks;
    s->picks = c;
    return c;
}

Coll *swap_pick(Swap *s, const char *path)
{
    Icon ic;
    ULONG len;
    UBYTE *d;
    Coll *c = NULL;
    for (c = s->picks; c; c = c->next) if (c->crc && !is_stricmp(c->path, path)) return c;
    d = load_glow(path, &len);
    if (d && len <= ICON_MAX && icon_parse(&ic, d, len) && ic.fmt == FMT_GLOW && (c = new_pick(s, path, ic.type)) != NULL)
        c->crc = icon_piccrc(&ic);
    mem_free(d);
    return c;
}

void swap_free_items(Swap *s)
{
    ULONG i;
    Coll *c;
    while ((c = s->picks) != NULL) { s->picks = c->next; mem_free(c); }
    for (i = 0; i < s->nitem; i++) mem_free(s->item[i]);
    mem_free(s->item);
    free_blocks(&s->iblocks);
    s->item = NULL; s->nitem = s->aitem = 0;
    s->nglow = s->nbad = 0;
}

void swap_free_coll(Swap *s)
{
    ULONG i;
    for (i = 0; i < s->nitem; i++) if (!s->item[i]->coll || !s->item[i]->coll->pick) { s->item[i]->coll = NULL; s->item[i]->how = HOW_NONE; s->item[i]->tick = 0; }
    for (i = 0; i < s->ncoll; i++) mem_free(s->coll[i]);
    mem_free(s->coll);
    free_blocks(&s->cblocks);
    memset(s->bucket, 0, sizeof(s->bucket));
    s->coll = NULL; s->ncoll = s->acoll = 0;
}

void swap_free(Swap *s)
{
    swap_free_items(s);
    swap_free_coll(s);
}

/* ---- walking a directory tree ------------------------------------------- */
struct Dir { struct Dir *next; char path[1]; };      /* relative to the top */
/* old icons, or: GlowIcons / icons with a planar picture into coll,
 * GlowIcons without one / all GlowIcons as items */
enum { W_SCAN, W_GLOW, W_PLANAR, W_DOTS, W_STRIP, W_ALL };                /* W_ALL: every icon, for swap_tidy */
struct Walk {
    Swap *s;
    const char *top;
    struct Dir *todo, *cur;
    BOOL nomem;
    UBYTE what;
    UBYTE n;
    ULONG count;
    char rel[IS_PATHLEN], full[IS_PATHLEN], dir[IS_PATHLEN];
};

static BOOL is_info(const char *name)
{
    ULONG l = strlen(name);
    return l > 5 && !is_stricmp(name + l - 5, ".info");
}

/* The drawer of `name` in rel ends in dir, which has a slash at the end. */
static BOOL in_dir(const char *rel, const char *name, const char *dir)
{
    ULONG l = strlen(rel) - strlen(name), n = strlen(dir);
    return l >= n && !is_strnicmp(rel + l - n, dir, n) && (l == n || rel[l - n - 1] == '/');
}

/* The user's default icons when the drawer above them is looked through:
 * SYS:Prefs/Env-Archive/IconSwapGlow is the same as ENVARC:IconSwapGlow. */
static BOOL is_default(const char *rel, const char *name)
{
    UBYTE t;
    if (!in_dir(rel, name, "IconSwapGlow/") && !in_dir(rel, name, "IconSwapGlow/Plain/")) return FALSE;
    for (t = 1; t <= ICT_TRASH; t++) if (!is_stricmp(name, defname[t])) return TRUE;
    return FALSE;
}

static void look_at(struct Walk *w, const char *name)
{
    Swap *s = w->s;
    Icon ic;
    ULONG len;
    UBYTE *d = plat_load(w->full, &len);
    if (!d || len > ICON_MAX || !icon_parse(&ic, d, len)) {
        if (w->what == W_SCAN) s->nbad++;
    } else if (w->what == W_GLOW || w->what == W_PLANAR) {
        if ((w->what == W_GLOW ? (ic.fmt == FMT_GLOW || (s->newicons && ic.fmt == FMT_NEWICON)) && ic.img1.len : icon_has_planar(&ic)) && type_kind(ic.type)) {
            Coll *c = (Coll *)mem_alloc(sizeof(Coll));
            if (c && grow((void ***)&s->coll, s->ncoll, &s->acoll) && (c->path = keep(&s->cblocks, w->full)) != NULL) {
                c->name = is_basename(c->path);
                c->rel = c->path + strlen(w->full) - strlen(w->rel);
                c->hash = is_hash(name);
                c->crc = icon_piccrc(&ic);
                c->type = ic.type;
                c->dir = w->n;
                s->coll[s->ncoll++] = c;
            } else { mem_free(c); w->nomem = TRUE; }
        }
    } else if (w->what == W_ALL) {
        Item *t = type_kind(ic.type) ? (Item *)mem_alloc(sizeof(Item)) : NULL;
        if (t && grow((void ***)&s->item, s->nitem, &s->aitem) && (t->path = keep(&s->iblocks, w->rel)) != NULL) {
            t->name = is_basename(t->path);
            t->hash = is_hash(name);
            t->type = ic.type;
            t->kind = type_kind(ic.type);
            icon_size(&ic, &t->w, &t->h, &t->win);
            s->item[s->nitem++] = t;
        } else if (type_kind(ic.type)) { mem_free(t); w->nomem = TRUE; }
    } else if (w->what == W_SCAN && (ic.fmt == FMT_TRUECOL || (ic.fmt == FMT_GLOW && !s->all))) {
        s->nglow++;
    } else if (type_kind(ic.type) && (w->what == W_SCAN || (ic.fmt == FMT_GLOW &&
               (w->what == W_STRIP ? !is_default(w->rel, name) : !icon_has_planar(&ic))))) {
        Item *t = (Item *)mem_alloc(sizeof(Item));
        if (t && grow((void ***)&s->item, s->nitem, &s->aitem) && (t->path = keep(&s->iblocks, w->rel)) != NULL) {
            t->name = is_basename(t->path);
            t->hash = is_hash(name);
            t->type = ic.type;
            t->kind = type_kind(ic.type);
            t->fmt = ic.fmt;
            t->dot = !icon_has_planar(&ic);
            if (w->what == W_SCAN && ic.fmt == FMT_GLOW) s->nglow++;
            s->item[s->nitem++] = t;
        } else { mem_free(t); w->nomem = TRUE; }
    }
    mem_free(d);
}

static BOOL walk_entry(void *ud, const char *name, BOOL isdir)
{
    struct Walk *w = (struct Walk *)ud;
    if (strlen(w->top) + strlen(w->cur->path) + strlen(name) + 3 > IS_PATHLEN) return TRUE;
    is_join(w->rel, sizeof(w->rel), w->cur->path, name);
    if (isdir) {
        struct Dir *d = (struct Dir *)mem_alloc(sizeof(struct Dir) + strlen(w->rel));
        if (!d) { w->nomem = TRUE; return FALSE; }
        strcpy(d->path, w->rel);
        d->next = w->todo;
        w->todo = d;
    } else if (is_info(name)) {
        is_join(w->full, sizeof(w->full), w->top, w->rel);
        look_at(w, name);
        w->count++;
        if (w->nomem) return FALSE;
        if (w->s->progress && !w->s->progress(w->s->ud, w->rel, w->count)) { w->s->stopped = TRUE; return FALSE; }
    }
    return TRUE;
}

static BOOL walk(Swap *s, const char *top, UBYTE what, UBYTE n)
{
    struct Walk *w = (struct Walk *)mem_alloc(sizeof(struct Walk));
    BOOL first = TRUE, ok = TRUE;
    if (!w) return FALSE;
    w->s = s; w->top = top; w->what = what; w->n = n;
    s->stopped = FALSE;
    w->todo = (struct Dir *)mem_alloc(sizeof(struct Dir));
    while (w->todo) {
        w->cur = w->todo;
        w->todo = w->cur->next;
        if (!s->stopped && !w->nomem) {
            BOOL r;
            is_join(w->dir, sizeof(w->dir), top, w->cur->path);
            r = plat_scandir(w->dir, walk_entry, w);
            if (first && !r) ok = FALSE;
            first = FALSE;
        }
        mem_free(w->cur);
    }
    if (w->nomem) ok = FALSE;
    mem_free(w);
    return ok;
}

BOOL swap_collect(Swap *s, const char *dir, UBYTE n) { return walk(s, dir, W_GLOW, n); }

/* by drawer, then by name, so the list reads like the disk */
static int item_cmp(const Item *a, const Item *b)
{
    const char *x = a->path, *y = b->path;
    for (;;) {
        UBYTE p = *x == '/' ? 1 : is_upper((UBYTE)*x), q = *y == '/' ? 1 : is_upper((UBYTE)*y);
        if (p != q) return (int)p - (int)q;
        if (!p) return 0;
        x++; y++;
    }
}

BOOL swap_scan(Swap *s, const char *root)
{
    BOOL ok;
    ULONG gap, i, k;
    swap_free_items(s);
    is_strlcpy(s->root, root, sizeof(s->root));
    ok = walk(s, s->root, W_SCAN, 0);
    for (gap = s->nitem / 2; gap; gap /= 2)
        for (i = gap; i < s->nitem; i++) {
            Item *t = s->item[i];
            for (k = i; k >= gap && item_cmp(s->item[k - gap], t) > 0; k -= gap) s->item[k] = s->item[k - gap];
            s->item[k] = t;
        }
    return ok;
}

/* ---- matching ----------------------------------------------------------- */

/* How many drawers above the icon have the same name in both paths. */
static ULONG same_parents(const char *a, const char *b)
{
    ULONG i = strlen(a), k = strlen(b), n = 0;
    while (i && k && is_upper((UBYTE)a[i - 1]) == is_upper((UBYTE)b[k - 1])) {
        i--; k--;
        if (a[i] == '/' || a[i] == ':') n++;
    }
    return n;
}

static Coll *find_name(Swap *s, const char *name, ULONG hash, UBYTE type, const char *path)
{
    Coll *best = NULL, *c;
    ULONG score, bs = 0;
    for (c = s->bucket[hash & 255]; c; c = c->next) {
        if (c->hash != hash || c->type != type || is_stricmp(c->name, name)) continue;
        if (best && c->dir != best->dir) break;            /* the first collection wins */
        if (path && !is_stricmp(c->rel, path)) return c;   /* the very same place */
        score = path ? same_parents(c->path, path) + 1 : 1;
        if (score > bs) { bs = score; best = c; }
    }
    return best;
}

/* The user's own default first, then what the collection has: in a pack the
 * defaults of its maker are at the top. */
Coll *swap_generic(Swap *s, UBYTE type)
{
    Coll *c = NULL;
    if (!type || type > ICT_TRASH) return NULL;
    if (s->def[type].path) return &s->def[type];
    c = find_name(s, defname[type], is_hash(defname[type]), type, defname[type]);
    if (c && !is_stricmp(c->rel, defname[type])) return c;
    c = NULL;
    if (type == ICT_DISK) c = find_name(s, "def_harddisk.info", is_hash("def_harddisk.info"), type, NULL);
    return c ? c : find_name(s, defname[type], is_hash(defname[type]), type, NULL);
}

static void make_buckets(Swap *s)
{
    ULONG i;
    memset(s->bucket, 0, sizeof(s->bucket));
    for (i = s->ncoll; i-- > 0; ) {                        /* backwards: keeps the order */
        Coll *c = s->coll[i];
        c->next = s->bucket[c->hash & 255];
        s->bucket[c->hash & 255] = c;
    }
}

void swap_match(Swap *s, UBYTE generic)
{
    ULONG i;
    UBYTE t;
    Coll *gen[ICT_TRASH + 1];
    make_buckets(s);
    for (t = 0; t <= ICT_TRASH; t++) gen[t] = swap_generic(s, t);
    for (i = 0; i < s->nitem; i++) {
        Item *it = s->item[i];
        Coll *was;
        if (it->coll && !it->coll->path) { it->coll = NULL; it->how = HOW_NONE; it->tick = 0; }   /* a default that was cleared */
        was = it->coll;
        if (it->done || it->how == HOW_PICKED) continue;      /* the user's choice stays */
        it->how = HOW_NONE;
        it->coll = find_name(s, it->name, it->hash, it->type, it->path);
        if (it->coll) it->how = HOW_NAME;
        else if ((generic & it->kind) && gen[it->type]) { it->coll = gen[it->type]; it->how = HOW_GENERIC; }
        else if (s->all && it->fmt == FMT_NEWICON) {          /* the picture it has already, as a GlowIcon */
            char full[IS_PATHLEN];
            is_join(full, sizeof(full), s->root, it->path);
            if (!it->own) it->own = new_pick(s, full, it->type);
            it->coll = it->own;
            if (it->coll) it->how = HOW_OWN;
        }
        if (it->coll != was) it->tick = it->coll && it->fmt == FMT_OLD;         /* NewIcons have colours: ask first */
    }
}

BOOL swap_clear_default(Swap *s, UBYTE type)
{
    if (s->def[type].path && !plat_delete(s->defpath[type])) return FALSE;
    load_default(s, type);
    return TRUE;
}

LONG swap_fill_defaults(Swap *s, const char *dir, LONG (*ask_set)(void *ud, ULONG set, ULONG empty), void *ud)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    Coll *src[ICT_TRASH + 1];
    LONG n = -1, how = FILL_EMPTY;
    ULONG i, set = 0, empty = 0;
    UBYTE t;
    if (!f) return -1;
    f->progress = s->progress;
    f->ud = s->ud;
    f->newicons = TRUE;
    if (swap_collect(f, dir, 0)) {
        n = 0;
        for (t = 1; t <= ICT_TRASH; t++) {
            Coll *c = NULL;
            for (i = 0; i < f->ncoll; i++) {
                if (t == ICT_DISK && !is_stricmp(f->coll[i]->name, "def_harddisk.info")) { c = f->coll[i]; break; }
                if (!c && !is_stricmp(f->coll[i]->name, defname[t])) c = f->coll[i];
            }
            if (c && s->def[t].path && c->crc == s->def[t].crc) c = NULL;     /* has this picture already */
            src[t] = c;
            if (!c) continue;
            if (s->def[t].path) set++;
            else empty++;
        }
        if (f->stopped) how = FILL_CANCEL;
        else if (set) how = ask_set(ud, set, empty);
        for (t = 1; t <= ICT_TRASH && how != FILL_CANCEL; t++) {
            if (!src[t] || (s->def[t].path && how != FILL_ALL)) continue;
            if (!swap_set_default(s, t, src[t])) { n = -1; break; }
            n++;
        }
        if (how == FILL_CANCEL) n = FILL_STOPPED;
    }
    swap_free(f);
    mem_free(f);
    return n;
}

/* ---- replace and undo ------------------------------------------------------ */
static void pl(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }
static ULONG gl(const UBYTE *p) { return ((ULONG)p[0] << 24) | ((ULONG)p[1] << 16) | ((ULONG)p[2] << 8) | p[3]; }

static void undo_name(char *buf, const char *root, ULONG n)
{
    char f[32];
    snprintf(f, sizeof(f), "IconSwapGlow.undo%lu", (unsigned long)n);
    is_join(buf, IS_PATHLEN, root, f);
}

static BOOL write_record(PFile *f, const char *path, const UBYTE *old, ULONG len, ULONG newcrc)
{
    UBYTE h[6];
    ULONG l = strlen(path), crc;
    BOOL ok;
    h[0] = (UBYTE)(l >> 8); h[1] = (UBYTE)l;
    crc = is_crc32(0, h, 2);
    ok = pf_write(f, h, 2) && pf_write(f, path, l);
    crc = is_crc32(crc, path, l);
    pl(h, len);
    crc = is_crc32(crc, h, 4);
    ok = ok && pf_write(f, h, 4) && pf_write(f, old, len);
    crc = is_crc32(crc, old, len);
    pl(h, newcrc);
    crc = is_crc32(crc, h, 4);
    ok = ok && pf_write(f, h, 4);
    pl(h, crc);
    return ok && pf_write(f, h, 4);
}

static void why(char *err, ULONG size, const char *path, const char *text)
{
    char e[100];
    if (err[0]) return;                                  /* keep the first */
    if (!text) { plat_error(e, sizeof(e)); text = e; }
    snprintf(err, size, "%s: %s", path, text);
}

/* The new file, checked by reading its parts back out of it. */
static UBYTE *make_new(const Icon *old, const Icon *pic, const Icon *planar, const Icon *ni, ULONG *len)
{
    Icon chk, made;
    ULONG l;
    UBYTE *n, *m = NULL;
    /* only the GlowIcon is replaced.  An icon with no more than a dot for
     * older systems gets a picture there: of the new one, or made. */
    if (!planar) {
        if (icon_has_planar(old)) planar = old;
        else if (!icon_has_planar(pic) && (m = icon_make_planar(pic, &l)) != NULL && icon_parse(&made, m, l)) planar = &made;
    }
    n = icon_swap(old, pic, planar, ni, len);
    mem_free(m);
    if (!n) return NULL;
    if (!planar) planar = pic;
    if (icon_parse(&chk, n, *len) && chk.type == old->type && chk.fmt == pic->fmt &&
        (pic->form.len ? icon_piccrc(&chk) == icon_piccrc(pic) : !chk.form.len && chk.img1.len == planar->img1.len &&
         !memcmp(n + chk.img1.off, planar->d + planar->img1.off, chk.img1.len)) && chk.deftool.len == old->deftool.len &&
        chk.drawer.len == old->drawer.len && chk.drawer2.len == old->drawer2.len) return n;
    mem_free(n);
    return NULL;
}

/* The plain default icons: the user's own, in the drawer Plain with the other
 * defaults, or ours.  Those must have a real planar picture. */
static void load_plain(Swap *s)
{
    char dir[IS_PATHLEN], sub[IS_PATHLEN], path[IS_PATHLEN];
    UBYTE t;
    plat_defdir(dir, sizeof(dir));
    is_join(sub, sizeof(sub), dir, "Plain");
    for (t = 1; t <= ICT_TRASH; t++) {
        Icon ic;
        UBYTE *d;
        is_join(path, sizeof(path), sub, defname[t]);
        d = plat_load(path, &s->plainlen[t]);
        if (d && (s->plainlen[t] > ICON_MAX || !icon_parse(&ic, d, s->plainlen[t]) || !icon_has_planar(&ic))) { mem_free(d); d = NULL; }
        s->plain[t] = d ? d : icon_plain(t, &s->plainlen[t]);
    }
}

/* The icon without its GlowIcon.  A NewIcon that is in it too stays. */
static UBYTE *make_plain(const Icon *old, const Icon *planar, ULONG *len)
{
    Icon plain, made;
    ULONG l;
    UBYTE *n = NULL, *m = NULL;
    if (!icon_parse(&plain, old->d, old->form.off)) return NULL;       /* the file up to the GlowIcon */
    if (icon_has_planar(old)) planar = NULL;
    else if (!planar) {
        m = icon_make_planar(old, &l);
        /* a dot again when the GlowIcon cannot be decoded: better left as it is */
        if (!m || !icon_parse(&made, m, l) || !icon_has_planar(&made)) { mem_free(m); return NULL; }
        planar = &made;
    }
    n = make_new(old, &plain, planar, old, len);
    mem_free(m);
    return n;
}

static UBYTE *new_file(const Swap *s, const Icon *old, const Icon *pic, ULONG *len)
{
    Icon def;
    if (s->strip) {
        if (!pic && s->dots == DOT_DEFAULT && !icon_has_planar(old)) {
            if (!s->plain[old->type] || !icon_parse(&def, s->plain[old->type], s->plainlen[old->type])) return NULL;
            pic = &def;
        }
        return make_plain(old, pic, len);
    }
    if (s->planar) return make_new(old, old, pic, old, len);
    return make_new(old, pic, NULL, old, len);
}

/* Write and read back; puts the old file back if that fails. */
static BOOL store(const char *path, const UBYTE *d, ULONG len, const UBYTE *old, ULONG oldlen)
{
    UBYTE *back = NULL;
    ULONG n = 0;
    BOOL ok = plat_save(path, d, len);
    if (ok) {
        back = plat_load(path, &n);
        ok = back && n == len && !memcmp(back, d, len);
        mem_free(back);
    }
    if (!ok) plat_save(path, old, oldlen);
    return ok;
}

/* Put the old file in the undo file, then write the new one.  The undo file
 * is closed every time: what is in it must be on the disk before the icon
 * changes.  1 = done, 0 = this icon failed, -1 = the undo file did: stop. */
static LONG commit(const char *undo, const char *magic, BOOL *begun, const char *path, const char *rel, const UBYTE *old, ULONG oldlen,
                   const UBYTE *new, ULONG newlen, char *err, ULONG errsize)
{
    PFile *f = pf_append(undo);
    BOOL ok = f && (*begun || pf_write(f, magic, 4)) && write_record(f, rel, old, oldlen, is_crc32(0, new, newlen));
    *begun = TRUE;
    if (f && !pf_close(f)) ok = FALSE;
    if (!ok) { why(err, errsize, undo, NULL); return -1; }
    if (store(path, new, newlen, old, oldlen)) return 1;
    why(err, errsize, rel, NULL);
    return 0;
}

ULONG swap_apply(Swap *s, UBYTE kinds, ULONG *failed, char *err, ULONG errsize)
{
    char *path = (char *)mem_alloc(IS_PATHLEN), *undo = (char *)mem_alloc(IS_PATHLEN);
    ULONG i, n = 0, done = 0, srclen = 0;
    UBYTE *src = NULL;
    Coll *srcof = NULL;
    BOOL begun = FALSE;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!path || !undo) goto out;
    do undo_name(undo, s->root, ++n); while (plat_exists(undo));
    for (i = 0; i < s->nitem; i++) {
        Item *t = s->item[i];
        Icon oi, pi;
        UBYTE *old = NULL, *new = NULL;
        ULONG oldlen, newlen;
        BOOL ok = FALSE;
        if (!t->tick || (!t->coll && !s->planar && !s->strip) || t->done || !(t->kind & kinds)) continue;
        if (s->progress && !s->progress(s->ud, t->path, done)) { s->stopped = TRUE; break; }
        if (t->coll && srcof != t->coll) {
            mem_free(src);
            src = s->planar || s->strip ? plat_load(t->coll->path, &srclen) : load_glow(t->coll->path, &srclen);
            srcof = src ? t->coll : NULL;
        }
        is_join(path, IS_PATHLEN, s->root, t->path);
        old = plat_load(path, &oldlen);
        if (!old) why(err, errsize, t->path, NULL);
        else if (t->coll && !src) why(err, errsize, t->coll->path, NULL);
        else if (!icon_parse(&oi, old, oldlen) || oi.type != t->type || (t->coll && !icon_parse(&pi, src, srclen)) ||
                 (t->coll && !s->planar && !s->strip && pi.fmt != FMT_GLOW) ||
                 (new = new_file(s, &oi, t->coll ? &pi : NULL, &newlen)) == NULL) why(err, errsize, t->path, GS(MSG_ERR_ICON));
        else {
            LONG r = commit(undo, "ISU1", &begun, path, t->path, old, oldlen, new, newlen, err, errsize);
            if (r < 0) { mem_free(old); mem_free(new); (*failed)++; break; }
            ok = r > 0;
            if (ok && icon_parse(&pi, new, newlen)) t->dot = !icon_has_planar(&pi);
        }
        mem_free(old);
        mem_free(new);
        if (ok) { t->done = 1; t->tick = 0; done++; }
        else (*failed)++;
    }
out:
    mem_free(src);
    mem_free(path);
    mem_free(undo);
    return done;
}

ULONG swap_count_glow(const Swap *s, ULONG *dots)
{
    ULONG i, n = 0;
    *dots = 0;
    for (i = 0; i < s->nitem; i++) {
        const Item *t = s->item[i];
        if ((t->fmt != FMT_GLOW && !t->done) || is_default(t->path, t->name)) continue;
        n++;
        if (t->dot) (*dots)++;
    }
    return n;
}

/* The list of swap_scan is in order: tell it what an icon has now. */
static void set_dot(Swap *s, const Item *t)
{
    ULONG a = 0, b = s->nitem;
    while (a < b) {
        ULONG m = (a + b) / 2;
        int c = item_cmp(s->item[m], t);
        if (!c) { s->item[m]->dot = t->dot; return; }
        if (c < 0) a = m + 1; else b = m;
    }
}

/* strip: take the GlowIcons out, dots says what to do without a planar
 * picture.  Else only give those a picture. */
static LONG convert(Swap *s, const char *root, const char *old, BOOL strip, UBYTE dots, UBYTE kinds, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    LONG n = -1;
    ULONG i;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!f) { plat_error(err, errsize); return -1; }
    f->progress = s->progress;
    f->ud = s->ud;
    f->planar = !strip;
    f->strip = strip;
    f->dots = dots;
    s->nskip = 0;
    if (strip && dots == DOT_DEFAULT) load_plain(f);
    is_strlcpy(f->root, root, sizeof(f->root));
    if (old && !walk(f, old, W_PLANAR, 0)) why(err, errsize, old, NULL);
    else if (!f->stopped && !walk(f, f->root, strip ? W_STRIP : W_DOTS, 0)) why(err, errsize, root, NULL);
    else if (!f->stopped) {
        make_buckets(f);
        for (i = 0; i < f->nitem; i++) {
            Item *t = f->item[i];
            t->coll = find_name(f, t->name, t->hash, t->type, t->path);
            t->tick = !strip || dots != DOT_SKIP || !t->dot || t->coll;
            if (!t->tick && (t->kind & kinds)) s->nskip++;
        }
        n = (LONG)swap_apply(f, kinds, failed, err, errsize);
        if (!strip && !strcmp(s->root, f->root))
            for (i = 0; i < f->nitem; i++) if (f->item[i]->done) set_dot(s, f->item[i]);
    }
    s->stopped = f->stopped;
    for (i = 0; i <= ICT_TRASH; i++) mem_free(f->plain[i]);
    swap_free(f);
    mem_free(f);
    return n;
}

LONG swap_add_planar(Swap *s, const char *root, const char *old, ULONG *failed, char *err, ULONG errsize)
{
    return convert(s, root, old, FALSE, DOT_CONVERT, 0xFF, failed, err, errsize);
}

LONG swap_remove_glow(Swap *s, const char *root, const char *old, UBYTE dots, UBYTE kinds, ULONG *failed, char *err, ULONG errsize)
{
    return convert(s, root, old, TRUE, dots, kinds, failed, err, errsize);
}

/* ---- icons in neat rows ----------------------------------------------------- */
#define TIDY_X    8                      /* the edge of the window */
#define TIDY_Y    6
#define GAP_X     10                     /* between the columns, the rows, picture and name */
#define GAP_Y     8
#define GAP_LABEL 4
#define TIDY_WIN  400                    /* for a drawer that has no window of its own */

static ULONG dir_len(const Item *t) { return (ULONG)(t->name - t->path); }     /* with the slash */

static BOOL same_dir(const Item *a, const Item *b)
{
    ULONG l = dir_len(a);
    return l == dir_len(b) && !is_strnicmp(a->path, b->path, l);
}

/* By directory, in it drawers first, then by name. */
static int tidy_cmp(const Item *a, const Item *b)
{
    if (!same_dir(a, b)) {
        ULONG la = dir_len(a), lb = dir_len(b);
        int r = is_strnicmp(a->path, b->path, la < lb ? la : lb);
        return r ? r : la < lb ? -1 : 1;
    }
    if ((a->kind == K_DRAWERS) != (b->kind == K_DRAWERS)) return a->kind == K_DRAWERS ? -1 : 1;
    return is_stricmp(a->name, b->name);
}

static LONG wide(const Item *t) { return t->w > t->label ? t->w : t->label; }

/* A grid.  Its cells fit all icons but those with a really long name, half as
 * wide again as three out of four: such a one takes several cells, so that
 * it does not push all the others apart.
 * Pictures are centred, and the names of a row are on one line. */
static void place(Item **t, ULONG n, LONG win, LONG labelh)
{
    LONG cell, most = 40, cols, y = TIDY_Y, inner = win - 2 * TIDY_X;
    ULONG i, k, fit;
    for (cell = 40; ; cell += 8) {
        for (i = 0, fit = 0; i < n; i++) if (wide(t[i]) <= cell) fit++;
        if (fit * 4 >= n * 3) break;
    }
    for (i = 0; i < n; i++) if (wide(t[i]) > most && wide(t[i]) <= cell + cell / 2) most = wide(t[i]);
    cell = most;
    cols = (inner + GAP_X) / (cell + GAP_X);
    if (cols < 1) cols = 1;
    for (i = 0; i < n; i = k) {
        LONG at = 0, h = 0;
        for (k = i; k < n; k++) {
            LONG w = wide(t[k]), span = (w + GAP_X + cell + GAP_X - 1) / (cell + GAP_X), mid;
            if (span > cols) span = cols;
            if (at + span > cols) break;
            mid = (span * (cell + GAP_X) - GAP_X) / 2;
            if (mid < w / 2) mid = w / 2;                    /* wider than the window */
            t[k]->x = TIDY_X + at * (cell + GAP_X) + mid - t[k]->w / 2;
            if (t[k]->h > h) h = t[k]->h;
            at += span;
        }
        for (; i < k; i++) t[i]->y = y + h - t[i]->h;
        y += h + GAP_LABEL + labelh + GAP_Y;
    }
}

/* Icons that lie on the Workbench itself, where the position means something
 * else: the disk's own, and what is listed in the disk's .backdrop file. */
static BOOL on_backdrop(const Item *t, const char *inside, const char *list, ULONG len)
{
    char p[IS_PATHLEN];
    ULONG i, k, l;
    is_join(p, sizeof(p), inside, t->path);
    if (!is_stricmp(p, "Disk.info")) return TRUE;
    l = strlen(p) - 5;                                       /* without .info */
    for (i = 0; i < len; i = k + 1) {
        for (k = i; k < len && list[k] != '\n'; k++) ;
        if (k > i && list[i] == ':') i++;
        if (k - i == l && !is_strnicmp(list + i, p, l)) return TRUE;
    }
    return FALSE;
}

/* The width of the window that shows directory dir ("" or "A/B/"). */
static LONG window_of(const Swap *f, const char *dir, ULONG len, const char *inside)
{
    char p[IS_PATHLEN + 8];
    LONG win = 0;
    ULONG i, h, n;
    if (len) {
        memcpy(p, dir, len - 1);
        strcpy(p + len - 1, ".info");
    } else if (inside[0]) {                                  /* the icon is next to what was chosen */
        Icon ic;
        UWORD w, ht, ww;
        UBYTE *d;
        is_strlcpy(p, f->root, IS_PATHLEN);
        n = strlen(p);
        if (n && p[n - 1] == '/') p[n - 1] = 0;
        is_strlcat(p, ".info", sizeof(p));
        d = plat_load(p, &n);
        if (d && icon_parse(&ic, d, n)) { icon_size(&ic, &w, &ht, &ww); win = ww; }
        mem_free(d);
        return win ? win : TIDY_WIN;
    } else strcpy(p, "Disk.info");
    h = is_hash(is_basename(p));
    for (i = 0; i < f->nitem; i++)
        if (f->item[i]->hash == h && f->item[i]->win && !is_stricmp(f->item[i]->path, p)) { win = f->item[i]->win; break; }
    return win ? win : TIDY_WIN;
}

LONG swap_tidy(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    char *path = (char *)mem_alloc(IS_PATHLEN), *undo = (char *)mem_alloc(IS_PATHLEN),
         *inside = (char *)mem_alloc(IS_PATHLEN);
    UBYTE *list = NULL;
    Item **row = NULL;
    ULONG i, k, n, m, gap, len = 0;
    LONG done = -1, w, labelh = 8;
    BOOL begun = FALSE;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!f || !path || !undo || !inside) { plat_error(err, errsize); goto out; }
    f->progress = s->progress;
    f->ud = s->ud;
    is_strlcpy(f->root, root, sizeof(f->root));
    if (!plat_volume(root, path, inside, IS_PATHLEN) || !walk(f, f->root, W_ALL, 0)) { why(err, errsize, root, NULL); goto out; }
    if (f->stopped) goto out;
    is_join(undo, IS_PATHLEN, path, ".backdrop");
    if (plat_exists(undo) && (list = plat_load(undo, &len)) == NULL) { why(err, errsize, undo, NULL); goto out; }
    row = (Item **)mem_alloc((f->nitem + 1) * sizeof(Item *));
    if (!row) { plat_error(err, errsize); goto out; }
    for (gap = f->nitem / 2; gap; gap /= 2)
        for (i = gap; i < f->nitem; i++) {
            Item *t = f->item[i];
            for (k = i; k >= gap && tidy_cmp(f->item[k - gap], t) > 0; k -= gap) f->item[k] = f->item[k - gap];
            f->item[k] = t;
        }
    for (i = 0; i < f->nitem; i = k) {                       /* one directory at a time */
        for (k = i, m = 0; k < f->nitem && same_dir(f->item[i], f->item[k]); k++) {
            Item *t = f->item[k];
            if (on_backdrop(t, inside, (const char *)list, len)) continue;
            is_strlcpy(path, t->name, IS_PATHLEN);
            path[strlen(path) - 5] = 0;
            plat_label(path, &w, &labelh);
            t->label = (UWORD)w;
            t->tick = 1;                                     /* has a place */
            row[m++] = t;
        }
        if (m) place(row, m, window_of(f, f->item[i]->path, dir_len(f->item[i]), inside), labelh);
    }
    n = 0;
    do undo_name(undo, f->root, ++n); while (plat_exists(undo));
    done = 0;
    for (i = 0; i < f->nitem; i++) {
        Item *t = f->item[i];
        Icon ic;
        UBYTE *old, *new = NULL;
        ULONG oldlen;
        LONG r = 0;
        if (f->progress && !f->progress(f->ud, t->path, (ULONG)done)) { f->stopped = TRUE; break; }
        is_join(path, IS_PATHLEN, f->root, t->path);
        old = plat_load(path, &oldlen);
        if (!old || (new = (UBYTE *)mem_alloc(oldlen)) == NULL) why(err, errsize, t->path, NULL);
        else if (!icon_parse(&ic, old, oldlen)) why(err, errsize, t->path, GS(MSG_ERR_ICON));
        else {
            memcpy(new, old, oldlen);
            if (t->tick) icon_place(new, ICON_POS, t->x, t->y);
            if (ic.drawer.len) icon_place(new, ICON_SCROLL, 0, 0);     /* its window shows them from the start */
            if (memcmp(new, old, oldlen)) {
                r = commit(undo, "ISU2", &begun, path, t->path, old, oldlen, new, oldlen, err, errsize);
                if (r > 0) done++;
            } else r = 1;
        }
        mem_free(old);
        mem_free(new);
        if (r < 1) (*failed)++;
        if (r < 0) break;
    }
out:
    if (f) { s->stopped = f->stopped; swap_free(f); }
    mem_free(f); mem_free(path); mem_free(undo); mem_free(inside); mem_free(list); mem_free(row);
    return done;
}

BOOL swap_can_undo(const char *root)
{
    char *u = (char *)mem_alloc(IS_PATHLEN);
    BOOL yes = FALSE;
    if (u && root[0]) { undo_name(u, root, 1); yes = plat_exists(u); }
    mem_free(u);
    return yes;
}

/* The next old icon in an undo file: 1 = read, 0 = no more, -1 = error, see
 * plat_error().  One at a time: the file can be larger than the memory.
 * A last record that was cut off (crash, disk full) belongs to an icon that
 * was not touched yet, so that is the end too. */
static LONG read_record(PFile *f, char *path, UBYTE **old, ULONG *size, ULONG *newcrc)
{
    UBYTE h[8];
    ULONG l, crc;
    LONG n;
    *old = NULL;
    if ((n = pf_read(f, h, 2)) != 2) return n < 0 ? -1 : 0;
    l = ((ULONG)h[0] << 8) | h[1];
    if (!l || l >= IS_PATHLEN) return 0;
    crc = is_crc32(0, h, 2);
    if ((n = pf_read(f, path, l)) != (LONG)l) return n < 0 ? -1 : 0;
    path[l] = 0;
    crc = is_crc32(crc, path, l);
    if ((n = pf_read(f, h, 4)) != 4) return n < 0 ? -1 : 0;
    crc = is_crc32(crc, h, 4);
    *size = gl(h);
    if (*size > ICON_MAX) return 0;
    *old = (UBYTE *)mem_alloc(*size);
    if (!*old) return -1;
    if ((n = pf_read(f, *old, *size)) == (LONG)*size && (n = pf_read(f, h, 8)) == 8) {
        crc = is_crc32(is_crc32(crc, *old, *size), h, 4);
        *newcrc = gl(h);
        if (crc == gl(h + 4)) return 1;
    }
    mem_free(*old);
    *old = NULL;
    return n < 0 ? -1 : 0;
}

LONG swap_undo(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize)
{
    char *path = (char *)mem_alloc(IS_PATHLEN), *undo = (char *)mem_alloc(IS_PATHLEN), *rel = (char *)mem_alloc(IS_PATHLEN);
    ULONG n = 0, size, newcrc;
    UBYTE head[4], *old;
    BOOL places;
    PFile *f = NULL;
    LONG done = -1, r;
    *failed = 0; err[0] = 0;
    if (!path || !undo || !rel) goto out;
    do undo_name(undo, root, ++n); while (plat_exists(undo));
    if (n == 1) goto out;
    undo_name(undo, root, n - 1);
    done = 0;
    f = pf_open(undo);
    if (!f || (r = pf_read(f, head, 4)) < 0) { why(err, errsize, undo, NULL); (*failed)++; goto out; }
    places = r == 4 && !memcmp(head, "ISU2", 4);
    if (r != 4 || (!places && memcmp(head, "ISU1", 4))) { why(err, errsize, undo, GS(MSG_ERR_UNDO)); (*failed)++; goto out; }
    while ((r = read_record(f, rel, &old, &size, &newcrc)) > 0) {
        Icon oi, ci;
        UBYTE *cur, *mix = NULL;
        ULONG curlen, mixlen;
        BOOL ok;
        is_join(path, IS_PATHLEN, root, rel);
        if (s->progress) s->progress(s->ud, rel, (ULONG)done);
        cur = plat_load(path, &curlen);
        if (!cur) { why(err, errsize, rel, NULL); ok = FALSE; }       /* deleted since: leave it */
        else {
            /* moved or edited since?  Then only the picture goes back, or
             * only the position when that is what was changed. */
            if (places && is_crc32(0, cur, curlen) != newcrc && icon_parse(&ci, cur, curlen) && icon_parse(&oi, old, size) &&
                (mix = (UBYTE *)mem_alloc(curlen)) != NULL) {
                mixlen = curlen;
                memcpy(mix, cur, curlen);
                memcpy(mix + ICON_POS, old + ICON_POS, 8);
                if (ci.drawer.len && oi.drawer.len) memcpy(mix + ICON_SCROLL, old + ICON_SCROLL, 8);
            } else if (!places && is_crc32(0, cur, curlen) != newcrc && !(curlen == size && !memcmp(cur, old, size)) &&
                icon_parse(&ci, cur, curlen) && icon_parse(&oi, old, size) && oi.type == ci.type)
                mix = make_new(&ci, &oi, &oi, &oi, &mixlen);
            ok = mix ? store(path, mix, mixlen, cur, curlen) : store(path, old, size, cur, curlen);
            if (!ok) why(err, errsize, rel, NULL);
        }
        mem_free(cur);
        mem_free(mix);
        mem_free(old);
        if (ok) done++; else (*failed)++;
    }
    if (r < 0) { why(err, errsize, undo, NULL); (*failed)++; }        /* there is more in it: keep the file */
out:
    if (f) pf_close(f);
    if (done >= 0 && !*failed) plat_delete(undo);
    mem_free(path); mem_free(undo); mem_free(rel);
    return done;
}

/* ---- a pack: GlowIcons only -------------------------------------------------- */
static BOOL one_entry(void *ud, const char *name, BOOL isdir) { (void)name; (void)isdir; *(BOOL *)ud = TRUE; return FALSE; }

/* Make the drawers of a file's path, from position `from` on.  last: the
 * drawer of the file before, which mostly is the same one. */
static BOOL make_dirs(char *path, ULONG from, char *last)
{
    ULONG i, l = strlen(path);
    while (l && path[l - 1] != '/') l--;
    if (l <= from || (strlen(last) == l && !memcmp(last, path, l))) return TRUE;
    for (i = from; path[i]; i++)
        if (path[i] == '/') {
            BOOL ok;
            path[i] = 0;
            ok = plat_mkdir(path);
            path[i] = '/';
            if (!ok) return FALSE;
        }
    memcpy(last, path, l);
    last[l] = 0;
    return TRUE;
}

static BOOL export_one(const char *src, UBYTE type, char *dst, ULONG from, char *last, char *err, ULONG errsize)
{
    Icon ic;
    ULONG len, outlen;
    UBYTE *d = plat_load(src, &len), *out = NULL;
    BOOL ok = FALSE;
    if (d && icon_parse(&ic, d, len) && (out = icon_export(&ic, type, &outlen)) != NULL) {
        ok = make_dirs(dst, from, last) && plat_save(dst, out, outlen);
        if (!ok) why(err, errsize, dst, NULL);
    } else why(err, errsize, src, d ? GS(MSG_ERR_ICON) : NULL);
    mem_free(out);
    mem_free(d);
    return ok;
}

/* The same name with the same picture goes in once.  But when the name has
 * several pictures all of them do: then the drawer says which one is right. */
static BOOL wanted(Swap *f, const Coll *c)
{
    const Coll *o;
    BOOL before = TRUE, twice = FALSE;
    for (o = f->bucket[c->hash & 255]; o; o = o->next) {
        if (o == c) { before = FALSE; continue; }
        if (o->hash != c->hash || o->type != c->type || is_stricmp(o->name, c->name)) continue;
        if (o->crc != c->crc) return TRUE;
        if (before) twice = TRUE;
    }
    return !twice;
}

/* The list in a pack, one line for every GlowIcon that was on the disk: its
 * path, and after a colon (which no name can have) the file in the pack if
 * that has another path. */
#define PACK_LIST "IconSwapGlow.list"
#define LIST_HEAD "IconSwapGlow list 1\n"

/* Where it goes in the pack.  The user's own defaults have the top. */
static void pack_path(const Swap *s, const Coll *c, char *buf)
{
    UBYTE t;
    buf[0] = 0;
    for (t = 1; t <= ICT_TRASH; t++) if (s->def[t].path && !is_stricmp(c->rel, defname[t])) is_strlcpy(buf, "Original/", IS_PATHLEN);
    is_strlcat(buf, c->rel, IS_PATHLEN);
}

static BOOL write_list(const Swap *s, Swap *f, const char *to, char *path, char *tmp)
{
    ULONG i, size = sizeof(LIST_HEAD), n;
    char *d;
    BOOL ok;
    for (i = 0; i < f->ncoll; i++) size += 2 * strlen(f->coll[i]->rel) + 2 * IS_NAMELEN;
    /* another copy of the picture can have a longer path than the icon */
    size += f->ncoll * 32;
    d = (char *)mem_alloc(size + IS_PATHLEN);
    if (!d) return FALSE;
    strcpy(d, LIST_HEAD);
    n = strlen(d);
    for (i = 0; i < f->ncoll; i++) {
        const Coll *c = f->coll[i], *o = c;
        if (is_default(c->rel, c->name)) continue;
        if (!wanted(f, c))                                  /* then the first one like it is there */
            for (o = f->bucket[c->hash & 255]; o != c; o = o->next)
                if (o->hash == c->hash && o->type == c->type && o->crc == c->crc && !is_stricmp(o->name, c->name)) break;
        pack_path(s, o, tmp);
        if (n + strlen(c->rel) + strlen(tmp) + 3 > size) {   /* long paths: more room */
            char *m = (char *)mem_alloc(size * 2 + 2 * IS_PATHLEN);
            if (!m) { mem_free(d); return FALSE; }
            memcpy(m, d, n);
            mem_free(d);
            d = m;
            size = size * 2 + IS_PATHLEN;
        }
        strcpy(d + n, c->rel); n += strlen(c->rel);
        if (strcmp(c->rel, tmp)) { d[n++] = ':'; strcpy(d + n, tmp); n += strlen(tmp); }
        d[n++] = '\n';
    }
    is_join(path, IS_PATHLEN, to, PACK_LIST);
    ok = plat_save(path, (const UBYTE *)d, n);
    mem_free(d);
    return ok;
}

LONG swap_put_back(Swap *s, const char *root, const char *pack, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    char *path = (char *)mem_alloc(IS_PATHLEN), *list = NULL;
    LONG n = -1;
    ULONG i, k, m, len;
    *failed = 0; err[0] = 0;
    s->stopped = FALSE;
    if (!f || !path) { plat_error(err, errsize); goto out; }
    f->progress = s->progress;
    f->ud = s->ud;
    is_join(path, IS_PATHLEN, pack, PACK_LIST);
    if (!plat_exists(path)) { is_strlcpy(err, GS(MSG_NO_LIST), errsize); goto out; }
    list = (char *)plat_load(path, &len);
    if (!list) { why(err, errsize, path, NULL); goto out; }
    i = strlen(LIST_HEAD);
    if (len < i || memcmp(list, LIST_HEAD, i)) { is_strlcpy(err, GS(MSG_NO_LIST), errsize); goto out; }
    for (; i < len; i = k + 1) {
        Coll *c;
        const char *file;
        for (k = i; k < len && list[k] != '\n'; k++) ;
        if (k == len) break;                                 /* cut off */
        list[k] = 0;
        file = list + i;
        for (m = i; m < k; m++) if (list[m] == ':') { list[m] = 0; file = list + m + 1; break; }
        if (!list[i] || strlen(pack) + strlen(file) + 2 > IS_PATHLEN) continue;
        is_join(path, IS_PATHLEN, pack, file);
        c = (Coll *)mem_alloc(sizeof(Coll));
        if (!c || !grow((void ***)&f->coll, f->ncoll, &f->acoll)) { mem_free(c); plat_error(err, errsize); goto out; }
        f->coll[f->ncoll++] = c;
        c->path = keep(&f->cblocks, path);
        if (!c->path) { plat_error(err, errsize); goto out; }
        c->rel = list + i;
        c->name = is_basename(c->rel);
        c->hash = is_hash(c->name);
    }
    if (!swap_scan(f, root)) { why(err, errsize, root, NULL); goto out; }
    if (f->stopped) goto out;
    make_buckets(f);
    for (i = 0; i < f->nitem; i++) {
        Item *t = f->item[i];
        Coll *c;
        for (c = f->bucket[t->hash & 255]; c; c = c->next)
            if (c->hash == t->hash && !is_stricmp(c->rel, t->path)) break;
        t->coll = c;
        t->tick = c != NULL;
    }
    n = (LONG)swap_apply(f, 0xFF, failed, err, errsize);
out:
    if (f) { s->stopped = f->stopped; swap_free(f); }
    mem_free(f); mem_free(path); mem_free(list);
    return n;
}

LONG swap_export(Swap *s, const char *from, char *to, ULONG tosize, ULONG *failed, char *err, ULONG errsize)
{
    Swap *f = (Swap *)mem_alloc(sizeof(Swap));
    char *dst = (char *)mem_alloc(IS_PATHLEN), *last = (char *)mem_alloc(IS_PATHLEN);
    BOOL used = FALSE;
    LONG n = -1;
    ULONG i, start;
    UBYTE t;
    *failed = 0;
    err[0] = 0;
    s->stopped = FALSE;
    if (!f || !dst || !last) goto out;
    f->progress = s->progress;
    f->ud = s->ud;
    if (!swap_collect(f, from, 0)) { why(err, errsize, from, NULL); goto out; }
    if (f->stopped) { s->stopped = TRUE; goto out; }
    if (!f->ncoll) { is_strlcpy(err, GS(MSG_NO_GLOW), errsize); goto out; }
    if (plat_exists(to)) {
        if (!plat_scandir(to, one_entry, &used)) { why(err, errsize, to, NULL); goto out; }
        for (i = 1; used; i++) {                            /* never into something that is there */
            char name[24];
            if (i == 1) strcpy(name, "IconPack"); else snprintf(name, sizeof(name), "IconPack%lu", (unsigned long)i);
            is_join(dst, IS_PATHLEN, to, name);
            if (!plat_exists(dst)) { is_strlcpy(to, dst, tosize); break; }
        }
    }
    if (!plat_mkdir(to)) { why(err, errsize, to, NULL); goto out; }
    n = 0;
    start = strlen(to) + 1;
    for (t = 1; t <= ICT_TRASH; t++) {
        if (!s->def[t].path) continue;
        is_join(dst, IS_PATHLEN, to, defname[t]);
        if (export_one(s->def[t].path, t, dst, start, last, err, errsize)) n++; else (*failed)++;
    }
    make_buckets(f);
    for (i = 0; i < f->ncoll; i++) {
        Coll *c = f->coll[i];
        char rel[IS_PATHLEN];
        if (is_default(c->rel, c->name) || !wanted(f, c)) continue;     /* the defaults are in it already */
        pack_path(s, c, rel);
        if (strlen(to) + strlen(rel) + 2 > IS_PATHLEN) { (*failed)++; continue; }
        is_join(dst, IS_PATHLEN, to, rel);
        if (export_one(c->path, c->type, dst, start, last, err, errsize)) n++; else (*failed)++;
        if (s->progress && !s->progress(s->ud, rel, (ULONG)n)) { s->stopped = TRUE; break; }
    }
    if (!s->stopped && !write_list(s, f, to, dst, last)) { why(err, errsize, PACK_LIST, NULL); (*failed)++; }
out:
    if (n < 0 && !err[0] && !s->stopped) plat_error(err, errsize);
    if (f) { swap_free(f); mem_free(f); }
    mem_free(last);
    mem_free(dst);
    return n;
}
