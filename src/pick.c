/*
 * pick.c - choosing a drawer, and choosing an icon from pictures.
 *
 * The drawer list is our own: asl.library needs Work space and disk access
 * an unattended test has not, and this one looks the same on Linux.
 */
#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#endif
#include "iconswapglow.h"
#include "draw.h"

/* ---- a drawer ------------------------------------------------------------ */
enum { D_SCROLL = 1, D_PATH, D_OPEN, D_PARENT, D_VOLUMES, D_CANCEL, D_OK };

struct DirWin {
    Env  *e;
    List_ l;
    char **name;
    ULONG n, room;
    LONG  cur;
    char  dir[IS_PATHLEN], sel[IS_PATHLEN];
    char  vol[32][64];
    struct Gadget *g_path;
};

static void dw_clear(struct DirWin *d)
{
    ULONG i;
    for (i = 0; i < d->n; i++) mem_free(d->name[i]);
    d->n = 0;
}

static BOOL dw_add(void *ud, const char *name, BOOL isdir)
{
    struct DirWin *d = (struct DirWin *)ud;
    ULONG l = strlen(name) + 1;
    char *c;
    if (!isdir) return TRUE;
    if (d->n >= d->room) {
        ULONG want = d->room ? d->room * 2 : 64;
        char **p = (char **)mem_alloc(want * sizeof(char *));
        if (!p) return FALSE;
        if (d->name) { memcpy(p, d->name, d->n * sizeof(char *)); mem_free(d->name); }
        d->name = p; d->room = want;
    }
    c = (char *)mem_alloc(l);
    if (!c) return FALSE;
    memcpy(c, name, l);
    d->name[d->n++] = c;
    return TRUE;
}

/* Show the drawers in d->dir ("" = the disks). */
static void dw_read(struct DirWin *d)
{
    ULONG i, k;
    dw_clear(d);
    if (!d->dir[0]) {
        LONG n = plat_volumes(d->vol, 32), v;
        for (v = 0; v < n; v++) dw_add(d, d->vol[v], TRUE);
    } else plat_scandir(d->dir, dw_add, d);
    for (i = 1; i < d->n; i++) {
        char *c = d->name[i];
        for (k = i; k > 0 && is_stricmp(d->name[k - 1], c) > 0; k--) d->name[k] = d->name[k - 1];
        d->name[k] = c;
    }
    d->cur = -1;
    d->l.top = 0;
    d->l.total = (LONG)d->n;
    is_strlcpy(d->sel, d->dir, sizeof(d->sel));
    if (d->l.w) { gad_set(d->g_path, d->l.w, GTST_String, (IPTR)d->sel); list_update(&d->l); }
}

static void dw_row(void *ud, LONG i, LONG x, LONG y)
{
    struct DirWin *d = (struct DirWin *)ud;
    struct RastPort *rp = d->l.w->RPort;
    BOOL cur = i == d->cur;
    fill(rp, d->e->pen[cur ? FILLPEN : SHINEPEN], x, y, d->l.width, d->l.rowh);
    if (i < d->l.total) text(d->e, rp, d->e->pen[cur ? FILLTEXTPEN : TEXTPEN], x + 4, y + 1, d->l.width - 8, d->name[i], FALSE);
}

static void dw_select(struct DirWin *d, LONG i)
{
    if (i < 0 || i >= d->l.total) return;
    d->cur = i;
    is_strlcpy(d->sel, d->dir, sizeof(d->sel));
    is_join(d->sel, sizeof(d->sel), d->sel, d->name[i]);
    gad_set(d->g_path, d->l.w, GTST_String, (IPTR)d->sel);
    list_show(&d->l, i);
}

static void dw_open(struct DirWin *d)
{
    if (d->cur < 0) return;
    is_strlcpy(d->dir, d->sel, sizeof(d->dir));
    dw_read(d);
}

