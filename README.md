# IconSwapGlow

Gives old, plain Amiga icons the picture of a GlowIcon, many at a time.

You installed GlowIcons, but the kit has no icons for half of your drawers, and
now the disk is a mix of two styles. IconSwapGlow goes through all icons, suggests a
GlowIcon for each old one, shows you both pictures, and replaces the ones you
tick.

https://github.com/ChuckyGang/IconSwapGlow

## Using it

1. **Fix**: choose the disk or drawer with the old icons.
2. **Icons**: choose a drawer that has GlowIcons, for example another Workbench
   partition or the GlowIcons drawer of a CD. **Add...** adds more of them; the
   first one wins when several have the same icon.
3. Look through the list. Click a line to see the icon as it is **now** and the
   **new** one. A name that ends in `/` is the icon of a drawer.
4. Press **Replace**. **Undo** takes it back.

What an icon gets:

| In the list | |
|---|---|
| same name | the collection has a GlowIcon with this name and of this kind |
| default icon | nothing has the name, so it gets the default icon for its kind |
| picked | you chose the picture |
| nothing found | left alone |
| is a GlowIcon | left alone, unless you tick it |

* **Drawers, Programs, Documents, Disks** decide which icons are listed.
* **Default if no match** turns the default icon on or off.
* GlowIcons are listed too, but never ticked for you, also not by **Tick all**. Tick
  one yourself, or pick a picture for it, if you want another.
* An icon can have two pictures: the GlowIcon, and the old-style one for systems that
  do not know GlowIcons. Click the picture under **Now** to see the other one.
* Click the picture under **New** to choose another one, the same as
  **Pick icon...**
* **Pick icon...** shows icons as pictures, in two views. **Collection** has those
  you chose under **Icons**. **Disks and drawers** lets you walk through any disk:
  double-click a drawer to look into it, **Parent** (or Backspace) goes back. Nothing
  needs to be chosen under **Icons** for that. **Use this** also works on a drawer:
  it takes the drawer's own icon. The picture you choose is used for all selected
  lines. Shift-click selects a range, Ctrl-click adds one line,
  Ctrl-A selects all.
* The space bar ticks and unticks the selected lines.
* **Find empty** shows only the icons without an old-style picture (none, or just a
  dot), of every kind, and selects them. Click it again to see all icons.
* **Hide unticked** shows only the icons that will be changed, to check them before
  **Replace**. A line you untick there stays until the list is drawn anew, in case
  it was a mistake. **Tick all** and **Tick NewIcons** also tick hidden icons.
* NewIcons are listed but not ticked, as they have colours already. With
  **Default if no match** off, one without a match is offered its own picture as a
  GlowIcon ("its NewIcon"). **Tick NewIcons** ticks and selects all of them, so
  that **Pick icon...** and **Use default** work on all at once.

Only the GlowIcon is copied. The icon keeps its old-style picture and its NewIcon, if
it has one. A NewIcon can be the source too, in a collection or picked: it is turned
into a GlowIcon with the same size and colours.

## Default icons

IconSwapGlow comes without icons of its own. You choose which ones are your
defaults, and it remembers them:

* **Defaults...** shows them, one for each kind. **Choose...** picks one from
  pictures, **Clear** removes it.
* **Take them from...** looks through a drawer or disk, for example a
  Workbench with GlowIcons, and takes the default icons it has (`def_drawer`,
  `def_tool`...). If you have set some already, it asks whether to
  replace them or to fill only the empty ones.
* In the **Pick icon...** window, **Make default** makes the picture you clicked
  the default for the kind shown at the top left.

They are ordinary icon files in the drawer `ENVARC:IconSwapGlow`, so you can also
copy a GlowIcon there yourself, with one of these names:

`def_drawer.info`, `def_tool.info` (programs), `def_project.info` (documents),
`def_disk.info`, `def_trashcan.info`

With a default set you do not need a collection at all. Without one, the
`def_drawer`, `def_tool`... of the collection is used if it has it.

## Exporting a pack

**Pack...** and then **Export...** saves all GlowIcons of a disk or drawer in a drawer of their own, to
use on another Amiga: choose that drawer under **Icons** there. First choose
where the icons are, then where to save them. IconSwapGlow never writes over
anything: if the drawer you choose is not empty, it makes a new drawer `IconPack`
in it.

A pack holds icon files only, no programs or documents. Tooltypes, default
tools, positions and window sizes are left out, so nothing private goes along.
Your default icons are at the top of it, as `def_drawer.info` and so on. An icon that is
there many times with the same name and picture is saved once.

### Putting them back

**Pack...** and then **Put back...** gives the icons under **Fix** the GlowIcons of
a pack again: only the icons that had one when the pack was made, and each the
same one. So you can export a disk, use **Remove glow**, and go back later. Keep the
pack on another disk, or **Remove glow** takes the GlowIcons out of the pack too.

Choose the same disk or drawer under **Fix** as you exported. Icons that are gone,
or that have a GlowIcon already, are passed over. An icon that had only a dot as
old-style picture keeps the better one it got.

This uses the file `IconSwapGlow.list` in the pack. It names every GlowIcon that
was on the disk, so delete it if you give the pack to someone else.

