# Developing More Outfits

A ViceHook/VISE plugin (one `.asi`, C++) that gives each character up to 64 saved outfits instead of 10, with typed names.
Everything happens in memory, for GTA VI 1.0.2.1 only.

What players see is in [README.md](README.md). This file describes version 0.5.0. "Unverified" means nobody has confirmed
it in the game.

The method and much of the code are Vausito's (MIT):
[More Saved Outfits and Rename](https://github.com/Vausito/more-saved-outfits-and-rename) 1.1.0. Keep the credit and the licences.

> **Test on copies of a save.** One start without the plugin, or with a lower `outfits=`, and the next autosave drops the extra
> outfits. In a test this took less than a minute.

## Source map

| File | What it does |
|---|---|
| `src/moreoutfits.cpp` | Settings, engine hooks, menu rows, finding and changing scripts, the worker thread, `DllMain` |
| `src/sites.h` | The places in the game's scripts: position, length, hashes, and the bytes to write. From Vausito |
| `src/grow.h` | Makes the scripts' list of slot types longer, for outfits 32 to 64 |
| `src/rename.h` | The RENAME window: typed names, texts, keyboard, drawing |
| `src/backup.h` | Backups of the outfits, putting them back, and the window that asks |
| `src/page.h` | The page in Kerosene and ViceMenu, and the way back after a plugin reload |
| `src/pad.h` | The on-screen keyboard for controllers. Included inside `rename.h` |
| `src/preset.h` | The game's own names in that window. Included inside `rename.h` |
| `src/worn.h` | Worn outfit repair and empty slot cleanup |
| `src/input_shield.h` | Keeps keys and buttons from the game while the window is open. Partly from Kerosene |
| `src/files.h` | Files next to the `.asi`, with wide paths |
| `tests/offline.cpp`, `tests/test.bat` | Offline tests |
| `tests/backup.cpp`, `tests/test_backup.bat` | The backups and the page, on a made-up engine |
| `tests/reload.cpp`, `tests/fake_vicehook.cpp`, `tests/test_reload.bat` | The built `.asi` through three plugin reloads, with a made-up ViceHook |
| `sdk/kerosene/` | Kerosene's addon header (MIT) |

It is one translation unit: `moreoutfits.cpp` includes the rest, and the order matters.

## How it works

The save already keeps outfits in named slots. The plugin adds slots, makes the scripts accept them, and adds menu rows for
them. The game itself then creates, saves and loads the outfits.

The engine keeps a block of `0x948` bytes for each character, at `R_STORE`. At `+0x10` is a table and at `+0x18` its length. Each
record is four 32-bit numbers: slot, outfit, name label, number.

### Our ids

| Range | Meaning |
|---|---|
| `0x5AFE....` | Outfit slots (`SLOT_BASE`). These go into the save |
| `0x5AFD....` | Menu items, one for each slot, with the same low 16 bits |
| `0x5AFC....` | Labels of typed names. These go into the save too |
| `0x5AFB0001` to `3` | Messages from the RENAME button: ask, wait, redraw |

**Never change these.** Outfits 11 to 31 and the names file are the same as in Vausito's mod, on purpose. Slots 11 to 31 use the
low 16 bits of the game's 21 other slot types. Slots 32 to 64 are `0x5AFEFCCC` and up. That is right after the last of the 21, so
one upper limit covers all of them in the scripts.

### Engine (`hook_engine`)

All addresses are fixed offsets from the game's base (`R_...` constants). The bytes or call targets are compared first. If the
code differs, no hook goes in and the plugin does nothing.

- **Slot list** (`R_LIST`): the call that fills it goes through `my_fill`, which then adds our slots. The list must stay sorted,
  because the engine uses a binary search. At 64 outfits it grows from 31 to 85 entries.
- **Item search** (`R_ITEM`, 0xB1ED80): the game calls it from 130 places (`R_FIND`; a scan of the whole code for calls and jumps to it gives the
  same list as Vausito's). Those calls go to `my_find`, which answers for our item ids and asks the function itself for the rest. The function is
  left alone: other mods put a jump on its first bytes, take it off and put it back, and up to 0.3.3 that removed ours. Whoever sits on it
  still answers.
- **Ownership and unlock questions** (3 and 6 calls): answered with an original row in place of ours. Without this the
  game hides our rows.

### Empty outfit records

After eight seconds of active play, the script checks the allocator signature and table size and takes the outfit lock.
Once per slot fill it counts references across every character and releases only unique, mutable, empty records in
configured extra slots. A name, number, piece, active slot or fallback slot prevents release. The slot stays in the
table with the game's empty handle. The next save into that slot can allocate a fresh record.
This requires the backup engine checks and `backup=1`. Use `release_empty_slots=0` for comparisons.
The 192 records measure outfit storage. They cannot tell us whether an item entered a loot bag.

RENAME validates its character and outfit item on the calling thread and abandons incomplete sequences after 250 ms.
The controller ignores each held control until its individual release. The offline and backup suites exercise these paths.

### Scripts (`worker`)

- 17 places in 4 scripts test "is this a saved outfit slot?". 15 of them get a wider test. The other two (`KEEP_SHARED`, `KEEP_STORY`) belong to the
  check that empties an outfit when something in it is not owned. ExtendedShops makes it fail for good outfits, so our slots stay out of it. The scripts are called `shared`, `native`,
  `b952` and `story` in `sites.h` and in the log.
- No game bytes are stored in this repo. Each place is recognised by a hash (FNV-1a 64) of its bytes.
- The worker thread finds the scripts by searching memory. First it only reads pages that are in RAM. If `shared`, `native` or `story` is still
  missing 10 seconds after the slots went in, `search_out` also reads pages Windows moved out (`QueryWorkingSetEx`: not valid, but flags not 0).
  It uses coarse steps and also looks where a piece of memory begins. Pages never used (flags 0) are left alone, or the game would use more memory because of the search.
- To test that: call `K32EmptyWorkingSet` on the game every 0.3 seconds while the save loads. 0.3.2 then misses `shared`, and the wardrobe stays at 10.
- Scripts lie at round addresses on larp-more-better and VODKA, and at any multiple of 64 KB on larp 1.4 (0xA7E210000 in Vausito's test, another one
  at each start). So the search in RAM always goes in steps of 64 KB, from 4 GB up.
- A script is changed after it has been in memory, unchanged, for 5 seconds. Writing while the game loads it crashes the game.
- `shared` shows the slots, so it is only changed after `native`, which must accept them.
- Scripts can be loaded again at another address. The worker checks all the time and repeats the work.

### More than 31 (`grow.h`)

The scripts go through an enum of 31 slot types in `native`. Up to 31 outfits reuse those values. For more, the enum must be longer.
The script's memory holds one array twice. One copy gives the room: whoever uses it is first sent to the other copy. Pointer and
count of the enum then change together with a 128-bit compare-and-swap, so a script never sees only one of them. If this fails, the plugin
stays at 31 outfits.

### Menu rows (`rows`)

The two wardrobe pages live in the shop catalogue. The plugin starts at the address the game itself uses (`R_SHOP`), because another
mod can load its own catalogue. It looks for pages with all ten original rows and builds longer lists in new memory. It checks
every second that they are still in use. Rows come last, when the engine and the scripts are ready.

### RENAME (`rename.h`)

- The game stores a name as a 32-bit label. A typed name gets a new label; its text is in our file. The game's two text
  lookups go through `my_text`, which answers for our labels.
- ViceHook (seen with 0.34 and 0.35.0) replaces user32's `GetAsyncKeyState` and answers "not down" while the game's input is held back, which it is as long as our window is open. Shift did nothing then.
  So `held` asks `NtUserGetAsyncKeyState` in win32u.dll, one step below.
- ViceHook's `textLabelSet` doesn't work for this. It only replaces texts that exist; a new label stayed blank.
- The changed button calls a native we already redirect, with the ids from the table above.
- Names of one kind are numbered as the game does it, with the first free number.

### The worn outfit (`worn.h`)

- A character's record in the store (0x948 bytes) has the worn slot at +0x20 and the one the game goes back to at +0x24. `9D26590D` is
  "Current Outfit": a working copy of what is worn, not saved. The native `_SET_ACTIVE_PERSCHAR_OUTFIT_HASH` sets them.
- The wardrobe deletes with `_SET_HANDLE_OF_PERSCHAR_OUTFIT` (character, a new empty outfit, slot), **not** with
  `_RESET_STORED_PERSCHAR_OUTFIT`. If one of its own ten is worn it says "Current Outfit" first. For our slots it doesn't, so we do it,
  in the one call that native makes (`3E907AA`). It has to be before the delete: 5 ms later the clothes in the open wardrobe are already
  locked, and stay locked until another outfit is put on.
- Saves made by 0.4.0 or older after such a delete: `worn::tick` looks twice a second and says "Current Outfit" then.

### Backups (`backup.h`)

- An outfit is a small inventory: a list of `{ item, style }`, two 32-bit numbers each. A backup holds that list, the slot, the name label with its text, and the number.
- ViceHook's script looks once a second. It writes nothing unless something changed and then stayed the same for 10 seconds. The worker
  thread writes the file, under another name first.
- Reading holds the engine's own lock for outfits (`R_LOCK`), because the game runs its scripts on several threads. The lock may be taken again by the same thread.
- Items with the tag `NOT_SAVED` are left out, as the game leaves them out of a save.
- Putting back makes the same calls in the same order as the game's save loader (0x28851C0): the outfit in the slot, or a new one; empty it; add each piece; name; number.
  The engine leaves out an item it doesn't know, for example one from a clothing mod that is gone.
- The eleven engine functions are compared by a hash of their first 32 bytes. If one differs there are no backups; the rest of the mod works.
  In the lock function 9 of those bytes are left out: launchers replace `mov rax, gs:[58h]` there. Vodka puts a call and a 4 byte nop in its place (seen in the game's memory).
- **Which backup belongs to a save:** every backup has a story number. A loaded save belongs to the story whose newest backup it looks like most: at least half of the first ten are the same,
  also for each character with outfits 11 and up in the backup, or half of the save's own outfits 11 and up. One that is the same says nothing, as new stories start with the same few. If none fits it's a new story.
- **The question waits** until `IS_PLAYER_PLAYING(0)` and `IS_SCREEN_FADED_IN` are true, and no cutscene or character switch runs. `0xBF3072E0CFFAE89E` can't be used: it always answers 0 in story mode.
- **The game changes the worn outfit by itself:** Lucia wore a saved outfit with a vest over a top; after loading the save both were gone and a hoodie was in it. The same happened without the mod in one of the game's own slots (Kerosene was there both times). A new backup is made then, and the old one stays, as it has clothes the new one doesn't.
- **When it asks:** a save was loaded and the newest backup of its story has outfits that aren't in it, and either none of our slots is used (no mod), none of 32 and up (Vausito's mod, 0.2),
  or the backup has them marked as kept without a slot (a lower `outfits=`). Fewer outfits in any other way can be an older save: no question. What the player empties while the mod runs is a new backup of its own.
  "Not now" is kept in `not-now.txt`. The next backups still hold the lost outfits, marked; after the second time they don't, and it stops asking.
- **The menu** puts back from the newest backup of this story. If nothing is missing from that one, or the player picked another story's, it asks to press again.
- A file that can't be written is tried again: twice a minute, with the next backup, and at Back Up Now, which only says it's backed up once the file is there.
- A backup goes when a newer one of the same story has everything it had, typed names included. At most 30 stay; of each story, the newest and the one with the most outfits go last.

### Kerosene, ViceMenu and plugin reloads (`page.h`)

- Kerosene finds the plugin by its exports. The rows only leave a wish; `keep::tick` does the work. `kerosene_addon_shutdown` does nothing on purpose:
  if the slots went away, the game would drop the outfits.
- The first copy of the plugin stays in the game until it closes, but a reload ends its script, its keys and its page. The new copy finds the first one through a named
  piece of memory (`MoreOutfits-link-<pid>`, a pointer to a `Link`) and calls `again`. The first copy then registers everything under the new copy's module.
- Both copies are in memory with the same Kerosene id. Kerosene takes one of them; both lead to the first.
- `Link` may only get longer, because another version can be on the other end. After an update while playing, the old version goes on and the page says to restart.

### Threads

| Thread | What runs there |
|---|---|
| Our worker | Finding and changing scripts, menu rows, the log, backup files |
| The game's threads | `my_fill`, `my_find`, ownership, unlocks, texts, opening RENAME, writing the name |
| ViceHook's script fiber | `ren::tick`: the window, drawing, controller, reading the game's texts. `keep::tick`: reading outfits, putting them back, the question |
| ViceHook's keyboard callback | `ren::on_key` |

Read game texts on the script fiber. From the keyboard callback, the first `textLabelGet` for a text answers 0.

## Build

Needs Visual Studio 2022 Build Tools with the x64 C++ tools. `build.bat` makes `build\MoreOutfits.asi`. It uses `cl` from the path if
there is one, else `vcvars64.bat` at the default Build Tools path. There is no SDK to link: ViceHook's functions are looked up while
running.

Defining `MO_TEST` adds performance lines to the log and an export, `mo_pad`, that pretends a controller button. There is no switch
for it in `build.bat`. Never release such a build.

## Tests

`tests\test.bat C:\full\path\to\native.zscript` builds the tests and prints `PASS`. Give the game's exe as a second argument to try the engine hooks on a copy of its code as well. The path must be absolute, because the test runs in another
folder. Without a file it can't run.

`native.zscript` is a game script. Take it, decoded, from your own copy of the game:

```
vicerpf extract <game>\pack\story000\story000_script.rpf -p levels/americas/script/script_story000_master.rpf -o <work> --exe <game>\game_scarlett_master.exe
vicerpf extract <work>\story000_script.rpf\levels\americas\script\script_story000_master.rpf -o <decoded> --exe <game>\game_scarlett_master.exe
```

The file is then `<decoded>\script_story000_master.rpf\native.zscript` (2,490,368 bytes, with vicerpf 0.5.0). **Never commit it.**

The tests cover slot order, the longer enum at 32, 40, 58 and 64 outfits, refusing a changed file, the places in `native`, the
controller keyboard, the list of the game's names, and the keys. They also cover finding all four scripts and, with the game's exe, the engine hooks. They don't cover the menu rows.

`tests\test_backup.bat [the game's exe]` tests the backups on a made-up engine; with the exe it also checks the eleven functions. `tests\test_reload.bat <the game's exe>` needs `build.bat` first.
`tests\test_layer.bat` tests the input shield with a made-up launcher DLL and a made-up XInput.

### In-game checklist

On a copy of a save, in a changing room. ViceHook's own pipe (`[pipe] on=1` in its settings) can send keys to plugins during a test.

1. The log shows: engine hooked, slot list filled, the scripts `checked OK`, slot type `31 -> 64 values`, and the menu pages with their rows.
2. The character is visible and the game's own outfits have no padlocks. This is what broke at 72.
3. Save, wear and delete, in a low slot, in one above 31, and in slot 64.
4. Put an outfit above 10 in a trunk, and take it out.
5. RENAME with the keyboard: capitals, accents, Ctrl+V, Backspace on an empty name, Esc, and an empty name.
6. RENAME with a real controller: A, B, D-pad, View, Menu. Under VISE too.
7. Pick one of the game's names with Tab and with View.
8. After closing the window, the keys work in the game again, and the closing key did nothing in the wardrobe.
9. Autosave, quit, load: all outfits and names are there.
10. The same as Jason. Done for 0.3.4: opening, scrolling to the last row, wearing ready-made outfits and single clothes. Not done: saving, renaming,
    deleting.
11. Reload the plugins (Insert): the log says `plugins were loaded again`, RENAME still opens its window, and the page is still there.
12. Backups: play once without the plugin until the game has saved, then with it. The question comes, and after "put back" and a save and a restart everything is there.

## Files it writes

All next to the `.asi`.

| File | Format |
|---|---|
| `MoreOutfits.ini` | `[MoreOutfits]`, `outfits=64` (10 to 64), `rename=1`, `backup=1`, and maybe `backup_folder=`. Read once, at the start |
| `saved_outfits_names.txt` | UTF-8, one `5AFC0001=name` per line, only added to. The last line for a label wins |
| `MoreOutfits.log` | Text, always added to |
| `MoreOutfits-LICENSE.txt` | The licences. They must come with every copy, and the zip holds only the plugin |

And in `%LOCALAPPDATA%\MoreOutfits\backups`: `outfits-<number> <date>.txt`, text with a checksum at the end (a changed file is not used), and `not-now.txt`.

If the names file is lost, those outfits read "Outfit". The outfits themselves are fine. `~ < > { } \ %` aren't allowed in names,
because the game could read them as formatting.

## Launchers and script hosts

- **ViceHook 0.14** is the minimum in the package. 0.14 and 0.15 have no `textLabelGet`: the outfits work, but RENAME stays the game's list.
- **VISE** and ViceHook without VISE both work. The plugin needs `getGameBase` from `ViceHook.dll`.
- **Controllers under VISE:** `blockGameInput(2)` takes A, B and the D-pad away from the controller itself, so our own reading loses them
  too. The plugin only uses it when it can't hold the controller back itself (`shield::has_pad`).
- VISE also sends controller buttons to key handlers, as keys `0xC3` and up. `on_key` must not treat them as typing.
- **larp-more-better** reads the keyboard itself, so `blockGameInput` isn't enough there. That is why `input_shield.h` exists.
- **Launchers that read input in a DLL next to their .exe:** Anachronic 1.0.1 (`hustler_game.dll`) and larp-more-better 0.9 (`larp_runtime.dll`).
  Anachronic gives the game no GameInput, so there the pad is held back at that DLL's `XInputGetState`. PlayStation controllers are read
  another way there (HID) and are not held back, unless they show up as an Xbox controller. The log says what is held: `rename: box opened, 3 input functions held in hustler_game.dll, pad: XInput`.
- **Anachronic ties its prepared shaders to the folder of the program.** A copy in a new folder prepares all 111,168 again.
- Scripts sit at other addresses in each launcher. The search tries the usual range first and then a wider one.
- larp-more-better and VODKA log every access violation, even a handled one. Use `peek` for memory that may go away.
- The plugin stands down if Vausito's `saved_outfits.asi` or the old `WardrobePages.asi` is loaded.

## Performance

ViceMenu showed 0.000 ms a frame, because the work is on its own thread. The frame rates measured with and without the mod are in the README:
no difference beyond normal variation. While you play, the search for a missing script runs at the lowest priority, in small pieces.

## Known limits

- **64 is the maximum** (`MOST` is 54). 68 still opened a normal wardrobe. At 72 the whole wardrobe broke: no character, padlocks, Wear did
  nothing. 69 to 71 weren't tried. The cause isn't known. It isn't the engine's slot count: 44 outfits need 65 slots and work.
  It isn't the room for the longer enum either (84 values fit). An idea, not tested: a script array of 112 bytes per row would pass the
  8,153 bytes where the game's allocator changes its behaviour (0x51A433F) at 73 rows, which is 72 outfits and Current Outfit.
- Never tested: saving, renaming and deleting as Jason; typed names on ViceHook 0.16 or newer without VISE; typed names on larp-more-better.
- The trunk still holds five. That number is in the scripts and in the save's layout.
- From reading the code, not seen in game:
  - The worker writes the new lists and script bytes while the game runs, without stopping it.
  - If `hook_engine` fails halfway on a write, the changes made before that stay in.

## Traps

- **Don't make it unloadable.** The game runs our code from the start on. An early version crashed on a plugin reload, so the plugin now pins
  itself, and a second copy only passes things on (`page.h`).
- Don't change scripts before the engine has the slots, or `shared` before `native`.
- Don't free the old lists or the texts. The menus keep pointers to them.
- `GetTickCount` made an early version fail on PCs that had been on for 25 to 50 days. Watch the first try of every timer.
- The keys that close the window (Enter, Esc, Backspace, Ctrl) must be up before the game gets its keys back.
- Alt+Tab must reach Windows, and must not switch the window from controller to keyboard.
- `sites.h` came from Vausito's repo, and no generator for it is there or here. For another game build it has to be made again by hand.

## Release steps

1. Change `PAGE_VERSION` in `src/page.h`, the only version number in the code, and `README.md` (zip name, link, Tested).
2. Run `build.bat`, then the offline tests and the checklist, with that exact file. `build\` isn't in git and can be older than the source.
3. Make `more-outfits-<version>.zip`. The maintainer's packaging script does this. It refuses a plugin that contains private paths, and writes a
   `.sha256` file. The zip holds only:
   - `vicemod.json`: `id` (`more-outfits`), `name`, `version`, `author`, `game_build` (`1.0.2.1`), `needs.vicehook` (`0.14`)
   - `asi/MoreOutfits.asi`
4. Release it on GitHub as a normal release, with a plain tag such as `v0.4.0`. Tags up to 0.3.4 end in `-preview`.
5. Kerosene's Workshop wants the bare `.asi`, not the zip.
6. Keep the warning about playing without the mod in every description.
7. Never commit game files, saves, names files or logs.

## Ideas dropped

- **Changed game archives (0.1).** New slot items in the catalogues plus changed scripts, made on the player's PC. The menu still showed
  only 11 rows, so it needed pages switched with keys. Outfits 11 and up from 0.1 don't carry over.
- **Pages.** A trunk entry stores the menu row, not the slot, so changing the page changed what was in the trunk. 0.1.2 worked around it. With one long
  list the problem is gone.
- **A bigger trunk.** [Vausito](https://github.com/Vausito)'s Extended Trunk Outfits already does it. Whether the two work together wasn't checked.
- **Fear of the "Outfit N" numbering.** The game keeps used numbers in a 32-bit mask. Past 32 it only skips some free numbers; it doesn't give
  one out twice. This was read from the code and simulated.