BOOL pick_dir(Env *e, const char *title, char *path, ULONG size)
{
    struct DirWin *d = (struct DirWin *)mem_alloc(sizeof(*d));
    struct Gadget *gl = NULL, *g;
    static const LONG bl[6] = { MSG_BTN_OPEN, MSG_BTN_PARENT, MSG_BTN_DISKS, MSG_BTN_CANCEL, MSG_OK };
    LONG ww, wh, y, i, bw, bh = e->fh + 4, last = -1;
    ULONG lsec = 0, lmic = 0;
    BOOL done = FALSE, ok = FALSE;
    if (!d) return FALSE;
    d->e = e;
    ww = e->scr->Width < 480 ? e->scr->Width : 480;
    d->l.e = e; d->l.row = dw_row; d->l.ud = d; d->l.cols = 1;
    d->l.rowh = e->fh + 2;
    i = (e->scr->Height - 4 - e->bt - e->bb - 2 * (bh + PAD) - 2 * PAD - 4) / d->l.rowh;
    d->l.vis = i > 20 ? 20 : i;
    d->l.x = e->bl + PAD + 2; d->l.y = e->bt + PAD + 2;
    d->l.width = ww - e->bl - e->br - 2 * PAD - SCROLLW - 4;
    g = CreateContext(&gl);
    g = d->l.scroll = mk_scroller(e, g, D_SCROLL, d->l.x + d->l.width + 2, d->l.y - 2, d->l.vis * d->l.rowh + 4);
    y = d->l.y + d->l.vis * d->l.rowh + 2 + PAD;
    g = d->g_path = mk(e, g, STRING_KIND, NULL, D_PATH, 0, e->bl + PAD, y, ww - e->bl - e->br - 2 * PAD, bh,
                       GTST_MaxChars, IS_PATHLEN - 1, 0, 0, 0, 0);
    y += bh + PAD;
    bw = (ww - e->bl - e->br - 6 * PAD) / 5;
    for (i = 0; i < 5; i++)
        g = mk(e, g, BUTTON_KIND, GS(bl[i]), (UWORD)(D_OPEN + i), PLACETEXT_IN, e->bl + PAD + i * (bw + PAD), y, bw, bh, 0, 0, 0, 0, 0, 0);
    wh = y + bh + PAD + e->bb;
    if (g) d->l.w = win_open(e, title, ww, wh, gl);
    if (d->l.w) {
        box(e, d->l.w->RPort, d->l.x - 2, d->l.y - 2, d->l.width + 4, d->l.vis * d->l.rowh + 4);
        /* start beside the last choice, with it selected */
        is_strlcpy(d->dir, path, sizeof(d->dir));
        if (d->dir[0]) {
            char *was = (char *)mem_alloc(IS_PATHLEN);
            if (was) is_strlcpy(was, d->dir, IS_PATHLEN);
            if (!is_parent(d->dir)) d->dir[0] = 0;
            dw_read(d);
            for (i = 0; was && i < (LONG)d->n; i++)
                if (!is_stricmp(d->name[i], d->dir[0] ? is_basename(was) : was)) dw_select(d, i);
            mem_free(was);
        } else dw_read(d);
        ok = FALSE;
    } else done = TRUE;
    while (!done) {
        struct IntuiMessage *m;
        WaitPort(d->l.w->UserPort);
        while (!done && (m = GT_GetIMsg(d->l.w->UserPort)) != NULL) {
            ULONG cls = m->Class, sec = m->Seconds, mic = m->Micros;
            UWORD code = m->Code;
            WORD mx = m->MouseX, my = m->MouseY;
            struct Gadget *gad = (struct Gadget *)m->IAddress;
            GT_ReplyIMsg(m);
            switch (cls) {
            case IDCMP_CLOSEWINDOW: done = TRUE; break;
            case IDCMP_REFRESHWINDOW:
                GT_BeginRefresh(d->l.w);
                box(e, d->l.w->RPort, d->l.x - 2, d->l.y - 2, d->l.width + 4, d->l.vis * d->l.rowh + 4);
                list_draw(&d->l);
                GT_EndRefresh(d->l.w, TRUE);
                break;
            case IDCMP_VANILLAKEY:
                if (code == 27) done = TRUE;
                else if (code == 13) dw_open(d);
                break;
            case IDCMP_RAWKEY:
                if (code == 0x4C) dw_select(d, d->cur > 0 ? d->cur - 1 : 0);
                if (code == 0x4D) dw_select(d, d->cur + 1 < d->l.total ? d->cur + 1 : d->cur);
                if (code == 0x7A) { d->l.top -= 3; list_update(&d->l); }
                if (code == 0x7B) { d->l.top += 3; list_update(&d->l); }
                break;
            case IDCMP_MOUSEBUTTONS:
                if (code != SELECTDOWN || (i = list_at(&d->l, mx, my)) < 0) break;
                if (i == last && i == d->cur && DoubleClick(lsec, lmic, sec, mic)) { last = -1; dw_open(d); break; }
                last = i; lsec = sec; lmic = mic;
                dw_select(d, i);
                break;
            case IDCMP_GADGETDOWN: case IDCMP_MOUSEMOVE:
                if (gad == d->l.scroll) { d->l.top = code; list_draw(&d->l); }
                break;
            case IDCMP_GADGETUP:
                switch (gad->GadgetID) {
                case D_SCROLL: d->l.top = code; list_draw(&d->l); break;
                case D_OPEN: dw_open(d); break;
                case D_PARENT: if (!is_parent(d->dir)) d->dir[0] = 0; dw_read(d); break;
                case D_VOLUMES: d->dir[0] = 0; dw_read(d); break;
                case D_CANCEL: done = TRUE; break;
                case D_PATH: if (code == 9) break;        /* Tab, not Return */ /* fall through */
                case D_OK:
                    is_strlcpy(d->sel, gad_string(d->g_path), sizeof(d->sel));
                    is_trim(d->sel);
                    if (!d->sel[0]) break;
                    is_strlcpy(path, d->sel, size);
                    ok = done = TRUE;
                    break;
                }
                break;
            }
        }
    }
    if (d->l.w) CloseWindow(d->l.w);
    if (gl) FreeGadgets(gl);
    dw_clear(d);
    mem_free(d->name);
    mem_free(d);
    return ok;
}