The pictures still belong to those who drew them: the icons of AmigaOS, for
example, are not free to pass on. Ask before you publish a pack.

## GlowIcons on a 3.1 system

An icon file has room for two pictures: the GlowIcon, and an old-style one
(planar) for systems that do not know GlowIcons. In many GlowIcons, such as those
of AmigaOS 3.2, the old-style picture is only a dot, and Workbench 3.1 shows that
as a little square.

* **Replace** never changes the old-style picture, unless that is only a dot itself.
* **For 3.1...** gives the GlowIcons on a disk that have only a dot a proper
  old-style picture. It takes the one of an old icon with the same name, from a
  drawer you choose. If there is none, or if you choose **Convert**, it makes one
  in four colours from the GlowIcon.

**Undo** takes back both.

## Removing GlowIcons

**Remove glow** takes the GlowIcon out of **all** icons on the disk or in the
drawer you chose under **Fix**, whatever kinds are ticked. The icons themselves
stay, with the old-style picture that is inside them.

If some have only a dot there, it says how many and asks what those should get:

* **Default icon**: a plain icon in four colours for its kind: disk, drawer,
  program, document or trashcan.
* **Old icons...**: the picture of an old icon with the same name, from a drawer you
  choose. Those without a match get the default icon.
* **Convert**: the GlowIcon itself, as a picture in four colours.
* **Skip**: nothing. They stay GlowIcons, and are selected in the list afterwards, so
  you can see which they are.

The plain default icons are part of the program. To use others, put them in the
drawer `ENVARC:IconSwapGlow/Plain`, as `def_disk.info`, `def_drawer.info`,
`def_tool.info`, `def_project.info` and `def_trashcan.info`. They need a proper
old-style picture.

This includes collections and packs of GlowIcons that are stored there. Your own
default icons (`ENVARC:IconSwapGlow`) are left alone, and so are OS 4 and PNG
icons. A NewIcon picture in the same file stays.

**Undo** takes it back. The undo file holds all the old icons, so it needs room
on the disk.

## Cleaning up

GlowIcons are often larger than the icons they replace, so they can end up on top
of each other. **Clean up** puts the icons in neat rows in the disk or drawer you
chose under **Fix**, and in every drawer in it: drawers first, then the rest by
name, as many in a row as the drawer's window has room for. The windows keep
their size, but are scrolled back to the top left.

It is never done by itself, as it takes the icons away from where you placed them.
**Undo** puts them back. The disk's own icon and icons left out on the Workbench
are not moved. A window that is open shows the new places after you close and open
it.

## What changes, and what does not

Only the picture and its size, unless you use **Clean up**. Position, the drawer's window, tooltypes, default
tool and stack stay as they are, and so do the file's protection bits and
comment.

The old icons are saved in a file `IconSwapGlow.undo1` (then `2`, `3`...) in the disk
or drawer you chose to fix. **Undo** takes back the newest one, also after a
restart. Delete these files when you are happy with the result.

GlowIcons are often larger than the old icons, so some windows need **Clean up**
afterwards. A window that is already open shows the new icons after you
close and open it.

OS 4 icons in true colour, and PNG icons, are left alone.

## Requirements

AmigaOS 3.0 or later. To *see* GlowIcons in colour you need an `icon.library` that
knows them (AmigaOS 3.5 or later, 3.1.4, 3.2, or a newer library on 3.1) and
a screen with enough colours. Otherwise Workbench shows the plain picture that is
in the same file.

## Shell

```
IconSwapGlow SYS: FROM=Work:GlowIcons                     show what would change
IconSwapGlow SYS: FROM=Work:GlowIcons DEFAULTS REPLACE    change it
IconSwapGlow SYS: UNDO                                    take the last change back
IconSwapGlow SYS: EXPORT=Work:MyPack                      save its GlowIcons as a pack
IconSwapGlow SYS: PUTBACK=Work:MyPack                     give the same icons those again
IconSwapGlow SYS: PLANAR FROM=Work:OldIcons               old-style pictures for 3.1
IconSwapGlow SYS: REMOVEGLOW                              back to plain icons
IconSwapGlow SYS: CLEANUP                                 icons in neat rows in every drawer
```

`DRAWERS` (default), `PROGRAMS`, `DOCUMENTS` and `DISKS` choose the kinds,
`FROM2=` a second collection, `DEFAULTS` the default icon where no name matches,
`NEWICONS` replaces NewIcons too, `QUIET` prints less. `REMOVEGLOW` does all kinds
unless you name some, and takes `FROM=` for old icons like `PLANAR`. Icons without an
old-style picture get a plain default icon, or with `CONVERT` one made from the
GlowIcon; `SKIP` leaves them alone.

## Translations

IconSwapGlow uses locale.library. See `catalogs/README.txt`.

## Building

`make` builds the Amiga program (Bartman's m68k-amiga-elf-gcc), `make linux-gui`
the same window for Linux (libsdl2-dev), `make test` runs the tests on Linux.

## How it was made

The code was written by an AI, Claude Code from Anthropic. The idea, the
decisions and the testing are John Hertell's.
