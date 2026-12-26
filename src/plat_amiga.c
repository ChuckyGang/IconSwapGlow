/* plat_amiga.c - the operating system: AmigaOS 3.0+. */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <graphics/gfxbase.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include <proto/graphics.h>
#include <proto/diskfont.h>

#include "iconswapglow.h"

extern struct ExecBase   *SysBase;
extern struct DosLibrary *DOSBase;
static LONG lasterr;
extern struct GfxBase    *GfxBase;            /* main.c closes it */
struct Library *DiskfontBase;

void *mem_alloc(ULONG size) { return AllocVec(size ? size : 1, MEMF_ANY | MEMF_CLEAR); }
void  mem_free(void *p) { if (p) FreeVec(p); }

void plat_puts(const char *s)
{
    BPTR out = Output();
    if (out) Write(out, (APTR)s, (LONG)strlen(s));
}

BOOL plat_break(void) { return (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) != 0; }

void plat_error(char *buf, ULONG size)
{
    buf[0] = 0;
    if (lasterr) Fault(lasterr, NULL, (STRPTR)buf, (LONG)size);
    if (!buf[0]) snprintf(buf, size, "error %ld", lasterr);
}

UBYTE *plat_load(const char *path, ULONG *len)
{
    BPTR f = Open((STRPTR)path, MODE_OLDFILE);
    LONG n = -1;
    UBYTE *d = NULL;
    *len = 0;
    if (!f) { lasterr = IoErr(); return NULL; }
    if (Seek(f, 0, OFFSET_END) >= 0) n = Seek(f, 0, OFFSET_BEGINNING);
    if (n < 0) lasterr = IoErr();
    else if ((ULONG)n > 16UL * 1024 * 1024) lasterr = ERROR_OBJECT_TOO_LARGE;
    else if ((d = (UBYTE *)mem_alloc((ULONG)n)) == NULL) lasterr = ERROR_NO_FREE_STORE;
    else if (Read(f, d, n) != n) { lasterr = IoErr(); mem_free(d); d = NULL; }
    else *len = (ULONG)n;
    Close(f);
    return d;
}

BOOL plat_save(const char *path, const UBYTE *data, ULONG len)
{
    struct FileInfoBlock *fib = (struct FileInfoBlock *)AllocDosObject(DOS_FIB, NULL);
    BOOL had = FALSE, ok = FALSE;
    BPTR l, f;
    if (!fib) { lasterr = ERROR_NO_FREE_STORE; return FALSE; }
    if ((l = Lock((STRPTR)path, SHARED_LOCK)) != 0) {
        had = Examine(l, fib) != 0;
        UnLock(l);
    }
    if (had && (fib->fib_Protection & (FIBF_WRITE | FIBF_DELETE))) SetProtection((STRPTR)path, 0);
    f = Open((STRPTR)path, MODE_NEWFILE);
    if (!f) lasterr = IoErr();
    else {
        ok = Write(f, (APTR)data, (LONG)len) == (LONG)len;
        if (!ok) lasterr = IoErr();
        if (!Close(f)) { if (ok) lasterr = IoErr(); ok = FALSE; }
    }
    if (had) {
        if (fib->fib_Comment[0]) SetComment((STRPTR)path, (STRPTR)fib->fib_Comment);
        SetProtection((STRPTR)path, fib->fib_Protection & ~FIBF_ARCHIVE);
    }
    FreeDosObject(DOS_FIB, fib);
    return ok;
}

PFile *pf_append(const char *path)
{
    BPTR f = Open((STRPTR)path, MODE_READWRITE);
    if (!f) lasterr = IoErr();
    else Seek(f, 0, OFFSET_END);
    return (PFile *)f;
}

PFile *pf_open(const char *path)
{
    BPTR f = Open((STRPTR)path, MODE_OLDFILE);
    if (!f) lasterr = IoErr();
    return (PFile *)f;
}

LONG pf_read(PFile *f, void *buf, ULONG len)
{
    LONG n = Read((BPTR)f, buf, (LONG)len);
    if (n < 0) lasterr = IoErr();
    return n;
}

BOOL pf_write(PFile *f, const void *buf, ULONG len)
{
    if (Write((BPTR)f, (APTR)buf, (LONG)len) == (LONG)len) return TRUE;
    lasterr = IoErr();
    return FALSE;
}

BOOL pf_close(PFile *f)
{
    if (Close((BPTR)f)) return TRUE;
    lasterr = IoErr();
    return FALSE;
}

BOOL plat_exists(const char *path)
{
    BPTR l = Lock((STRPTR)path, SHARED_LOCK);
    if (!l) return FALSE;
    UnLock(l);
    return TRUE;
}

BOOL plat_delete(const char *path)
{
    if (DeleteFile((STRPTR)path)) return TRUE;
    lasterr = IoErr();
    return FALSE;
}

/* ENVARC: keeps them where settings belong: they survive a new version. */
void plat_defdir(char *buf, ULONG size) { is_strlcpy(buf, "ENVARC:IconSwapGlow", size); }