/* ---- an icon, by its picture ------------------------------------------------
 * Two views in one window: the pictures of the collection, or what is in a
 * drawer, to walk through all disks. */
enum { P_SCROLL = 1, P_KIND, P_NAME, P_CANCEL, P_USE, P_DEFAULT, P_VIEW, P_PATH, P_OPEN, P_PARENT, P_DISKS };
#define MAXPICS 160                      /* pictures kept in memory */

struct Cell {
    Coll *c;                             /* of the collection, or: */
    char *name;                          /* an .info file, or a drawer or disk */
    Pic  *pic;
    LONG  next;
    UBYTE dir, tried, fmt;
};
struct PicWin {
    Env  *e;
    Swap *s;
    List_ l;
    struct Cell *cell;
    LONG  room, cur, npics, picw, pich;
    LONG  infoy;
    struct Gadget *g_name, *g_kind, *g_path, *g_nav[3];
    UBYTE kind;
    BOOL  disks;                         /* the view */
    const char *filter;
    char  vol[32][64];
};
static char last_dir[IS_PATHLEN];        /* where the user was, for the next time */
static BOOL last_disks;

static void pw_drop_pics(struct PicWin *p, BOOL all)
{
    LONG i, from = p->l.top * p->l.cols, to = from + p->l.vis * p->l.cols;
    for (i = 0; i < p->l.total; i++)
        if (p->cell[i].pic && (all || i < from || i >= to)) {
            pic_free(p->cell[i].pic);
            p->cell[i].pic = NULL; p->cell[i].tried = FALSE;
            p->npics--;
        }
}

static void pw_clear(struct PicWin *p)
{
    LONG i;
    pw_drop_pics(p, TRUE);
    for (i = 0; i < p->l.total; i++) mem_free(p->cell[i].name);
    p->l.total = p->l.top = 0;
    p->cur = -1;
}

static struct Cell *pw_new(struct PicWin *p)
{
    struct Cell *c;
    if (p->l.total >= p->room) {
        LONG want = p->room ? p->room * 2 : 128;
        c = (struct Cell *)mem_alloc((ULONG)want * sizeof(struct Cell));
        if (!c) return NULL;
        if (p->cell) { memcpy(c, p->cell, (ULONG)p->l.total * sizeof(struct Cell)); mem_free(p->cell); }
        p->cell = c; p->room = want;
    }
    c = &p->cell[p->l.total++];
    memset(c, 0, sizeof(*c));
    return c;
}

static const char *cell_name(const struct Cell *c) { return c->c ? c->c->name : c->name; }

/* The drawers first, then by name. */
static int cell_cmp(const struct Cell *a, const struct Cell *b)
{
    if (a->dir != b->dir) return a->dir ? -1 : 1;
    return is_stricmp(cell_name(a), cell_name(b));
}

static void pw_sort(struct PicWin *p)
{
    LONG gap, a, b;
    for (gap = p->l.total / 2; gap; gap /= 2)
        for (a = gap; a < p->l.total; a++) {
            struct Cell c = p->cell[a];
            for (b = a; b >= gap && cell_cmp(&p->cell[b - gap], &c) > 0; b -= gap) p->cell[b] = p->cell[b - gap];
            p->cell[b] = c;
        }
}

static void fill_coll(struct PicWin *p)
{
    ULONG i;
    LONG a, head[256];                                      /* chains of cells by picture */
    for (a = 0; a < 256; a++) head[a] = -1;
    for (i = 1; i <= ICT_TRASH + p->s->ncoll; i++) {        /* the default icons first */
        Coll *c = i <= ICT_TRASH ? &p->s->def[i] : p->s->coll[i - ICT_TRASH - 1];
        struct Cell *n;
        if (!c->path) continue;
        if (p->kind && type_kind(c->type) != p->kind) continue;
        if (p->filter[0] && !is_contains(c->name, p->filter)) continue;
        for (a = head[c->crc & 255]; a >= 0; a = p->cell[a].next) if (p->cell[a].c->crc == c->crc) break;
        if (a >= 0) continue;                              /* each picture once */
        n = pw_new(p);
        if (!n) return;
        n->next = head[c->crc & 255];
        head[c->crc & 255] = p->l.total - 1;
        n->c = c;
    }
}

static BOOL add_entry(void *ud, const char *name, BOOL isdir)
{
    struct PicWin *p = (struct PicWin *)ud;
    ULONG l = strlen(name);
    char *copy;
    struct Cell *c;
    if (!isdir && (l < 6 || is_stricmp(name + l - 5, ".info"))) return TRUE;
    if (!isdir && p->filter[0] && !is_contains(name, p->filter)) return TRUE;
    copy = (char *)mem_alloc(l + 1);
    if (!copy) return FALSE;
    memcpy(copy, name, l + 1);
    c = pw_new(p);
    if (!c) { mem_free(copy); return FALSE; }
    c->name = copy;
    c->dir = isdir != 0;
    return TRUE;
}

