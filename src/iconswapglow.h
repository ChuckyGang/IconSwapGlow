/*
 * iconswapglow.h - everything the parts of IconSwapGlow share.
 *
 *   util.c        strings, paths, CRC
 *   icon.c        one .info file: parse, decode the picture, swap it
 *   swap.c        the collection, the scan, matching, replace and undo
 *   cli.c gui.c   the two front ends
 *   plat_*.c      the operating system (Amiga / Linux)
 */
#ifndef ICONSWAPGLOW_H
#define ICONSWAPGLOW_H

#ifdef ICONSWAPGLOW_HOST
#include "amiga_compat.h"
#else
#include <exec/types.h>
#endif
#include "clib.h"

#define IS_PATHLEN 512
#define IS_NAMELEN 108
#define ICON_MAX   (512UL * 1024UL)      /* larger .info files are left alone */

#ifndef RETURN_OK
#define RETURN_OK    0
#define RETURN_WARN  5
#define RETURN_ERROR 10
#define RETURN_FAIL  20
#endif

/* ---- plat_*.c ----------------------------------------------------------- */
void *mem_alloc(ULONG size);             /* cleared */
void  mem_free(void *p);
void  plat_puts(const char *s);
BOOL  plat_break(void);
/* The whole file in memory (mem_free it), NULL if it cannot be read. */
UBYTE *plat_load(const char *path, ULONG *len);
/* Write a whole file.  An existing file keeps its protection bits and
 * comment, also when it was write protected. */
BOOL  plat_save(const char *path, const UBYTE *data, ULONG len);
typedef struct PFile PFile;
PFile *pf_append(const char *path);      /* create, or go on at the end */
PFile *pf_open(const char *path);        /* to read */
/* How much there was, less than len at the end of the file; -1 = error. */
LONG  pf_read(PFile *f, void *buf, ULONG len);
BOOL  pf_write(PFile *f, const void *buf, ULONG len);
BOOL  pf_close(PFile *f);
BOOL  plat_exists(const char *path);
BOOL  plat_delete(const char *path);
void  plat_defdir(char *buf, ULONG size);  /* the drawer with the default icons */
BOOL  plat_mkdir(const char *path);      /* TRUE also if it is there already */
/* Every plain file and directory (links are skipped); FALSE = cannot read. */
typedef BOOL (*ScanFn)(void *ud, const char *name, BOOL isdir);
BOOL  plat_scandir(const char *dir, ScanFn fn, void *ud);
/* The disk a path is on ("Work:") and the drawer in it ("Foo/Bar", "" at the
 * top), also when it was given as an assign. */
BOOL  plat_volume(const char *path, char *vol, char *inside, ULONG size);
/* How large Workbench writes a name below an icon. */
void  plat_label(const char *s, LONG *w, LONG *h);
LONG  plat_volumes(char name[][64], LONG max);
void  plat_error(char *buf, ULONG size); /* why the last call failed */

/* ---- util.c --------------------------------------------------------------- */
UBYTE is_upper(UBYTE c);
int   is_stricmp(const char *a, const char *b);
int   is_strnicmp(const char *a, const char *b, ULONG n);
void  is_strlcpy(char *dst, const char *src, ULONG size);
void  is_strlcat(char *dst, const char *src, ULONG size);
BOOL  is_contains(const char *s, const char *part);      /* any case */
void  is_trim(char *s);
void  is_join(char *buf, ULONG size, const char *base, const char *name);
BOOL  is_parent(char *path);                             /* FALSE at the top */
const char *is_basename(const char *path);
ULONG is_hash(const char *s);                            /* any case */
ULONG is_crc32(ULONG crc, const void *buf, ULONG len);

/* ---- icon.c --------------------------------------------------------------- */
#define ICT_DISK    1
#define ICT_DRAWER  2
#define ICT_TOOL    3
#define ICT_PROJECT 4
#define ICT_TRASH   5

/* FMT_TRUECOL: an OS 4 picture (ARGB) and nothing that OS 3 icon libraries
 * in general can show: left alone, and never offered as a new picture. */
enum { FMT_OLD, FMT_NEWICON, FMT_GLOW, FMT_TRUECOL };

/* Where the parts of an .info file are; len 0 = not there. */
typedef struct { ULONG off, len; } Part;
typedef struct {
    const UBYTE *d;
    ULONG len;
    UBYTE type, fmt;
    Part  drawer, img1, img2, deftool, tools, toolwin, drawer2, form;
} Icon;

/* Where the icon is in its window, and how far the drawer's own window is
 * scrolled.  icon_place changes only that: d is the whole file. */
