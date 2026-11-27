# SaveRetry

A single-player ASI plugin for GTA San Andreas 1.0 US Hoodlum. It saves after successful missions and offers to return CJ to the mission start after a failure.

## Installation

Extract the contents of the release ZIP into a new folder under `modloader`. Keep `SaveRetry.asi`, `SaveRetry.ini`, and the `translations` folder together. Remove any earlier installation of this mod or the legacy Autosave CLEO script from Mod Loader before starting the game. The ASI works without CLEO and stays inactive in multiplayer.

**By default, autosave replaces slot 8.** Set `Slot` under `[Autosave]` to another slot or set `Enabled=0` to disable automatic saving. Autosaves wait for the mission script to exit. Old autosaves created by earlier builds may still contain an unfinished mission script.

`SaveRetry.ini` is optional. Missing or invalid settings use the defaults documented in the template. Diagnostic logging is off by default. Set `EnableLogging=1` to write `SaveRetry.log` beside the ASI.

## Mission retry

After a failure, the standard GTA help box offers retry and dismiss using the configured conversation controls (Y and N by default). The response window is 10 seconds by default. Accepting fades the screen to black, returns CJ to the saved position, and restores his money, weapons, health, armour and game clock. Enter the mission marker again to launch the mission through GTA. Declining or letting the prompt expire continues gameplay.

With `ResetMissionVehicles=1`, accepting also removes tracked, empty vehicles created for that attempt. Pre-existing vehicles and occupied vehicles are preserved. Mission objects and broader world state are outside the scope of retry. An issue with the street entrance door disappearing on a repeat of *Small Town Bank* has been reported in a modded installation and has not been diagnosed.

The bundled prompts are `SaveRetry.american.fxt`, `SaveRetry.russian.fxt` and `SaveRetry.spanish.fxt`. `Language=auto` queries LanguageSwitcher when its API is available and otherwise uses the stock game setting. Set `Language=american`, `russian` or `spanish` to override detection. The Russian prompt is encoded for the Russian Localization Support font atlas. To edit a prompt, save the FXT as UTF-8 and keep the `ASRETRY` key and both `~k~~CONVERSATION_…~` button tags.

## Build

Install Visual Studio 2022 Build Tools with MSVC v143 x86 and the Windows SDK. Place plugin-sdk beside this repository or pass its path explicitly. This build uses plugin-sdk revision `15f15b60bbf74c106e1b496ff92c98764abf4605`.

```powershell
git clone https://github.com/DK22Pac/plugin-sdk.git ..\plugin-sdk
git -C ..\plugin-sdk checkout 15f15b60bbf74c106e1b496ff92c98764abf4605
.\build.ps1
```

The build produces `SaveRetry.asi` and uses `dumpbin` to inspect its architecture and runtime dependencies. The repository includes the plugin-sdk notice in `LICENSE.plugin-sdk.txt`.