/* The icon of a drawer is shown with the drawer, not once more. */
static void drop_twins(struct PicWin *p)
{
    LONG i, n, dirs = 0;
    while (dirs < p->l.total && p->cell[dirs].dir) dirs++;
    for (i = n = dirs; i < p->l.total; i++) {
        char *s = p->cell[i].name, *dot = s + strlen(s) - 5;
        LONG lo = 0, hi = dirs, r = 1;
        *dot = 0;
        while (lo < hi && r) {
            LONG mid = (lo + hi) / 2;
            r = is_stricmp(p->cell[mid].name, s);
            if (r < 0) lo = mid + 1; else hi = mid;
        }
        *dot = '.';
        if (!r) mem_free(s); else p->cell[n++] = p->cell[i];
    }
    p->l.total = n;
}

static void pw_text(struct PicWin *p, const char *s, BOOL tail)
{
    struct RastPort *rp = p->l.w->RPort;
    LONG x = p->e->bl + PAD, w = p->l.w->Width - p->e->bl - p->e->br - 2 * PAD;
    fill(rp, p->e->pen[BACKGROUNDPEN], x, p->infoy, w, p->e->fh);
    text(p->e, rp, p->e->pen[TEXTPEN], x, p->infoy, w, s, tail);
}

/* The icon file of a cell. */
static void cell_path(const struct Cell *c, char *buf)
{
    if (c->c) { is_strlcpy(buf, c->c->path, IS_PATHLEN); return; }
    is_join(buf, IS_PATHLEN, last_dir, c->name);
    if (!c->dir) return;
    if (!last_dir[0]) is_join(buf, IS_PATHLEN, buf, "Disk.info");
    else is_strlcat(buf, ".info", IS_PATHLEN);
}

static BOOL can_use(const struct Cell *c) { return c->c || c->fmt == FMT_GLOW || c->fmt == FMT_NEWICON; }

static void pw_info(struct PicWin *p)
{
    char buf[IS_PATHLEN + 80];
    struct Cell *c = p->cur >= 0 ? &p->cell[p->cur] : NULL;
    if (c && !c->dir && !can_use(c)) { pw_text(p, GS(MSG_NO_COLOUR), FALSE); return; }
    if (c && c->dir) is_join(buf, IS_PATHLEN, last_dir, c->name);
    else if (c) cell_path(c, buf);
    else if (p->disks) is_strlcpy(buf, GS(MSG_BROWSE_HELP), sizeof(buf));
    else snprintf(buf, sizeof(buf), GS(MSG_PICTURES), (unsigned long)p->l.total);
    pw_text(p, buf, c != NULL);
}

/* Show the view again.  from: the drawer to select, NULL = none. */
static void pw_fill(struct PicWin *p, const char *from)
{
    BOOL ok = TRUE;
    LONG i;
    pw_clear(p);
    p->filter = gad_string(p->g_name);
    if (!p->disks) fill_coll(p);
    else if (last_dir[0]) ok = plat_scandir(last_dir, add_entry, p);
    else {
        LONG n = plat_volumes(p->vol, 32);
        for (i = 0; i < n; i++) add_entry(p, p->vol[i], TRUE);
    }
    pw_sort(p);
    if (p->disks) drop_twins(p);
    gad_set(p->g_path, p->l.w, GTST_String, (IPTR)last_dir);
    for (i = 0; from && i < p->l.total; i++)
        if (p->cell[i].dir && !is_stricmp(p->cell[i].name, from)) { p->cur = i; break; }
    if (p->cur >= 0) list_show(&p->l, p->cur); else list_update(&p->l);
    if (ok) pw_info(p);
    else {
        char b[IS_PATHLEN + 80];
        snprintf(b, sizeof(b), GS(MSG_CANNOT_READ), last_dir);
        pw_text(p, b, FALSE);
    }
}

static void pw_view(struct PicWin *p)
{
    LONG i;
    last_disks = p->disks;
    gad_set(p->g_kind, p->l.w, GA_Disabled, p->disks);      /* would have to read every icon first */
    gad_set(p->g_path, p->l.w, GA_Disabled, !p->disks);
    for (i = 0; i < 3; i++) gad_set(p->g_nav[i], p->l.w, GA_Disabled, !p->disks);
    pw_fill(p, NULL);
}

static void pw_open(struct PicWin *p)
{
    if (!p->disks || p->cur < 0 || !p->cell[p->cur].dir) return;
    if (strlen(last_dir) + strlen(p->cell[p->cur].name) + 8 > IS_PATHLEN) return;
    is_join(last_dir, sizeof(last_dir), last_dir, p->cell[p->cur].name);
    pw_fill(p, NULL);
}

static void pw_parent(struct PicWin *p)
{
    char was[IS_PATHLEN], *from;
    if (!p->disks || !last_dir[0]) return;
    is_strlcpy(was, last_dir, sizeof(was));
    if (is_parent(last_dir)) from = (char *)is_basename(was);
    else { last_dir[0] = 0; from = was; }
    pw_fill(p, from);
}