#define ICON_POS    58                   /* LONG x, y */
#define ICON_SCROLL (78 + 48)            /* the same, when there is a drawer part */
void icon_place(UBYTE *d, ULONG at, LONG x, LONG y);
/* The picture's size on the Workbench, and the inner width of the drawer's
 * window, 0 = has none. */
void icon_size(const Icon *ic, UWORD *w, UWORD *h, UWORD *win);

BOOL icon_parse(Icon *ic, const UBYTE *d, ULONG len);

/* A decoded picture: one byte per pixel into pal (r,g,b). */
typedef struct {
    UWORD w, h, ncol;
    WORD  transp;                        /* colour number, -1 = none */
    BOOL  screenpens;                    /* old icon: 0-3 are the screen's pens */
    UBYTE *pix;
    UBYTE pal[768];
} Pic;
Pic  *icon_decode(const Icon *ic);
Pic  *icon_decode_planar(const Icon *ic);  /* the old-style picture, whatever else there is */
void  pic_free(Pic *p);

/* The planar picture is what systems without GlowIcons show.  Many GlowIcons
 * have only a dot there, up to 8x8 pixels. */
BOOL  icon_has_planar(const Icon *ic);
/* An icon file with nothing but a planar picture, in the four Workbench
 * colours, made from the colour picture. */
UBYTE *icon_make_planar(const Icon *pic, ULONG *len);
/* The same with our own plain picture for a drawer, a program... */
UBYTE *icon_plain(UBYTE type, ULONG *len);
/* An icon has up to three pictures: planar, NewIcon (in tooltypes), GlowIcon.
 * A new .info file: everything of `base` with the GlowIcon of `pic`, the
 * planar picture of `planar` (NULL = that of pic) and the NewIcon of `ni`
 * (NULL = none). */
UBYTE *icon_swap(const Icon *base, const Icon *pic, const Icon *planar, const Icon *ni, ULONG *len);
/* A NewIcon as a GlowIcon: the same file with that instead. */
UBYTE *icon_to_glow(const Icon *ic, ULONG *len);
/* Only the picture and the type: nothing of what the icon was set to. */
UBYTE *icon_export(const Icon *pic, UBYTE type, ULONG *len);
/* Of the picture only: the same picture gives the same number. */
ULONG icon_piccrc(const Icon *ic);

/* ---- swap.c: the pack ---------------------------------------------------- */
struct Swap;
/* All GlowIcons below from, and the user's default icons, into a drawer:
 * `to` if it is new or empty, else a new drawer IconPack in it (then `to`
 * is changed to that).  Returns how many, -1 = nothing done, see err.
 * A list in it says which icons had which GlowIcon, for swap_put_back. */
LONG swap_export(struct Swap *s, const char *from, char *to, ULONG tosize, ULONG *failed, char *err, ULONG errsize);

/* Give the icons below root that had a GlowIcon when the pack was made that
 * same one again, and no others.  Those that are gone, or are GlowIcons now,
 * are passed over. */
LONG swap_put_back(struct Swap *s, const char *root, const char *pack, ULONG *failed, char *err, ULONG errsize);

/* ---- swap.c --------------------------------------------------------------- */
#define K_DRAWERS   1
#define K_PROGRAMS  2
#define K_DOCUMENTS 4
#define K_DISKS     8
UBYTE type_kind(UBYTE type);             /* K_..., 0 = none of them */

typedef struct Coll {                    /* a GlowIcon to take a picture from */
    char *path;                          /* full path */
    const char *name;                    /* the file name in it */
    const char *rel;                     /* below the collection's drawer */
    ULONG hash, crc;
    UBYTE type, dir;                     /* dir = which collection */
    BOOL  pick;                          /* not of a collection: in Swap.picks */
    struct Coll *next;                   /* same bucket, in the order found */
} Coll;

enum { HOW_NONE, HOW_NAME, HOW_GENERIC, HOW_PICKED, HOW_OWN };
typedef struct {                         /* an icon that can get a picture */
    char *path;                          /* relative to the root */
    const char *name;
    ULONG hash;
    UBYTE type, kind, fmt, how, tick, sel, done;
    UBYTE dot;                           /* has no planar picture, or only a dot */
    Coll *coll;                          /* the new picture, NULL = none */
    Coll *own;                           /* its own NewIcon */
    UWORD w, h, win, label;              /* swap_tidy: icon_size, width of the name */
    LONG x, y;
} Item;

/* What swap_remove_glow gives an icon with only a dot: the plain default icon,
 * one made from the GlowIcon, or nothing: then it keeps its GlowIcon. */
