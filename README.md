# SA-SaveRetry

A single-player ASI plugin for GTA San Andreas 1.0 US Hoodlum. It saves after successful missions and offers to return CJ to the mission start after a failure.

## Installation

Extract the contents of the release ZIP into a new folder under `modloader`. Keep `SaveRetry.asi`, `SaveRetry.ini`, and the `translations` folder together. Remove any earlier installation of this mod or the legacy Autosave CLEO script from Mod Loader before starting the game. The ASI works without CLEO and stays inactive in multiplayer.

**By default, autosave uses slot 8.** Set `Slot` under `[Autosave]` to another slot or set `Enabled=0` to disable automatic saving. Autosaves wait for the mission script to exit and for CJ to be on foot and in control. An occupied slot requires confirmation with the conversation controls (Y and N by default). Declining or waiting for the timeout leaves the save intact. Set `OverwriteTimeoutSeconds` under `[Autosave]` to a value from 1 to 120. It defaults to 10 game seconds. Old autosaves created by earlier builds may still contain an unfinished mission script.

`SaveRetry.ini` is optional. Missing or invalid settings use the defaults documented in the template. Diagnostic logging is off by default. Set `EnableLogging=1` to write `SaveRetry.log` beside the ASI.

Set `ConfirmOverwrite=0` under `[Autosave]` to overwrite an occupied slot without asking. Confirmation is enabled by default.

Autosaving waits at least 5 game seconds after mission success. Set `DelaySeconds` under `[Autosave]` to a value from 0 to 120. A value of 0 removes the delay.

After a successful autosave, GTA shows a localized confirmation with its standard help-box sound. Set `ShowSaveNotification=0` under `[Autosave]` to turn off both the message and sound.

## Mission retry

The retry prompt waits at least three game seconds after a detected failure. Set `RetryDelaySeconds` under `[Retry]` to a value from 0 to 120. A value of 0 removes the delay. The response timer starts when the prompt appears.

After a failure, the standard GTA help box offers retry and dismiss using the configured conversation controls (Y and N by default). The response window is 10 seconds by default. Accepting fades the screen to black, returns CJ to the saved position, and restores his money, weapons, health, armour, wanted level and game clock. Enter the mission marker again to launch the mission through GTA. Declining or letting the prompt expire continues gameplay.

Mission scripts handle vehicle cleanup after a failure. An issue with the street entrance door disappearing on a repeat of *Small Town Bank* has been reported in a modded installation and has not been diagnosed.

Retry prompts for recognized stock side activities are off by default. Set `SideMissions=1` under `[Retry]` to enable them for activities that trigger the standard mission failure prompt.

Collectible progress carries over after a failed attempt by default. Set `RestoreCollectibles=1` under `[Retry]` to restore tags, snapshots, horseshoes, oysters and unique jumps to their mission-start state.

Changes to CJ's physical attributes, hunger and skills carry over by default. Set `RestoreCharacterStats=1` under `[Retry]` to restore their mission-start values.

Set `RestoreClothes=1` under `[Retry]` to restore CJ's outfit, haircut and tattoos. The default is 0.

Set `RestoreMoney=0` under `[Retry]` to keep CJ's current cash balance when retrying. The default is 1.

Set `RestoreWeapons=0` to keep CJ's current inventory, ammunition and selected weapon. Set `RestoreHealthAndArmour=0` to keep his current health and armour. Both settings are under `[Retry]` and default to 1.

The bundled prompts are `SaveRetry.american.fxt`, `SaveRetry.russian.fxt` and `SaveRetry.spanish.fxt`. Under `[General]`, `Language=auto` queries LanguageSwitcher when its API is available and otherwise uses the stock game setting. Set `Language=american`, `russian` or `spanish` to override detection. The Russian prompt is encoded for the Russian Localization Support font atlas. To edit a prompt, save the FXT as UTF-8 and keep the `ASRETRY` key and both `~k~~CONVERSATION_…~` button tags.

## Build

Install Visual Studio 2022 Build Tools with MSVC v143 x86 and the Windows SDK. Place plugin-sdk beside this repository or pass its path explicitly. This build uses plugin-sdk revision `15f15b60bbf74c106e1b496ff92c98764abf4605`.

```powershell
git clone https://github.com/DK22Pac/plugin-sdk.git ..\plugin-sdk
git -C ..\plugin-sdk checkout 15f15b60bbf74c106e1b496ff92c98764abf4605
.\build.ps1
```

The build produces `SaveRetry.asi` and uses `dumpbin` to inspect its architecture and runtime dependencies. The repository includes the plugin-sdk notice in `LICENSE.plugin-sdk.txt`.
