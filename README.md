# More Outfits

![More Outfits: 64 saved outfits with your own names](docs/title.jpg)

**64 saved outfits per character instead of 10, with names you type yourself**, for GTA VI story mode. They sit in the game's own
Saved Outfits menu, for Jason and Lucia, and you save, wear, rename and delete them like the first ten. One small plugin: no game
files are changed, and your existing save works.

- **64 outfits each**, or any number from 10 to 64.
- **Type your own names** with RENAME, up to 24 characters. With a controller you get an on-screen keyboard.
- **Or pick one of the game's names**: Tab, or View on a controller, shows the game's own list in the same window.
- **The trunk works too:** any of the 64 can go in it. The trunk itself still holds five.
- **Backups of your outfits.** If they're gone, for example because you played without the mod, it offers to put them back.
- **A page in Kerosene and ViceMenu** to back up now or put missing outfits back.
- **No measurable frame rate cost** in our tests, see below.

**The method, the RENAME window and much of the code are [Vausito](https://github.com/Vausito)'s**, from
[More Saved Outfits and Rename](https://github.com/Vausito/more-saved-outfits-and-rename) (MIT). New here: outfits 32 to 64,
typing with a controller, and the game's names in the RENAME window. Outfits 11 to 31 use the same slots in both mods. Install only one of them.

> **Don't play without the mod once you use outfits 11 and up.** Without it the game drops them at its next autosave, which can come
> within minutes. The first ten always stay. The same goes for a lower `outfits=`, for More Outfits 0.2, and for outfits 32 and up in
> Vausito's mod. If it happened, install the mod again: from 0.4.0 it has a backup and asks if it should put them back.

## Changes in 0.5.0

- Empty extra slots now give back their outfit records after loading. You keep all your slots and the wardrobe has more room for previews and clothing changes.
- RENAME accepts controller input even if you were holding another button or leaning on the stick when it opened.
- An interrupted rename no longer captures unrelated item checks.

## Changes in 0.4.1

- Fixed: after deleting an outfit from 11 up while you wore it, the wardrobe locked all clothes and couldn't save,
  until you put on a saved outfit. A save that is in that state is put right when you load it.
- Fixed: on Anachronic, the RENAME window didn't work with a controller, and what you typed also moved the list behind it and could press
  its buttons. larp-more-better 0.9 reads the keyboard in a similar way, so it got the same change; not tested in the game there.

## Changes in 0.4.0

- **New: backups of your outfits.** A few seconds after an outfit changes, the mod writes all of them to small files in
  `%LOCALAPPDATA%\MoreOutfits\backups`. That folder isn't in your mods folder, so removing the mod leaves it alone.
- **New: it can put them back.** When you load a save that has lost outfits, a window asks if you want them back, with their names. After you say "Not now"
  twice it stops asking. Outfits you removed yourself stay removed. Only empty slots are filled, so an outfit you have is never replaced.
- **New: a page in Kerosene (Addons > More Outfits) and in ViceMenu**: Back Up Now, and Put Missing Outfits Back. In Kerosene you can also pick an older backup.
  It uses the backups of the story you're playing; for another story's or an older one it asks you to press again.
  Switching the addon off in Kerosene only hides this page; your outfits keep working.
- Fixed: after a plugin reload (Insert), RENAME didn't open its window any more until you restarted the game.
- Fixed: with ViceHook 0.34 and 0.35, names could only be typed in small letters.

## Changes in 0.3.4

- Fixed: with ExtendedShops 1.3.0 or older and a newer VISE, outfits 11 and up could be hidden. ExtendedShops took our hook off along with its own.
- Fixed: with ExtendedShops, opening the wardrobe could empty some saved outfits, and the next save made that final. The game has a check that
  empties an outfit when something in it isn't owned, and it went wrong for good outfits. It no longer runs on outfits 11 and up.
  For the first ten, use ExtendedShops 1.3.1 or newer.
- Fixed: launchers that load the game's scripts at unusual addresses, such as larp 1.4, kept the wardrobe at 10 outfits. The log then also says
  `script shared not found after 4 minutes`.
  Tested offline only, with the scripts at the address seen in larp 1.4; not in larp 1.4 itself.
- The first and the third were found and first fixed by [Vausito](https://github.com/Vausito) in More Saved Outfits and Rename. Thank you!

Tested on VODKA 0.9.2 with VISE 0.9.9 and ExtendedShops 1.3.2: all 64 of Lucia's outfits and all 62 of Jason's stayed after opening the wardrobe
and after a restart. An earlier 0.3.4 build showed all 64 slots with ExtendedShops 1.3.0 and 1.3.1 too, but still lost five or six outfits.

## Changes in 0.3.3 preview

- Fixed: on a PC that is short on RAM the wardrobe could stay at 10 outfits. The log then says `script shared not found after 4 minutes`.
  The mod only looked for the game's scripts in memory that was in RAM; it now also finds them when Windows has moved them out.
  Outfits 11 and up weren't lost, only hidden.
- If a script is still missing, the log says why, for example that another mod changed it.

Tested with the game's memory forced out of RAM. On VODKA 0.9.0 with VISE 0.9.7, 0.3.2 showed 10 outfits and 0.3.3 showed all 64.
On larp-more-better 0.8.1 with ViceHook 0.13.0, 0.3.3 showed all 64 too.

## Install

You need [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) 0.16 or newer, or VISE. With ViceHook 0.14 or 0.15 you get the
outfits, but RENAME stays the game's own list of names. Kerosene and ViceMenu installs already have ViceHook. Close the game first.

**Easiest:** drop [`more-outfits-0.5.0.zip`](https://github.com/DarthPotato/more-outfits/releases/tag/v0.5.0), still zipped, onto `install.bat` in the ViceHook folder you unzipped (ViceHook 0.30 or newer).

**By hand, one file:** open the zip and copy `asi\MoreOutfits.asi` into

- your launcher's `mods` folder, next to `ViceHook.dll`, or
- if you use VISE: its `plugins` folder, next to `vise_core.dll`.

**Coming from 0.2:** replace the file. Your `MoreOutfits.ini` still says `outfits=31`: change it to `outfits=64`.

**Remove:** read the note above first, then delete `MoreOutfits.asi`, or run `install.bat -RemoveMod more-outfits`.

## Files next to the plugin

- `MoreOutfits.ini`: `outfits=64` (10 to 64), `rename=1` (0: the game's own list of names) and `backup=1` (0: no backups). Restart the game after a change.
  With backups enabled, the mod releases unused outfit records once after loading. To keep the old behavior, add
  `release_empty_slots=0` under `[MoreOutfits]`. Leave `outfits=` at its current value.
  With `backup_folder=C:\some\folder` the backups go somewhere else.
- `saved_outfits_names.txt`: the names you typed. The save only holds a number for each, so back this file up with your saves.
- `MoreOutfits.log`: what the mod found and did.

The backups are in `%LOCALAPPDATA%\MoreOutfits\backups`, at most 30 small text files. They hold your outfits and their names, nothing else of the save.

## Tested

On a copy of a save in VODKA 0.9.2 with VISE 1.1.0, 0.5.0 released 100 empty records. All 26 saved outfits matched after an autosave and restart, including slots 11, 31, 32 and 64 for both characters. The controller and keyboard changes passed offline tests. Earlier playtests passed without a jewelry lock, but we have yet to confirm a fix for that specific problem. The separate loot pickup issue is still under investigation.

0.4.1, 27 December 2026, on Anachronic 1.0.1 with VISE 1.1.0 and Kerosene 0.13.1, on a copy of a save, as Jason:

- Deleting a worn outfit from 11 up: right after saving it, after putting it on from the list, and after leaving the changing room and coming back.
  Each time other clothes could be put on right after. With 0.4.0 they were all locked. The game's own ten slots, and deleting an outfit that isn't worn, work as before.
- RENAME by keyboard, and with a virtual Xbox controller: typing, the game's names, back and save, and the list behind it stays where it is.
- Not tested in the game: a real controller, PlayStation controllers, and 0.4.1 on VODKA and larp-more-better.
- The game stopped twice with a graphics driver reset during these tests, with two earlier test builds. It didn't come back in 17 minutes with the final one. The cause isn't known.

0.4.0, 26 December 2026, on copies of a save, as Lucia:

- **VODKA, ViceHook 0.35.0, Kerosene 0.15.0:** played and saved without the mod, so all outfits from slot 11 up were gone (96 outfits, 48 each). With the mod back it asked.
  After "Not now" it asked again at the next start, and put all 96 back with the same clothes and names. All were there after a restart.
  A much earlier save, loaded in between, got its own backup and none of the other outfits. Switching the addon off in Kerosene only took the page away.
- **larp-more-better 0.8.1 with VISE 1.0.1:** the same question, and all 96 put back with the button in ViceMenu. The names file was gone; all names came from the backup. All were there after a restart.
- **larp-more-better 0.9.1, 27 December:** with VISE 1.1.0, outfit 56 put on from the wardrobe and the longer list. With ViceHook 0.35.0 and Kerosene 0.15.0, 96 outfits put back from a backup.
- The backups cost 2 to 3 microseconds a frame, measured with an earlier build of 0.4.0.

The final 0.4.0 also ran on VODKA with VISE 0.9.9 and Kerosene 0.13.1: all 126 outfits of a full save were there and in the backup.
Not tested in the game, only offline: the question after a lower `outfits=`, More Outfits 0.2 or Vausito's mod.

If you wear a saved outfit with a vest over a top and load your save, the game can swap the vest for a hoodie, in the saved outfit too. It did that
without this mod too, in one of its own ten slots (Kerosene was installed both times). The mod keeps the backup from before the swap.

Up to 0.3.4:

On copies of a save, 23 December 2026, on VODKA (VISE) and larp-more-better (ViceHook 0.13.0), in a shop's changing room as Lucia:
all 64 slots filled; wearing, saving, deleting and the trunk, up to slot 64; autosave and reload. Renaming by keyboard was tested on
VODKA, and with a controller on VODKA 0.9.2 with VISE 0.9.8. The game's names in 0.3.1: on VODKA with VISE 0.9.7, by keyboard and with a controller. The wardrobe as Jason, in 0.3.4: all rows show, and his ready-made outfits and single clothes can be worn. Not tested: saving, renaming and deleting as Jason.

Frame rate, standing in the shop, one run each: larp-more-better 24.8 fps with the mod and 25.0 without; VODKA 26.8 with and 25.2
without. That is normal variation between runs.

Made for GTA VI 1.0.2.1 (Xbox Series build) on PC; on any other version it changes nothing. Not affiliated with Rockstar Games or
Take-Two.

## How it works

The save already keeps outfits in named slots, ten of them for the wardrobe. After the game fills its list of slots, the plugin adds
54 more, so the game itself creates, saves and loads them. The game's scripts go over a list of 31 slot types; up to 31 outfits
reuse those, and for more the plugin makes that list longer in memory. The checks "is this a saved outfit?" are widened, and the two
wardrobe menus get 54 more rows. Every place is checked before it's changed; if something doesn't match, that part is left alone.

Why 64: 68 still opened normally, but with 72 the whole wardrobe broke, also for the first ten outfits.

## Build

Working on the code? Read [DEVELOPMENT.md](DEVELOPMENT.md) first.

`build.bat` (MSVC 2022 Build Tools, x64) builds `build\MoreOutfits.asi`.

## License

MIT: `LICENSE`, `LICENSE-Vausito` for the parts from More Saved Outfits and Rename (c) 2026 Vausito, and `THIRD-PARTY.txt` for the
controller input from Kerosene.

By DarthPotato and Claude, on Vausito's work.
