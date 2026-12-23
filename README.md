# More Outfits 32

**Experimental paged wardrobe for GTA VI story mode.** The target is 32 saved outfits per character. Current Outfit is a separate row. The wardrobe still shows ten saved rows at once and the trunk stays at five.

> **Protect your saves.** Opening the modded test save without More Outfits worked, but the first automatic save discarded slots 11–32. The original ten survived. Keep a backup of the entire modded data folder. Use the separate preview profile below. Never point the normal game at that folder.

## What was tested

On LMB 0.8.1 with game build 1.0.2.1 and standalone ViceHook, the game loaded all 32 slot mappings. We switched pages in game and saw the extra outfits in the native list. The autosave kept all 32 records. After a removal and reinstallation test, we saved a new four-piece outfit through the native menu on page two. It went into slot 11 and left the first ten outfits unchanged. After a full restart, the character was wearing that outfit and it was still on page two. The final two outfits in the test fixture were copies placed there for verification. This mod does not add example outfits to your save.

In 0.1.2 we put an outfit from page two in a car trunk. It stayed that outfit back on page one, and the save after it holds the right one.

**Limitations** — This is a prerelease for testing. The menu sorts occupied rows before empty ones. The game can choose the first free slot when saving. Do not assume a selected blank row is the destination. Saving was tested with Lucia. Editing and deleting outfits, the second character and long-term saves still need testing. Only one mod can supply the story script archive and each catalog at a time.

## Build and install

Download the **[preview ZIP](https://github.com/DarthPotato/more-outfits/releases/tag/v0.1.2-preview)** from the release assets. The automatic source archive does not include the compiled plugins. Extract it to a short writable path. You need 64-bit Windows, Python 3.12 available as `python`, [vicerpf 0.5.0](https://github.com/0x000NULL/vicerpf/releases/tag/v0.5.0), your own 1.0.2.1 game files and LMB 0.8.1 with standalone [ViceHook](https://github.com/0x000NULL/vicehook) and the [vicerpf mod loader](https://github.com/0x000NULL/vicerpf-modloader). The tested loader files were `mods\ViceHook.dll` and `mods\vicerpf_mods.dll`. VISE refused the wardrobe hook in testing. Use a separate standalone installation. Keep your existing VISE or ViceGarage setup intact.

Close the game and back up your entire data folder, including storage. Use a disposable save that does not depend on other mods. The installer copies the runtime binaries, both loader DLLs and the data folder. It does not bring across other plugins. Progress in this copy is separate from normal play.

In PowerShell, open the extracted release folder. Adjust the paths in both commands. Choose two new folders for the build and the playable copy. Building takes several minutes. The scripts never download game data. The `-ExecutionPolicy Bypass` part is needed because Windows blocks downloaded scripts by default. Any drive works.

~~~powershell
powershell -ExecutionPolicy Bypass -File .\Build-Preview.ps1 -Game 'D:\GTA6' -ViceRpf 'D:\Tools\vicerpf.exe' -Output 'D:\OutfitsBuild'
powershell -ExecutionPolicy Bypass -File .\Install-Preview.ps1 -Game 'D:\GTA6' -Lmb 'D:\LMB' -Data 'D:\TestBackup\data' -Built 'D:\OutfitsBuild' -Destination 'D:\OutfitsPlay'
~~~

- `Game` contains `game_scarlett_master.exe`. `Lmb` contains `bin` and `mods`. `Data` contains the account folder that holds `saves` and `storage`.
- For a combined catalog, add `-GarageCatalog 'D:\GarageBackup\catalog_sp.rpf'` to the build command using the original [Two-Car Garages](https://github.com/DarthPotato/two-car-garages) catalog. This only preserves its catalog changes. The installer does not install that mod's other components.
- Wait for a verified build and successful installation. Never install an incomplete output. Start the test with `powershell -ExecutionPolicy Bypass -File D:\OutfitsPlay\Play-Preview.ps1`.
- Check the new `runtime\mods\MoreOutfits.log` for `ACTIVE 31 -> 53`. Check `ViceHook.log` for `WardrobePages: ready`. If initialization stops, exit without saving. Never hot-reload these plugins.

## Change pages

Close the wardrobe completely. Press **Page Down** or **]** for the next page and **Page Up** or **[** for the previous page. Wait for the page notification and reopen Saved Outfits. Page Up from the first page goes directly to the last page. Page keys work a few seconds after the game loads.

The mod goes back to page one by itself once you are about 12 metres away from where you changed the page. The trunk keeps the outfits you put in it, whichever page they came from. It still holds five.

| Page | Slots |
| --- | --- |
| 1 | 1–10 |
| 2 | 11–20 |
| 3 | 21–30 |
| 4 | 23–32 |

The last page overlaps page three so the game can always show ten slots. Slots 23–30 refer to the same records on both pages. The fourth page adds only slots 31 and 32.

To try saving, wear a custom combination of items you own. Some complete presets keep the Save action disabled. Select an Empty row and use the game's Save Current Outfit prompt once. On the default keyboard layout this is **F**. Once a row is occupied, **F can mean Delete**. Check the prompt before pressing it again.

## Uninstall or return to normal play

1. Exit the game. Copy the full preview `data` directory somewhere safe if you may want the extra outfits or progress later.
2. Use your original launcher and original data. The preview never replaces either. Do not transfer the preview save into an unmodded game. Even loading without manually saving can trigger an autosave.
3. To remove the preview, discard only the separate play and build folders once you have backed up anything you want to keep. To return, reinstall into a new folder using the preserved **modded** data as input. Reinstalling cannot recover discarded clothing records from a rewritten save.

No game archives, game executables, personal saves or example outfits are included. The generated game archives are for local use. This is an independent mod project.

## Source build

The two plugins build on Windows x64 with Visual Studio 2022 Build Tools and the C++ workload. Run `build.bat test "D:\GTA6\game_scarlett_master.exe"` and `build-pages.bat` from the source folder. Both test harnesses must finish with PASS. Then follow the local build steps above. The included ViceHook SDK headers and import library are covered by LICENSE-ViceHook. The script listing checks use [vicerpf 0.5.0](https://github.com/0x000NULL/vicerpf/tree/v0.5.0).