/* The picture that is selected, NULL = there is none to copy. */
static Coll *pw_use(struct PicWin *p)
{
    struct Cell *c = p->cur >= 0 ? &p->cell[p->cur] : NULL;
    char path[IS_PATHLEN];
    Coll *r = NULL;
    if (!c) return NULL;
    if (c->c) return c->c;
    cell_path(c, path);
    if (can_use(c)) r = swap_pick(p->s, path);
    if (!r) pw_text(p, GS(MSG_NO_COLOUR), FALSE);
    return r;
}

/* For a drawer without an icon. */
static void draw_folder(Env *e, struct RastPort *rp, LONG x, LONG y, LONG w, LONG h)
{
    x += (w - 44) / 2; y += (h - 28) / 2;
    fill(rp, e->pen[TEXTPEN], x, y, 18, 6);
    fill(rp, e->pen[TEXTPEN], x, y + 4, 44, 24);
    fill(rp, e->pen[FILLPEN], x + 1, y + 1, 16, 5);
    fill(rp, e->pen[FILLPEN], x + 1, y + 5, 42, 22);
}

static void pw_cell(void *ud, LONG i, LONG x, LONG y)
{
    struct PicWin *p = (struct PicWin *)ud;
    Env *e = p->e;
    struct RastPort *rp = p->l.w->RPort;
    LONG w = p->l.width / p->l.cols, tw;
    char name[IS_PATHLEN];
    BOOL cur = i == p->cur;
    struct Cell *c;
    if (i >= p->l.total) { fill(rp, e->pen[BACKGROUNDPEN], x, y, w, p->l.rowh); return; }
    c = &p->cell[i];
    if (!c->tried) {
        if (p->npics >= MAXPICS) pw_drop_pics(p, FALSE);
        cell_path(c, name);
        c->pic = load_pic_fmt(name, &c->fmt);
        c->tried = TRUE;
        if (c->pic) p->npics++;
    }
    draw_pic(e, rp, c->pic, x, y, w, p->pich);
    if (c->dir && !c->pic) draw_folder(e, rp, x, y, w, p->pich);
    is_strlcpy(name, cell_name(c), sizeof(name) - 1);
    if (!c->dir) name[strlen(name) - 5] = 0;                /* .info */
    else if (last_dir[0]) is_strlcat(name, "/", sizeof(name));
    fill(rp, e->pen[cur ? FILLPEN : BACKGROUNDPEN], x, y + p->pich, w, p->l.rowh - p->pich);
    tw = textw(e, name);
    text(e, rp, e->pen[cur ? FILLTEXTPEN : TEXTPEN], x + (tw < w - 4 ? (w - tw) / 2 : 2), y + p->pich + 1, w - 4, name, FALSE);
}

/* The selected picture becomes the default of the kind that is shown. */
static void pw_default(struct PicWin *p)
{
    LONG msg = MSG_DISKS;
    char buf[IS_PATHLEN + 200], why[100];
    Coll *c = pw_use(p);
    UBYTE t;
    if (!c) return;
    t = c->type;
    if (p->kind && type_kind(t) != p->kind)
        t = p->kind == K_DRAWERS ? ICT_DRAWER : p->kind == K_PROGRAMS ? ICT_TOOL : p->kind == K_DOCUMENTS ? ICT_PROJECT : ICT_DISK;
    if (t == ICT_DRAWER) msg = MSG_DRAWERS;
    if (t == ICT_TOOL) msg = MSG_PROGRAMS;
    if (t == ICT_PROJECT) msg = MSG_DOCUMENTS;
    if (swap_set_default(p->s, t, c)) snprintf(buf, sizeof(buf), GS(MSG_DEFAULT_SET), GS(msg), p->s->defpath[t]);
    else {
        plat_error(why, sizeof(why));
        snprintf(buf, sizeof(buf), GS(MSG_DEFAULT_FAIL), p->s->defpath[t], why);
    }
    pw_text(p, buf, FALSE);
}

static void pw_select(struct PicWin *p, LONG i)
{
    LONG old = p->cur, top = p->l.top;
    if (i < 0 || i >= p->l.total) return;
    p->cur = i;
    if (i / p->l.cols < top || i / p->l.cols >= top + p->l.vis) list_show(&p->l, i);
    else {                                                  /* only the two that changed */
        LONG k, w = p->l.width / p->l.cols;
        for (k = 0; k < 2; k++, old = i)
            if (old >= top * p->l.cols && old < (top + p->l.vis) * p->l.cols)
                pw_cell(p, old, p->l.x + old % p->l.cols * w, p->l.y + (old / p->l.cols - top) * p->l.rowh);
    }
    pw_info(p);
}