BOOL plat_mkdir(const char *path)
{
    BPTR l;
    if (plat_exists(path)) return TRUE;
    l = CreateDir((STRPTR)path);
    if (!l) { lasterr = IoErr(); return FALSE; }
    UnLock(l);
    return TRUE;
}

BOOL plat_scandir(const char *dir, ScanFn fn, void *ud)
{
    struct FileInfoBlock *fib = (struct FileInfoBlock *)AllocDosObject(DOS_FIB, NULL);
    BPTR l = Lock((STRPTR)dir, SHARED_LOCK);
    BOOL ok = FALSE;
    if (!l) lasterr = IoErr();
    else if (!fib) lasterr = ERROR_NO_FREE_STORE;
    else if (!Examine(l, fib)) lasterr = IoErr();
    else if (fib->fib_DirEntryType <= 0) lasterr = ERROR_OBJECT_WRONG_TYPE;
    else {
        ok = TRUE;
        while (ExNext(l, fib)) {
            LONG t = fib->fib_DirEntryType;
            if (t == ST_SOFTLINK || t == ST_LINKDIR || t == ST_LINKFILE) continue;
            if (!fn(ud, (const char *)fib->fib_FileName, t > 0)) break;
        }
    }
    if (l) UnLock(l);
    if (fib) FreeDosObject(DOS_FIB, fib);
    return ok;
}

BOOL plat_volume(const char *path, char *vol, char *inside, ULONG size)
{
    BPTR l = Lock((STRPTR)path, SHARED_LOCK);
    BOOL ok = FALSE;
    ULONG i;
    if (!l) { lasterr = IoErr(); return FALSE; }
    if (NameFromLock(l, (STRPTR)vol, (LONG)size)) {
        for (i = 0; vol[i] && vol[i] != ':'; i++) ;
        if (vol[i]) { is_strlcpy(inside, vol + i + 1, size); vol[i + 1] = 0; ok = TRUE; }
    } else lasterr = IoErr();
    UnLock(l);
    return ok;
}

/* The font for icons, from the Font preferences.  It stays open: a disk font
 * that is closed may be thrown out, and there is only this one. */
static struct TextFont *icon_font(void)
{
    struct TextAttr ta;
    struct TextFont *f = NULL;
    ULONG len, o, l;
    UBYTE *d = plat_load("ENV:sys/font.prefs", &len);        /* all three fonts; this one is type 0 */
    if (d && len > 12 && !memcmp(d, "FORM", 4) && !memcmp(d + 8, "PREF", 4))
        for (o = 12; o + 8 <= len; o += 8 + l + (l & 1)) {
            l = ((ULONG)d[o + 4] << 24) | ((ULONG)d[o + 5] << 16) | ((ULONG)d[o + 6] << 8) | d[o + 7];
            if (l > len - o - 8) break;
            if (memcmp(d + o, "FONT", 4) || l < 156 || d[o + 8 + 14] || d[o + 8 + 15]) continue;     /* FP_WBFONT is 0 */
            d[o + 8 + 155] = 0;
            ta.ta_Name = (STRPTR)(d + o + 8 + 28);
            ta.ta_YSize = (UWORD)((d[o + 8 + 24] << 8) | d[o + 8 + 25]);
            ta.ta_Style = 0;
            ta.ta_Flags = 0;
            DiskfontBase = OpenLibrary("diskfont.library", 36);
            if (DiskfontBase) { f = OpenDiskFont(&ta); CloseLibrary(DiskfontBase); DiskfontBase = NULL; }
            break;
        }
    mem_free(d);
    return f ? f : GfxBase->DefaultFont;
}

void plat_label(const char *s, LONG *w, LONG *h)
{
    static struct RastPort rp;
    static struct TextFont *font;
    if (!GfxBase) GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 39);
    if (GfxBase && !font && (font = icon_font()) != NULL) { InitRastPort(&rp); SetFont(&rp, font); }
    if (font) { *w = TextLength(&rp, (CONST_STRPTR)s, strlen(s)); *h = font->tf_YSize; }
    else { *w = 8 * (LONG)strlen(s); *h = 8; }
}

LONG plat_volumes(char name[][64], LONG max)
{
    struct DosList *dl;
    LONG n = 0;
    dl = LockDosList(LDF_VOLUMES | LDF_READ);
    while (n < max && (dl = NextDosEntry(dl, LDF_VOLUMES)) != NULL) {
        const UBYTE *s = (const UBYTE *)BADDR(dl->dol_Name);
        ULONG l;
        if (!dl->dol_Task || !s) continue;             /* not inserted */
        l = s[0] > 60 ? 60 : s[0];
        memcpy(name[n], s + 1, l);
        name[n][l] = ':'; name[n][l + 1] = 0;
        n++;
    }
    UnLockDosList(LDF_VOLUMES | LDF_READ);
    return n;
}