enum { DOT_DEFAULT, DOT_CONVERT, DOT_SKIP };

struct Block;
typedef struct Swap {
    char  root[IS_PATHLEN];
    Coll  def[ICT_TRASH + 1];            /* the user's default icons, by type; */
    char  defpath[ICT_TRASH + 1][IS_PATHLEN]; /* path NULL = none */
    Coll **coll; ULONG ncoll, acoll;
    Coll *bucket[256];                   /* by name, made by swap_match */
    Item **item; ULONG nitem, aitem;
    ULONG nglow, nbad;                   /* GlowIcons already / unreadable */
    BOOL  stopped;
    BOOL  all;                           /* swap_scan: GlowIcons into the list too, never ticked by themselves */
    BOOL  planar;                        /* swap_apply: only add planar pictures */
    BOOL  strip;                         /* swap_apply: take the GlowIcon out */
    UBYTE dots;                          /* DOT_..., for strip */
    ULONG nskip;                         /* swap_remove_glow: left alone, DOT_SKIP */
    UBYTE *plain[ICT_TRASH + 1];         /* the plain default icons, for strip */
    ULONG plainlen[ICT_TRASH + 1];
    /* called often; FALSE = stop */
    BOOL  (*progress)(void *ud, const char *what, ULONG count);
    void *ud;
    BOOL  newicons;                      /* a collection may have NewIcons too */
    Coll *picks;                         /* pictures from anywhere, as long as the items */
    struct Block *cblocks, *iblocks;     /* memory for the names */
} Swap;

void  swap_init(Swap *s);
/* The picture of any icon file, to put in Item.coll.  NULL = it has neither
 * a GlowIcon nor a NewIcon.  Goes away with the items. */
Coll *swap_pick(Swap *s, const char *path);
/* Keep this picture as the default for the type.  FALSE = plat_error(). */
BOOL  swap_set_default(Swap *s, UBYTE type, const Coll *c);
BOOL  swap_clear_default(Swap *s, UBYTE type);           /* swap_match afterwards */
/* Take the defaults from the def_ icons below dir.  When some of them are set
 * already, to another picture, ask_set says what to do: it gets how many are,
 * and how many are empty.  Returns how many were taken, -1 = cannot read or
 * write, FILL_STOPPED = cancelled, nothing changed. */
#define FILL_CANCEL  0
#define FILL_ALL     1
#define FILL_EMPTY   2
#define FILL_STOPPED (-2)
LONG  swap_fill_defaults(Swap *s, const char *dir, LONG (*ask_set)(void *ud, ULONG set, ULONG empty), void *ud);
void  swap_free(Swap *s);
void  swap_free_items(Swap *s);
void  swap_free_coll(Swap *s);
BOOL  swap_collect(Swap *s, const char *dir, UBYTE n);   /* FALSE = cannot read it */
BOOL  swap_scan(Swap *s, const char *root);
/* Suggest a picture for every icon.  generic: kinds (K_...) that get the
 * general picture when nothing has their name. */
void  swap_match(Swap *s, UBYTE generic);
Coll *swap_generic(Swap *s, UBYTE type);
/* Replace the ticked icons of these kinds.  Returns how many; *failed the
 * rest, err the first reason. */
ULONG swap_apply(Swap *s, UBYTE kinds, ULONG *failed, char *err, ULONG errsize);
/* Give the GlowIcons below root that have only a dot as planar picture a
 * proper one: that of the icon with the same name below old, or one made
 * from the colour picture (also when old is NULL).  -1 = see err. */
LONG  swap_add_planar(Swap *s, const char *root, const char *old, ULONG *failed, char *err, ULONG errsize);
/* Take the GlowIcon out of the icons of these kinds below root, so that the
 * planar picture is what is left.  Those with only a dot get that of the icon
 * with the same name below old (NULL = do not look), else what dots says.
 * The user's own default icons are left alone. */
LONG  swap_remove_glow(Swap *s, const char *root, const char *old, UBYTE dots, UBYTE kinds, ULONG *failed, char *err, ULONG errsize);
/* How many swap_remove_glow would find, by the list of swap_scan with `all`,
 * and how many of them have only a dot. */
ULONG swap_count_glow(const Swap *s, ULONG *dots);
/* Put the icons in every drawer below root in neat rows, drawers first, then
 * by name.  Not the disk's own icon and those left out on the Workbench. */
LONG  swap_tidy(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize);
/* Take back the newest replacement below root.  -1 = there is none. */
BOOL  swap_can_undo(const char *root);
LONG  swap_undo(Swap *s, const char *root, ULONG *failed, char *err, ULONG errsize);

#endif
