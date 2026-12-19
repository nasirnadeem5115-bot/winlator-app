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

If the status asks for it, use **Find gold**: type the gold number shown in the game, press Scan, change your gold in game, type the new number, press Next. This works for both `Stronghold Crusader.exe` and `Stronghold_Crusader_Extreme.exe`; other resources are located relative to gold (verify the "Now:" numbers match the game's HUD).

Population, Popularity and Unit health are not available yet (no verified addresses).

## Build

The GitHub Actions workflow `.github/workflows/android-debug.yml` builds `:app:assembleDebug` and uploads `winlator-app-debug-apk` when successful.
