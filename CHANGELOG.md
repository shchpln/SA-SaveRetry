# Changelog

## 2026-11-27

- Removed Windows version metadata from the ASI. The release archive retains the 1.0 version number.

- Released version 1.0. Changed the default for `EnableLogging` from `1` to `0` and named the diagnostic file `SaveRetry.log`.
- Prepared the initial public source and release package for SaveRetry. The release uses SaveRetry.asi, SaveRetry.ini and SaveRetry-prefixed FXT files. Renamed the main source file from Autosave.cpp to SaveRetry.cpp.

## 2026-11-26

- Added `ResetMissionVehicles`, enabled by default, to remove surviving empty vehicles created for a failed mission.
- Delayed autosaving until the mission script exits to prevent the game from attempting to resume transient mission bytecode on load.
- Added a fully black frame before restoring the player and a camera update before revealing the destination.

## 2026-11-25

- Replaced the legacy CLEO implementation with a single-player ASI and removed the mod's post-mission bonuses.
- Limited autosaving to successful missions. The default save slot is 8.
- Replaced the frozen Y/N overlay with a native help box and interface sound. The default response window is 10 seconds.
- Added English (US), Russian and Spanish FXT files with optional automatic language detection through LanguageSwitcher.
- Retry restores the player and game clock at the mission start. The player launches the next attempt through the game's marker.
