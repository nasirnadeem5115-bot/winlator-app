# Stronghold Crusader setup in Winlator

This fork keeps the upstream Winlator runtime and adds four editable touchscreen control-profile starting points:

- Crusader - Simple
- Crusader - Power
- Crusader Extreme - Simple
- Crusader Extreme - Power

## Where to find the profiles

Open Winlator -> side menu -> Input Controls. The four profiles are created once on first profile load from the built-in RTS layout. Select a profile and use Controls Editor to move, resize, add, remove, or remap controls. The profile files remain separate, so edits to one game/mode do not overwrite another.

The starting layout is the upstream RTS control layout. It includes directional navigation, mouse/right-click and common keyboard modifiers/keys. It is a starting point, not a verified game-specific mapping: exact Crusader/Extreme hotkeys can differ by game build and should be confirmed in-game before treating a mapping as final.

## Important runtime and trainer status

This repository does not bundle Stronghold game executables or copyrighted game data. Import/install your own legally obtained game files into a Winlator container and create a shortcut to the correct executable.

No trainer toggles are exposed as working cheats yet. Real resource/unit/building cheats require the exact game executable build, architecture, memory layout and in-game validation. The app must not display fake ON/OFF switches or write guessed memory addresses. A game-specific trainer remains blocked until both game executables (or their version/hash information) are available for analysis and a safe single-player test.

## Build

The GitHub Actions workflow `.github/workflows/android-debug.yml` builds `:app:assembleDebug` and uploads `winlator-app-debug-apk` when successful.