Coll *pick_icon(Env *e, Swap *s, UBYTE kind, BOOL defbtn)
{
    static const UBYTE kinds[5] = { K_DRAWERS, K_PROGRAMS, K_DOCUMENTS, K_DISKS, 0 };
    static const LONG nav[3] = { MSG_BTN_OPEN, MSG_BTN_PARENT, MSG_BTN_DISKS };
    const char *labels[6], *views[3];
    struct PicWin *p = (struct PicWin *)mem_alloc(sizeof(*p));
    struct Gadget *gl = NULL, *g;
    LONG ww, wh, x, y, i, h, bh = e->fh + 4, last = -1;
    ULONG lsec = 0, lmic = 0;
    BOOL done = FALSE;
    Coll *res = NULL;
    if (!p) return NULL;
    p->e = e; p->s = s; p->kind = kind; p->cur = -1;
    p->disks = !s->ncoll || last_disks;
    if (!last_dir[0] && s->ncoll) {                          /* start in the collection */
        const Coll *c = s->coll[0];
        ULONG n = strlen(c->path) - strlen(c->rel);
        if (n > 1 && c->path[n - 1] == '/') n--;
        if (n < sizeof(last_dir)) { memcpy(last_dir, c->path, n); last_dir[n] = 0; }
    }
    views[0] = GS(MSG_VIEW_COLL); views[1] = GS(MSG_VIEW_DISKS); views[2] = NULL;
    labels[0] = GS(MSG_DRAWERS); labels[1] = GS(MSG_PROGRAMS); labels[2] = GS(MSG_DOCUMENTS);
    labels[3] = GS(MSG_DISKS); labels[4] = GS(MSG_ALL_KINDS); labels[5] = NULL;

    ww = e->scr->Width < 720 ? e->scr->Width : 720;
    p->l.e = e; p->l.row = pw_cell; p->l.ud = p;
    p->picw = 88; p->pich = 58;
    p->l.rowh = p->pich + e->fh + 4;
    p->l.x = e->bl + PAD + 2; p->l.y = e->bt + 3 * PAD + 2 * bh + 2;
    p->l.width = ww - e->bl - e->br - 2 * PAD - SCROLLW - 4;
    p->l.cols = p->l.width / p->picw;
    if (p->l.cols < 1) p->l.cols = 1;
    h = e->scr->Height - 4 - p->l.y - 2 - PAD - e->fh - PAD - bh - PAD - e->bb;
    if (h < 2 * p->l.rowh && h >= 2 * (40 + e->fh + 4)) {    /* 200-256 lines: two lower rows */
        p->l.rowh = h / 2;
        p->pich = p->l.rowh - e->fh - 4;
    }
    p->l.vis = h / p->l.rowh;
    if (p->l.vis > 6) p->l.vis = 6;
    if (p->l.vis < 1) p->l.vis = 1;
    g = CreateContext(&gl);
    for (i = 0; i < 4 && kinds[i] != kind; i++) ;
    x = e->bl + PAD;
    h = textw(e, views[0]) > textw(e, views[1]) ? textw(e, views[0]) : textw(e, views[1]);
    g = mk(e, g, CYCLE_KIND, NULL, P_VIEW, 0, x, e->bt + PAD, h + 40, bh, GTCY_Labels, (IPTR)views, GTCY_Active, (IPTR)(p->disks != 0), 0, 0);
    x += h + 40 + PAD;
    h = 0;
    { LONG k; for (k = 0; k < 5; k++) if (textw(e, labels[k]) > h) h = textw(e, labels[k]); }
    g = p->g_kind = mk(e, g, CYCLE_KIND, NULL, P_KIND, 0, x, e->bt + PAD, h + 40, bh, GTCY_Labels, (IPTR)labels, GTCY_Active, (IPTR)i, 0, 0);
    x += h + 40 + 3 * PAD + textw(e, GS(MSG_NAME_HAS)) + 8;
    g = p->g_name = mk(e, g, STRING_KIND, GS(MSG_NAME_HAS), P_NAME, PLACETEXT_LEFT, x, e->bt + PAD,
                       ww - e->br - PAD - x, bh, GTST_MaxChars, 60, 0, 0, 0, 0);
    x = e->bl + PAD;
    h = 0;
    for (y = 0; y < 3; y++) if (textw(e, GS(nav[y])) > h) h = textw(e, GS(nav[y]));
    y = e->bt + 2 * PAD + bh;
    { LONG k; for (k = 0; k < 3; k++, x += h + 16 + PAD)
        g = p->g_nav[k] = mk(e, g, BUTTON_KIND, GS(nav[k]), (UWORD)(P_OPEN + k), PLACETEXT_IN, x, y, h + 16, bh, 0, 0, 0, 0, 0, 0); }
    g = p->g_path = mk(e, g, STRING_KIND, NULL, P_PATH, 0, x, y, ww - e->br - PAD - x, bh, GTST_MaxChars, IS_PATHLEN - 1, 0, 0, 0, 0);
    g = p->l.scroll = mk_scroller(e, g, P_SCROLL, p->l.x + p->l.width + 2, p->l.y - 2, p->l.vis * p->l.rowh + 4);
    y = p->infoy = p->l.y + p->l.vis * p->l.rowh + 2 + PAD;
    y += e->fh + PAD;
    h = (ww - e->bl - e->br - 4 * PAD) / 3;
    if (h > 160) h = 160;
    g = mk(e, g, BUTTON_KIND, GS(MSG_BTN_USE), P_USE, PLACETEXT_IN, e->bl + PAD, y, h, bh, 0, 0, 0, 0, 0, 0);
    if (defbtn) g = mk(e, g, BUTTON_KIND, GS(MSG_BTN_DEFAULT), P_DEFAULT, PLACETEXT_IN, (ww - h) / 2, y, h, bh, 0, 0, 0, 0, 0, 0);
    g = mk(e, g, BUTTON_KIND, GS(MSG_BTN_CANCEL), P_CANCEL, PLACETEXT_IN, ww - e->br - PAD - h, y, h, bh, 0, 0, 0, 0, 0, 0);
    wh = y + bh + PAD + e->bb;
    if (g) p->l.w = win_open(e, GS(MSG_TITLE_PICK), ww, wh, gl);
    if (p->l.w) {
        box(e, p->l.w->RPort, p->l.x - 2, p->l.y - 2, p->l.width + 4, p->l.vis * p->l.rowh + 4);
        fill(p->l.w->RPort, e->pen[BACKGROUNDPEN], p->l.x, p->l.y, p->l.width, p->l.vis * p->l.rowh);
        i = last_disks;
        pw_view(p);
        if (!s->ncoll) last_disks = (BOOL)i;                 /* that was not the user's choice */
    } else done = TRUE;
    while (!done) {
        struct IntuiMessage *m;
        LONG newtop = -1;                       /* pictures come from disk: draw only the last place */
        WaitPort(p->l.w->UserPort);
        while (!done && (m = GT_GetIMsg(p->l.w->UserPort)) != NULL) {
            ULONG cls = m->Class, sec = m->Seconds, mic = m->Micros;
            UWORD code = m->Code;
            WORD mx = m->MouseX, my = m->MouseY;
            struct Gadget *gad = (struct Gadget *)m->IAddress;
            GT_ReplyIMsg(m);
            if ((cls == IDCMP_GADGETDOWN || cls == IDCMP_MOUSEMOVE || cls == IDCMP_GADGETUP) && gad == p->l.scroll) {
                newtop = code;
                continue;
            }
            switch (cls) {
            case IDCMP_CLOSEWINDOW: done = TRUE; break;
            case IDCMP_REFRESHWINDOW:
                GT_BeginRefresh(p->l.w);
                box(e, p->l.w->RPort, p->l.x - 2, p->l.y - 2, p->l.width + 4, p->l.vis * p->l.rowh + 4);
                list_draw(&p->l);
                pw_info(p);
                GT_EndRefresh(p->l.w, TRUE);
                break;
            case IDCMP_VANILLAKEY:
                if (code == 27) done = TRUE;
                else if (code == 8) pw_parent(p);
                else if (code == 13 && p->cur >= 0) {
                    if (p->cell[p->cur].dir) pw_open(p);
                    else done = (res = pw_use(p)) != NULL;
                    last = -1;
                }
                break;
            case IDCMP_RAWKEY:
                switch (code) {
                case 0x4C: pw_select(p, p->cur - p->l.cols); break;
                case 0x4D: pw_select(p, p->cur < 0 ? 0 : p->cur + p->l.cols); break;
                case 0x4E: pw_select(p, p->cur + 1); break;
                case 0x4F: pw_select(p, p->cur - 1); break;
                case 0x7A: p->l.top--; list_update(&p->l); break;
                case 0x7B: p->l.top++; list_update(&p->l); break;
                }
                break;
            case IDCMP_MOUSEBUTTONS:
                if (code != SELECTDOWN || (i = list_at(&p->l, mx, my)) < 0) break;
                if (i == last && DoubleClick(lsec, lmic, sec, mic)) {
                    last = -1;
                    if (p->cell[i].dir) pw_open(p);
                    else done = (res = pw_use(p)) != NULL;
                    break;
                }
                last = i; lsec = sec; lmic = mic;
                pw_select(p, i);
                break;
            case IDCMP_GADGETUP:
                switch (gad->GadgetID) {
                case P_KIND: p->kind = kinds[code > 4 ? 4 : code];          /* fall through */
                case P_NAME: pw_fill(p, NULL); last = -1; break;
                case P_VIEW: p->disks = code != 0; pw_view(p); last = -1; break;
                case P_OPEN: pw_open(p); last = -1; break;
                case P_PARENT: pw_parent(p); last = -1; break;
                case P_DISKS: last_dir[0] = 0; pw_fill(p, NULL); last = -1; break;
                case P_PATH:
                    if (code == 9) break;                    /* Tab, not Return */
                    is_strlcpy(last_dir, gad_string(p->g_path), sizeof(last_dir));
                    is_trim(last_dir);
                    pw_fill(p, NULL);
                    last = -1;
                    break;
                case P_CANCEL: done = TRUE; break;
                case P_DEFAULT: pw_default(p); break;
                case P_USE: done = (res = pw_use(p)) != NULL; break;
                }
                break;
            }
        }
        if (newtop >= 0 && !done && newtop != p->l.top) { p->l.top = newtop; list_draw(&p->l); }
    }
    if (p->l.w) CloseWindow(p->l.w);
    if (gl) FreeGadgets(gl);
    pw_clear(p);
    mem_free(p->cell);
    mem_free(p);
    return res;
}

