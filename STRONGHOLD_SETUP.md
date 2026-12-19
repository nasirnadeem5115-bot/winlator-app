# Stronghold Crusader setup in Winlator

This fork keeps the upstream Winlator runtime and adds four editable touchscreen control-profile starting points:

- Crusader - Simple
- Crusader - Power
- Crusader Extreme - Simple
- Crusader Extreme - Power

## Where to find the profiles

Open Winlator -> side menu -> Input Controls. The four profiles are created once on first profile load from the built-in RTS layout. Select a profile and use Controls Editor to move, resize, add, remove, or remap controls. The profile files remain separate, so edits to one game/mode do not overwrite another.

The starting layout is the upstream RTS control layout. It includes directional navigation, mouse/right-click and common keyboard modifiers/keys. It is a starting point, not a verified game-specific mapping: exact Crusader/Extreme hotkeys can differ by game build and should be confirmed in-game before treating a mapping as final.

## Trainer (works for real)

The purple **T** button opens the trainer panel. Its switches control `Trainer.exe`, which is built by CI from `trainer/trainer.c` and bundled in the APK. The app copies it to `C:\shtrainer\` inside the container and starts it automatically (about 12 s after the game screen opens, or when you open the panel). Switch commands go through `C:\shtrainer\cmd.txt`; the trainer answers in `status.txt`, and the panel shows its real status.

ON keeps that resource at 9999 or higher. Status shows "Trainer ACTIVE" only after the game build is verified or the gold address was found.

Both `Stronghold Crusader.exe` and `Stronghold_Crusader_Extreme.exe` are recognised automatically (gold address of player 1 and the resource layout were taken from the two exes), so only the ON/OFF switches are needed. The **Find gold** scan box appears only if the status says the build is not recognised (some other version).

Population (housing 999 + instant peasants), Popularity (100%), Unit health (your units take no damage) and the Power bar (Extreme only) are real toggles too. Addresses come from the exes plus public Cheat Engine tables, unit damage uses a small code patch that is removed when switched OFF.

## Build

The GitHub Actions workflow `.github/workflows/android-debug.yml` builds `:app:assembleDebug` and uploads `winlator-app-debug-apk` when successful.


## AI castle
The "AI castle" switch copies `castle.aiv` (your ten-tower castle) over all 16 AI lords x 8 castles in the game's `aiv` folder, keeping `.aiv.bak` backups; switching OFF restores the originals. It only affects a NEW skirmish. `aic.txt` (AI behaviour) is a Unofficial Crusader Patch file and is not used by the plain game.

Pick the lord in the spinner under the switches: only that lord's castles are replaced, all other lords keep their originals. The game reads the castle files when it starts, so close and reopen the game after changing it.
