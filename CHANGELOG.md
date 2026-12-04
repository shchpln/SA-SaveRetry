# Changelog

## 2026-12-04

- Avoid the explicit scene model eviction pass on long-distance retries.
- Treat entering a vehicle after the autosave overwrite prompt opens as a decline.
- Add a configurable delay before the mission retry prompt. Defaults to three seconds.
- Skip a redundant mission fade-out after retry teleport, allow the scripted fade-in, and reveal automatically when needed.
- Add independent retry settings for weapons and ammunition, and for health and armour. Both default to enabled.
- Add an INI switch for restoring CJ's cash balance on mission retry. Enabled by default.
- Add an optional outfit, haircut and tattoo rollback on mission retry.
- Move the shared language setting from Retry to General.
- Add an INI switch for restoring CJ's physical attributes, hunger and skills on retry. Disabled by default.
- Preserve collectibles by default and add an option to restore their mission-start state, including unique jumps.
- Restore CJ's physical attributes and skills, collectibles, and graffiti on mission retry.
- Restore collected respawning world pickups when retrying a mission, including AmmoChase one-time collection state.
- Wait for a fully black rendered frame before teleporting on mission retry.
- Add a localized suffix to new autosave titles, configurable with `ShowNameSuffix`.

## 2026-12-02

- Feat: Disable retry prompts for stock side activities by default and add an INI option to enable them.
- Fix: Always restore the mission-start wanted level on retry.
- Feat: Ask for confirmation before replacing an occupied autosave slot, with a configurable ten-second timeout and an option to disable the prompt.
- Fix: Remove additional vehicle tracking and deletion from mission retry.
- Fix: Remove the broad streaming reset from mission retry and load the destination scene and collision for long-distance or cross-area returns.
- Feat: Add a configurable delay before autosaving after a successful mission, defaulting to five seconds.

## 2026-11-29

- Validate the native save size and checksum before replacing an autosave slot.
- Restored the wait for CJ to exit his vehicle before autosaving after a successful mission.
- Added a localized help box with the standard GTA interface sound after successful autosaves. Added `ShowSaveNotification`, enabled by default.

## 2026-11-27

- Unreleased: restore the mission-start wanted level when accepting a retry. Added `RestoreWantedLevel`, enabled by default.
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