/* ---- the default icons ------------------------------------------------------ */
enum { F_CLEAR = 10, F_FILL = 20, F_OK };           /* and ICT_... = choose */

LONG default_icons(Env *e, Swap *s, const char *note)
{
    static const UBYTE type[5] = { ICT_DRAWER, ICT_TOOL, ICT_PROJECT, ICT_DISK, ICT_TRASH };
    static const LONG label[5] = { MSG_DRAWERS, MSG_PROGRAMS, MSG_DOCUMENTS, MSG_DISKS, MSG_TRASHCAN };
    struct Gadget *gl = NULL, *g, *clear[5];
    struct Window *w;
    LONG ww = e->scr->Width < 640 ? e->scr->Width : 640, x0 = e->bl + PAD, bh = e->fh + 4;
    LONG cw = (ww - e->bl - e->br - 6 * PAD) / 5, py = e->bt + PAD + e->fh + 1, ph = 62;
    LONG y = py + ph + PAD, ty, bw, i, res = -1;
    char msg[200];
    is_strlcpy(msg, note ? note : GS(MSG_DEFAULTS_HELP), sizeof(msg));
    g = CreateContext(&gl);
    for (i = 0; i < 5; i++) {
        g = mk(e, g, BUTTON_KIND, GS(MSG_BTN_CHOOSE), type[i], PLACETEXT_IN, x0 + i * (cw + PAD), y, cw, bh, 0, 0, 0, 0, 0, 0);
        g = clear[i] = mk(e, g, BUTTON_KIND, GS(MSG_BTN_CLEAR), (UWORD)(F_CLEAR + type[i]), PLACETEXT_IN, x0 + i * (cw + PAD), y + bh + 2, cw, bh,
                          GA_Disabled, !s->def[type[i]].path, 0, 0, 0, 0);
    }
    ty = y + 2 * bh + 2 + PAD;
    y = ty + e->fh + PAD;
    bw = textw(e, GS(MSG_BTN_FILL)) + 20;
    g = mk(e, g, BUTTON_KIND, GS(MSG_BTN_FILL), F_FILL, PLACETEXT_IN, x0, y, bw, bh, 0, 0, 0, 0, 0, 0);
    g = mk(e, g, BUTTON_KIND, GS(MSG_OK), F_OK, PLACETEXT_IN, ww - e->br - PAD - cw, y, cw, bh, 0, 0, 0, 0, 0, 0);
    w = g ? win_open(e, GS(MSG_TITLE_DEFAULTS), ww, y + bh + PAD + e->bb, gl) : NULL;
    if (!w) { if (gl) FreeGadgets(gl); return 0; }
    for (;;) {
        struct RastPort *rp = w->RPort;
        struct IntuiMessage *m;
        BOOL draw = FALSE;
        for (i = 0; i < 5; i++) {
            LONG x = x0 + i * (cw + PAD);
            Pic *p = s->def[type[i]].path ? load_pic(s->def[type[i]].path) : NULL;
            text(e, rp, e->pen[TEXTPEN], x, e->bt + PAD, cw, GS(label[i]), FALSE);
            box(e, rp, x, py, cw, ph);
            draw_pic(e, rp, p, x + 2, py + 2, cw - 4, ph - 4);
            pic_free(p);
        }
        fill(rp, e->pen[BACKGROUNDPEN], x0, ty, ww - e->br - PAD - x0, e->fh);
        text(e, rp, e->pen[TEXTPEN], x0, ty, ww - e->br - PAD - x0, msg, FALSE);
        while (res < 0 && !draw) {
            WaitPort(w->UserPort);
            while (res < 0 && !draw && (m = GT_GetIMsg(w->UserPort)) != NULL) {
                ULONG cls = m->Class;
                UWORD code = m->Code;
                struct Gadget *gad = (struct Gadget *)m->IAddress;
                GT_ReplyIMsg(m);
                if (cls == IDCMP_CLOSEWINDOW || (cls == IDCMP_VANILLAKEY && (code == 27 || code == 13))) res = 0;
                else if (cls == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(w); GT_EndRefresh(w, TRUE); draw = TRUE; }
                else if (cls == IDCMP_GADGETUP) {
                    UWORD id = gad->GadgetID;
                    if (id == F_OK) res = 0;
                    else if (id == F_FILL) res = DEF_FILL;
                    else if (id <= ICT_TRASH) res = id;
                    else {
                        if (!swap_clear_default(s, (UBYTE)(id - F_CLEAR))) plat_error(msg, sizeof(msg));
                        for (i = 0; i < 5; i++) gad_set(clear[i], w, GA_Disabled, !s->def[type[i]].path);
                        draw = TRUE;
                    }
                }
            }
        }
        if (res >= 0) break;
    }
    CloseWindow(w);
    FreeGadgets(gl);
    return res;
}
