# More Outfits

**31 saved outfits per character instead of 10**, for GTA VI story mode. They sit in the game's own Saved Outfits menu, for
Jason and Lucia, and you save and wear them like the first ten. One small plugin: no game files are changed, and your
existing save works.

**The method and most of the code are [Vausito](https://github.com/Vausito)'s**, from
[More Saved Outfits and Rename](https://github.com/Vausito/more-saved-outfits-and-rename) (MIT). If you also want to type
your own outfit names, use that one. This version only does the outfits, set to 31 from the start. Both mods use the same
slots, so your outfits stay when you switch from one to the other. Install only one of them.

> **Before you remove it:** outfits 11 and up only exist while the mod is there. Without it the game drops them the next time
> it saves. The first ten always stay. Keep a backup of your saves.

**Version 0.2.0, a preview.** Tested on VODKA (VISE) and larp-more-better (plain ViceHook), on copies of a save: outfits in slots 11, 12
and 31 loaded for both characters, and the game's own autosave kept them. Not checked yet: saving, wearing, renaming and deleting
outfits 11 and up in the wardrobe menu itself. Made for GTA VI 1.0.2.1 (Xbox Series build) on PC; on any other
version it changes nothing. Not affiliated with Rockstar Games or Take-Two.

## Install

You need [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) 0.10.1 or newer (or VISE). Kerosene and ViceMenu installs already
have ViceHook. Close the game first.

**Easiest:** download [`more-outfits-0.2.0.zip`](https://github.com/DarthPotato/more-outfits/releases/tag/v0.2.0-preview) and drop it, still
zipped, onto `install.bat` in the ViceHook folder you unzipped (ViceHook 0.30 or newer).

**By hand, one file:** open the zip and copy `asi\MoreOutfits.asi` into

- your launcher's `mods` folder, next to `ViceHook.dll`, or
- if you use VISE: its `plugins` folder, next to `vise_core.dll`.

**Remove:** read the note above first, then delete `MoreOutfits.asi`, or run `install.bat -RemoveMod more-outfits`.

`MoreOutfits.ini` appears next to the plugin. `outfits=31` can be anything from 10 to 31; restart the game after a change, and
don't lower it if you use the higher ones. `MoreOutfits.log` says what the mod found and did.

## Coming from 0.1 (the paged preview)

0.1 needed edited game archives and a separate copy of the game's data. 0.2 needs none of that and replaces it. Remove 0.1's
files (`MoreOutfits.asi`, `WardrobePages.asi` and `loose\moreoutfits`). Outfits 11 and up from 0.1 used other slots and
don't carry over.

## How it works

The save already keeps outfits in named slots, ten of them for the wardrobe. After the game fills its list of slots, the plugin
adds 21 more, so the game itself creates, saves and loads them. Four of the game's scripts check "is this a saved outfit?":
those checks are widened in memory. The two wardrobe menus get 21 more rows. Every place is checked before it's changed; if
something doesn't match, that part is left alone. 31 is where this method ends: it reuses the 21 other values of the game's
slot type.

## Build

`build.bat` (MSVC 2022 Build Tools, x64) builds `build\MoreOutfits.asi`.

## License

MIT: `LICENSE`, and `LICENSE-Vausito` for the parts from More Saved Outfits and Rename (c) 2026 Vausito.

By DarthPotato, built with Claude (Anthropic's AI), on Vausito's work.
