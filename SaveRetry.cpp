#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "CAudioEngine.h"
#include "CCamera.h"
#include "CClock.h"
#include "CDraw.h"
#include "CGame.h"
#include "CGenericGameStorage.h"
#include "CHeli.h"
#include "CHud.h"
#include "CMenuManager.h"
#include "CPad.h"
#include "CPlayerPed.h"
#include "CStats.h"
#include "CStreaming.h"
#include "CText.h"
#include "CTheScripts.h"
#include "CTimer.h"
#include "CWeaponInfo.h"
#include "CWorld.h"
#include "CWanted.h"
#include "Events.h"
#include "GameVersion.h"
#include "common.h"
#include "eStats.h"
#include "extensions/ScriptCommands.h"
#include "NativeSaveFile.h"

namespace {
namespace fs = std::filesystem;
constexpr std::string_view yesToken = "~k~~CONVERSATION_YES~";
constexpr std::string_view noToken = "~k~~CONVERSATION_NO~";
constexpr std::string_view englishDefault =
    "Press ~k~~CONVERSATION_YES~ to retry this mission or ~k~~CONVERSATION_NO~ to dismiss.";
constexpr const char* overwriteDefault =
    "The autosave slot is occupied. Overwrite it? ~k~~CONVERSATION_YES~ - Yes, ~k~~CONVERSATION_NO~ - No.";
constexpr unsigned maxPromptBytes = 255;
constexpr unsigned hudStyleCount = 7;
// CHud::DrawHelpText reports frontend event 32 on normal help-box appearance.
// Verified at 0x58B81F in the local 1.0 US Hoodlum executable.
constexpr int helpBoxAudioEvent = 32;

enum class Language { Auto, American, Russian, Spanish };
enum class Phase { Idle, Mission, Resolving, SavePending, OverwritePrompt, RetryPending, Prompt, RetryFade, RetryBlack, RetryReveal };
// CCamera fades the overlay in with 0 (to black) and out with 1 (to gameplay).
constexpr short fadeToBlack = 0;
constexpr short fadeFromBlack = 1;
constexpr float retryFadeSeconds = 0.5f;

struct SavedWeapon {
    eWeaponType type{};
    unsigned ammo{};
    unsigned clip{};
};

struct SavedClock {
    unsigned char hours{}, minutes{}, date{}, month{}, weekday{};
    unsigned short seconds{};
    unsigned tickElapsed{};

    void Capture() {
        hours = CClock::ms_nGameClockHours;
        minutes = CClock::ms_nGameClockMinutes;
        seconds = CClock::ms_nGameClockSeconds;
        date = CClock::ms_nGameClockDays;
        month = CClock::ms_nGameClockMonth;
        weekday = CClock::CurrentDay;
        tickElapsed = CTimer::m_snTimeInMilliseconds - CClock::ms_nLastClockTick;
    }

    void Restore() const {
        CClock::ms_nGameClockHours = hours;
        CClock::ms_nGameClockMinutes = minutes;
        CClock::ms_nGameClockSeconds = seconds;
        CClock::ms_nGameClockDays = date;
        CClock::ms_nGameClockMonth = month;
        CClock::CurrentDay = weekday;
        // Keep the current engine timer. Only restore the position within the game minute.
        CClock::ms_nLastClockTick = CTimer::m_snTimeInMilliseconds -
            std::min(tickElapsed, CClock::ms_nMillisecondsPerGameMinute);
    }
};

struct Snapshot {
    CVector position{};
    float heading{}, health{}, armour{};
    int money{}, area{};
    int wantedLevel{};
    bool hasWantedLevel{};
    unsigned selectedWeapon{};
    std::array<SavedWeapon, 13> weapons{};
    SavedClock clock;
};

fs::path directory, iniPath;
std::ofstream logFile;
bool autosaveEnabled = true, retryEnabled = true;
bool retrySideMissions = false;
bool currentMissionIsSide{};
bool showSaveNotification = true;
bool saveNotificationPending = false;
unsigned saveNotificationSince{};
unsigned timeoutMs = 10000;
unsigned saveDelayMs = 5000;
unsigned overwriteTimeoutMs = 10000;
bool confirmOverwrite = true;
int saveSlot = 7;
Language language = Language::Auto;
std::array<std::string, 4> prompts;
std::array<std::string, 4> saveMessages;
std::array<std::string, 4> overwritePrompts;
std::string autosaveTarget;
Phase phase = Phase::Idle;
Snapshot snapshot;
float passedAtStart{};
unsigned phaseSince{};
unsigned retryFadeStarted{};
bool failureSeen{}, failureWasVisible{};
std::string ownedHelp;

void Log(const char* message) {
    if (logFile) logFile << message << std::endl;
}

fs::path ModuleDirectory(HMODULE module) {
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size()) return {};
    path.resize(length);
    return fs::path(path).parent_path();
}

std::wstring ReadIni(const fs::path& path, const wchar_t* section, const wchar_t* key) {
    wchar_t value[128]{};
    GetPrivateProfileStringW(section, key, L"", value, static_cast<DWORD>(std::size(value)), path.c_str());
    return value;
}

long ReadNumber(const wchar_t* section, const wchar_t* key, long fallback, long min, long max) {
    const auto value = ReadIni(iniPath, section, key);
    wchar_t* end{};
    const auto number = std::wcstol(value.c_str(), &end, 10);
    return end != value.c_str() && !*end && number >= min && number <= max ? number : fallback;
}

std::string EncodeGameText(const std::string& utf8, Language target) {
    if (utf8.empty() || utf8.size() > 1024) return {};
    wchar_t wide[1024];
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        utf8.data(), static_cast<int>(utf8.size()), wide, static_cast<int>(std::size(wide)));
    if (!count || count > maxPromptBytes) return {};

    // Cyrillic indices follow the Russian Localization Support atlas used by LanguageSwitcher.
    constexpr std::wstring_view cyrillic = L"БФГДЖИЙЛЗЦЩВПЧШТЪЫЬЭЮЯМбфгджийлзцщвпчштъыьэюяНнм";
    constexpr std::wstring_view lookalikes = L"АЕКОРСУХаеокрсух";
    constexpr std::string_view latin = "AEKOPCYXaeokpcyx";
    // Western glyph indices follow the PC GXT alphabet, including misión (ó = 0xA6).
    constexpr std::wstring_view western = L"ÀÁÂÄÆÇÈÉÊËÌÍÎÏÒÓÔÖÙÚÛÜßàáâäæçèéêëìíîïòóôöùúûüÑñ";
    std::string encoded;
    for (int i = 0; i < count; ++i) {
        const auto ch = wide[i];
        if (ch >= 32 && ch < 127) {
            encoded.push_back(static_cast<char>(ch));
        } else if (target == Language::Russian) {
            const auto lookalike = lookalikes.find(ch);
            const auto glyph = cyrillic.find(ch);
            if (lookalike != std::wstring_view::npos) encoded.push_back(latin[lookalike]);
            else if (glyph != std::wstring_view::npos && !(glyph >= 16 && glyph <= 18))
                encoded.push_back(static_cast<char>(0x80 + glyph));
            else return {};
        } else if (target == Language::Spanish && ch == L'¿') {
            encoded.push_back(static_cast<char>(0xAF));
        } else {
            const auto glyph = western.find(ch);
            if (glyph == std::wstring_view::npos) return {};
            encoded.push_back(static_cast<char>(0x80 + glyph));
        }
    }
    return encoded;
}

void LoadMessages(Language target, const wchar_t* filename) {
    std::ifstream input(directory / L"translations" / filename, std::ios::binary);
    std::string line;
    while (std::getline(input, line)) {
        if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto separator = line.find_first_of(" \t");
        if (separator == std::string::npos) continue;
        const std::string_view key(line.data(), separator);
        const auto index = static_cast<unsigned>(target);
        auto* choice = retryEnabled && key == "ASRETRY" ? &prompts[index] :
            autosaveEnabled && confirmOverwrite && key == "ASOVRWR" ? &overwritePrompts[index] : nullptr;
        if (choice && choice->empty()) {
            auto message = EncodeGameText(line.substr(separator + 1), target);
            if (message.find(yesToken) != std::string::npos && message.find(noToken) != std::string::npos)
                *choice = std::move(message);
        } else if (key == "ASSAVED" && saveMessages[index].empty()) {
            saveMessages[index] = EncodeGameText(line.substr(separator + 1), target);
        }
    }
    if (retryEnabled && prompts[static_cast<unsigned>(target)].empty())
        Log("Missing or invalid ASRETRY translation. English fallback available.");
}

Language DetectLanguage() {
    // Resolve on the game thread when showing a prompt so load order and live language
    // changes are handled. The registered IDs identify the active pack's language.
    constexpr int spanishId = 4;
    constexpr int russianId = 5;
    using GetLanguageId = int (__cdecl*)();
    if (const auto module = GetModuleHandleW(L"LanguageSwitcher.asi")) {
        if (const auto getId = reinterpret_cast<GetLanguageId>(GetProcAddress(module, "GetCurrentLanguageId"))) {
            const int id = getId();
            if (id == russianId) return Language::Russian;
            if (id == spanishId) return Language::Spanish;
            return Language::American;
        }
    }
    return FrontEndMenuManager.m_nPrefsLanguage == spanishId ? Language::Spanish : Language::American;
}

const char* LocalizedText(const std::array<std::string, 4>& messages, const char* fallback) {
    const auto selected = language == Language::Auto ? DetectLanguage() : language;
    const auto& translated = messages[static_cast<unsigned>(selected)];
    if (!translated.empty()) return translated.c_str();
    const auto& english = messages[static_cast<unsigned>(Language::American)];
    return english.empty() ? fallback : english.c_str();
}

void ClearOwnedHelp() {
    // A vehicle, shop or another mod may have replaced our HUD help message.
    if (!ownedHelp.empty() && ownedHelp == CHud::m_pHelpMessage)
        CHud::SetHelpMessage(nullptr, false, false, false);
    ownedHelp.clear();
}

bool ShowChoicePrompt(const char* text) {
    if (CHud::HelpMessageDisplayed()) return false;
    CHud::SetHelpMessage(text, false, true, false);
    if (!CHud::HelpMessageDisplayed() || !CHud::m_pHelpMessage[0]) return false;
    ownedHelp = CHud::m_pHelpMessage;
    // Permanent help opens directly, bypassing its normal appearance sound.
    AudioEngine.ReportFrontendAudioEvent(helpBoxAudioEvent, 0.0f, 1.0f);
    return true;
}

void DismissOverwritePrompt() {
    ClearOwnedHelp();
    autosaveTarget.clear();
    phase = Phase::Idle;
}

bool OwnsRetryFade() {
    return TheCamera.m_nFadeStartTime == retryFadeStarted && TheCamera.m_nFadeInOutFlag == fadeToBlack &&
        TheCamera.m_fFadeDuration == retryFadeSeconds;
}

bool IsRetryTransition() {
    return phase == Phase::RetryFade || phase == Phase::RetryBlack || phase == Phase::RetryReveal;
}

void ResetMission() {
    saveNotificationPending = false;
    if (phase == Phase::OverwritePrompt) DismissOverwritePrompt();
    if (retryEnabled) {
        if (IsRetryTransition() && OwnsRetryFade()) TheCamera.Fade(retryFadeSeconds, fadeFromBlack);
        ClearOwnedHelp();
        failureSeen = false;
        failureWasVisible = false;
    }
    phase = Phase::Idle;
}

bool FailureVisible() {
    // M_FAIL is the stock failure banner, resolved through the currently loaded GXT.
    const auto* failed = TheText.Get("M_FAIL");
    return failed && *failed && std::any_of(CHud::m_BigMessage, CHud::m_BigMessage + hudStyleCount,
        [failed](const char* text) { return std::strncmp(text, failed, 128) == 0; });
}

void RememberStart(CPlayerPed& player, const CPlayerInfo& info) {
    snapshot.position = player.GetPosition();
    snapshot.heading = player.GetHeading();
    snapshot.health = player.m_fHealth;
    snapshot.armour = player.m_fArmour;
    snapshot.money = info.m_nMoney;
    const auto* wanted = player.GetWanted();
    snapshot.hasWantedLevel = wanted != nullptr;
    if (wanted) snapshot.wantedLevel = static_cast<int>(wanted->m_nWantedLevel);
    snapshot.area = player.m_nAreaCode;
    snapshot.selectedWeapon = player.m_nSelectedWepSlot;
    snapshot.clock.Capture();
    for (size_t slot = 0; slot < snapshot.weapons.size(); ++slot) {
        const auto& weapon = player.m_aWeapons[slot];
        snapshot.weapons[slot] = {weapon.m_eWeaponType, weapon.m_nAmmoTotal, weapon.m_nAmmoInClip};
    }
}

bool MultiplayerActive() {
    return GetModuleHandleW(L"samp.dll") || GetModuleHandleW(L"omp-client.dll");
}

void RestoreStart(CPlayerPed& player, CPlayerInfo& info) {
    const auto displacement = player.GetPosition() - snapshot.position;
    constexpr float localRetryDistance = 200.0f;
    const bool loadDestination = CGame::currArea != snapshot.area ||
        displacement.x * displacement.x + displacement.y * displacement.y +
            displacement.z * displacement.z > localRetryDistance * localRetryDistance;
    // The native warp command detaches the actor and updates the vehicle's occupants.
    if (player.bInVehicle) {
        plugin::Command<plugin::Commands::WARP_CHAR_FROM_CAR_TO_COORD>(static_cast<CPed*>(&player),
            snapshot.position.x, snapshot.position.y, snapshot.position.z);
    }
    CGame::currArea = snapshot.area;
    player.m_nAreaCode = static_cast<unsigned char>(snapshot.area);
    player.Teleport(snapshot.position, false);
    player.SetHeading(snapshot.heading);
    if (loadDestination) {
        CStreaming::LoadSceneCollision(&snapshot.position);
        CStreaming::LoadScene(&snapshot.position);
    }

    std::vector<int> models;
    for (const auto& weapon : snapshot.weapons) {
        if (weapon.type == WEAPONTYPE_UNARMED) continue;
        const auto* data = CWeaponInfo::GetWeaponInfo(weapon.type);
        for (const int model : {data->m_nModelId, data->m_nModelId2}) {
            if (model <= 0 || std::find(models.begin(), models.end(), model) != models.end()) continue;
            models.push_back(model);
            CStreaming::RequestModel(model, 0);
        }
    }
    if (!models.empty()) CStreaming::LoadAllRequestedModels(false);
    player.ClearWeapons();
    for (size_t slot = 0; slot < snapshot.weapons.size(); ++slot) {
        const auto& weapon = snapshot.weapons[slot];
        if (weapon.type == WEAPONTYPE_UNARMED) continue;
        player.GiveWeapon(weapon.type, weapon.ammo, true);
        auto& restored = player.m_aWeapons[slot];
        if (restored.m_eWeaponType == weapon.type)
            restored.m_nAmmoInClip = std::min(weapon.clip, restored.m_nAmmoTotal);
    }
    if (snapshot.selectedWeapon < snapshot.weapons.size())
        player.SetCurrentWeapon(static_cast<int>(snapshot.selectedWeapon));
    info.m_nMoney = snapshot.money;
    player.m_fHealth = snapshot.health;
    player.m_fArmour = snapshot.armour;
    if (snapshot.hasWantedLevel) {
        // The native setter updates pursuit state along with the displayed stars.
        if (auto* wanted = player.GetWanted()) wanted->SetWantedLevel(snapshot.wantedLevel);
    }
}

bool MissionScriptStillActive() {
    if (CTheScripts::bAlreadyRunningAMissionScript) return true;
    const auto missionStart = reinterpret_cast<uintptr_t>(CTheScripts::MissionBlock);
    const auto missionEnd = missionStart + 69000; // MissionBlock size in plugin-sdk for 1.0 US.
    for (auto* script = CTheScripts::pActiveScripts; script; script = script->m_pNext) {
        if (script->m_bIsExternal) continue;
        const auto ip = reinterpret_cast<uintptr_t>(script->m_pCurrentIP);
        if (script->m_bIsMission || (ip >= missionStart && ip < missionEnd)) return true;
    }
    return false;
}

bool SideMissionScriptActive() {
    // Stock side-activity script names from main.scm. Story branches such as
    // Zero and Wang Cars use their regular story mission scripts.
    constexpr const char* names[]{
        "NONE", "DUAL", "SHTR", "GRAV", "OTB", "POOL2", "LOWR", "ZERO5",
        "SHRANGE", "GYMLS", "GYMSF", "GYMLV", "TRUCK", "QUARRY", "BOAT", "BSKOOL",
        "TAXIODD", "AMBULAN", "FIRETRU", "COPCAR", "BURGJB", "FREIGHT", "PIMP",
        "BLOOD", "KICKSTA", "TRIA", "BCOUR", "MTBIKER", "STUNT", "BUYPRO1"
    };
    for (auto* script = CTheScripts::pActiveScripts; script; script = script->m_pNext) {
        if (!script->m_bIsMission || script->m_bIsExternal) continue;
        if (std::any_of(std::begin(names), std::end(names), [script](const char* name) {
            return _strnicmp(script->m_szName, name, sizeof script->m_szName) == 0;
        })) return true;
    }
    return false;
}

std::string AutosavePath() {
    auto* const saveName = CGenericGameStorage::ms_ValidSaveName;
    std::array<char, 256> previousName{};
    std::copy_n(saveName, previousName.size(), previousName.begin());
    CGenericGameStorage::MakeValidSaveName(saveSlot);
    const std::string finalName(saveName);
    std::copy(previousName.begin(), previousName.end(), saveName);
    return finalName;
}

void SaveAfterMission(const std::string& finalName, save_retry::SaveFileKind kind) {
    // SaveSlot normally runs safehouse side effects first (including advancing time).
    // Set the native filename and call its serializer directly. Both calls were verified
    // in the local 1.0 US Hoodlum SaveSlot disassembly at 0x619060.
    auto* const saveName = CGenericGameStorage::ms_ValidSaveName;
    auto* const lastSavedName = CGenericGameStorage::ms_SaveFileNameJustSaved;
    std::array<char, 256> previousName{};
    std::array<char, 260> previousLastSaved{};
    std::copy_n(saveName, previousName.size(), previousName.begin());
    std::copy_n(lastSavedName, previousLastSaved.size(), previousLastSaved.begin());
    const bool saved = save_retry::WriteNativeSaveFile(finalName, kind,
        [&](const char* temporary) {
            const auto length = std::strlen(temporary);
            if (length >= previousName.size()) return false;
            std::copy_n(temporary, length + 1, saveName);
            const bool serialized = CGenericGameStorage::GenericSave(0);
            std::copy(previousName.begin(), previousName.end(), saveName);
            return serialized;
        });
    if (saved) {
        std::copy_n(finalName.c_str(), finalName.size() + 1, lastSavedName);
        Log("Autosave written.");
        saveNotificationPending = showSaveNotification;
        saveNotificationSince = CTimer::m_snTimeInMilliseconds;
    } else {
        std::copy(previousLastSaved.begin(), previousLastSaved.end(), lastSavedName);
        Log("Autosave failed. Previous slot was preserved.");
    }
}

void Update() {
    if (MultiplayerActive()) return;
    auto& info = CWorld::Players[0];
    auto* player = info.m_pPed;
    if (!player || CWorld::Players[1].m_pPed || CGame::bMissionPackGame) {
        ResetMission();
        return;
    }
    if (FrontEndMenuManager.m_bMenuActive) {
        if (phase == Phase::OverwritePrompt) DismissOverwritePrompt();
        return;
    }

    const unsigned now = CTimer::m_snTimeInMilliseconds;
    const bool onMission = CTheScripts::IsPlayerOnAMission();
    bool newFailure = false;
    if (retryEnabled) {
        const bool failureVisible = FailureVisible();
        newFailure = failureVisible && !failureWasVisible;
        failureWasVisible = failureVisible;
    }
    auto* pad = CPad::GetPad(0);
    const bool controllable = !TheCamera.m_bWideScreenOn && !pad->DisablePlayerControls &&
        info.m_nPlayerState == PLAYERSTATE_PLAYING && player->m_fHealth > 0.0f;
    const bool ready = controllable && !TheCamera.m_bFading;
    if (phase == Phase::OverwritePrompt) {
        if (onMission || !ready || player->bInVehicle || now - phaseSince >= overwriteTimeoutMs ||
            ownedHelp != CHud::m_pHelpMessage || pad->ConversationNoJustDown()) {
            DismissOverwritePrompt();
        } else if (pad->ConversationYesJustDown()) {
            if (!MissionScriptStillActive()) {
                const auto path = std::move(autosaveTarget);
                DismissOverwritePrompt();
                SaveAfterMission(path, save_retry::SaveFileKind::Autosave);
            }
        }
    }
    if (saveNotificationPending) {
        if (onMission || now - saveNotificationSince >= 10000) {
            saveNotificationPending = false;
        } else if (ready && phase == Phase::Idle && !CHud::HelpMessageDisplayed()) {
            const auto* message = LocalizedText(saveMessages, "Game saved.");
            // Non-permanent help uses GTA's normal appearance sound and display timer.
            CHud::SetHelpMessage(message, true, false, false);
            saveNotificationPending = std::strcmp(CHud::m_pHelpMessage, message) != 0;
        }
    }

    if (retryEnabled && IsRetryTransition()) {
        if (!OwnsRetryFade() || onMission || !controllable) {
            // A mission or another camera transition may take control while fading.
            ResetMission();
        } else {
            if (phase == Phase::RetryFade && !TheCamera.m_bFading) {
                // The fade value used for drawing must reach full opacity. Let the
                // frame finish so the old scene is covered before moving the player.
                if (CDraw::FadeValue == 255) phase = Phase::RetryBlack;
                else ResetMission();
            } else if (phase == Phase::RetryBlack) {
                if (CDraw::FadeValue != 255) {
                    ResetMission();
                    return;
                }
                RestoreStart(*player, info);
                snapshot.clock.Restore();
                Log("Restored mission-start player state and clock under a black screen.");
                // Keep the overlay through the first camera update at the destination.
                phase = Phase::RetryReveal;
            } else if (phase == Phase::RetryReveal) {
                TheCamera.Fade(retryFadeSeconds, fadeFromBlack);
                phase = Phase::Idle;
            }
            return;
        }
    }

    if (onMission) {
        if (phase != Phase::Mission) {
            passedAtStart = CStats::GetStatValue(STAT_MISSIONS_PASSED);
            if (retryEnabled) {
                ClearOwnedHelp();
                failureSeen = false;
                currentMissionIsSide = false;
                RememberStart(*player, info);
            }
            phase = Phase::Mission;
        }
        if (retryEnabled) {
            failureSeen |= newFailure;
            if (!retrySideMissions && !currentMissionIsSide)
                currentMissionIsSide = SideMissionScriptActive();
        }
        return;
    }

    if (phase == Phase::Mission) {
        phase = Phase::Resolving;
        phaseSince = now;
    }
    if (phase == Phase::Resolving) {
        // Mission cleanup and the result HUD can land on different script frames.
        if (retryEnabled) failureSeen |= newFailure;
        if (CStats::GetStatValue(STAT_MISSIONS_PASSED) > passedAtStart) {
            phase = autosaveEnabled ? Phase::SavePending : Phase::Idle;
            phaseSince = now;
        } else if (retryEnabled && failureSeen) {
            phase = currentMissionIsSide ? Phase::Idle : Phase::RetryPending;
        } else if (now - phaseSince >= 4000) {
            phase = Phase::Idle;
        }
    }

    if (phase == Phase::SavePending && now - phaseSince >= saveDelayMs && ready && !player->bInVehicle) {
        // $ONMISSION can clear before the thread exits. The save stores script IPs
        // but cannot reload bytecode from the transient mission block.
        if (MissionScriptStillActive()) return;
        auto path = AutosavePath();
        const DWORD attributes = GetFileAttributesA(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            phase = Phase::Idle;
            if (GetLastError() == ERROR_FILE_NOT_FOUND)
                SaveAfterMission(path, save_retry::SaveFileKind::NewAutosave);
            else
                Log("Could not check the autosave slot.");
        } else if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
            phase = Phase::Idle;
            Log("Autosave slot path is a directory.");
        } else if (!confirmOverwrite) {
            phase = Phase::Idle;
            SaveAfterMission(path, save_retry::SaveFileKind::Autosave);
        } else if (ShowChoicePrompt(LocalizedText(overwritePrompts, overwriteDefault))) {
            autosaveTarget = std::move(path);
            phase = Phase::OverwritePrompt;
            phaseSince = now;
        }
        return; // A confirmation must arrive on a later frame.
    }
    if (!retryEnabled) return;
    if (phase == Phase::RetryPending) {
        if (now - phaseSince >= 90000) {
            phase = Phase::Idle;
        } else if (ready && ShowChoicePrompt(LocalizedText(prompts, englishDefault.data()))) {
            phase = Phase::Prompt;
            phaseSince = now;
        }
        return; // Do not consume the key press from before the prompt appeared.
    }
    if (phase != Phase::Prompt) return;
    if (now - phaseSince >= timeoutMs || ownedHelp != CHud::m_pHelpMessage ||
        !ready || pad->ConversationNoJustDown()) {
        ClearOwnedHelp();
        phase = Phase::Idle;
    } else if (pad->ConversationYesJustDown()) {
        ClearOwnedHelp();
        TheCamera.SetFadeColour(0, 0, 0);
        TheCamera.Fade(retryFadeSeconds, fadeToBlack);
        retryFadeStarted = TheCamera.m_nFadeStartTime;
        phase = Phase::RetryFade;
    }
}

void Initialize(HMODULE module) {
    directory = ModuleDirectory(module);
    if (directory.empty()) return;
    iniPath = directory / L"SaveRetry.ini";
    if (ReadNumber(L"General", L"EnableLogging", 0, 0, 1))
        logFile.open(directory / L"SaveRetry.log", std::ios::trunc);

    if (GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x400000) ||
        plugin::GetGameVersion() != GAME_10US_HOODLUM) {
        Log("Unsupported game executable. Gameplay disabled.");
        return;
    }
    autosaveEnabled = ReadNumber(L"Autosave", L"Enabled", 1, 0, 1) != 0;
    confirmOverwrite = ReadNumber(L"Autosave", L"ConfirmOverwrite", 1, 0, 1) != 0;
    showSaveNotification = ReadNumber(L"Autosave", L"ShowSaveNotification", 1, 0, 1) != 0;
    retryEnabled = ReadNumber(L"Retry", L"Enabled", 1, 0, 1) != 0;
    if (retryEnabled) {
        retrySideMissions = ReadNumber(L"Retry", L"SideMissions", 0, 0, 1) != 0;
        timeoutMs = static_cast<unsigned>(ReadNumber(L"Retry", L"RetryTimeoutSeconds", 10, 1, 120)) * 1000;
    }
    saveSlot = static_cast<int>(ReadNumber(L"Autosave", L"Slot", 8, 1, 8)) - 1;
    saveDelayMs = static_cast<unsigned>(ReadNumber(L"Autosave", L"DelaySeconds", 5, 0, 120)) * 1000;
    overwriteTimeoutMs = static_cast<unsigned>(ReadNumber(L"Autosave", L"OverwriteTimeoutSeconds", 10, 1, 120)) * 1000;
    if (retryEnabled || autosaveEnabled) {
        const auto setting = ReadIni(iniPath, L"Retry", L"Language");
        if (_wcsicmp(setting.c_str(), L"american") == 0) language = Language::American;
        if (_wcsicmp(setting.c_str(), L"russian") == 0) language = Language::Russian;
        if (_wcsicmp(setting.c_str(), L"spanish") == 0) language = Language::Spanish;
        LoadMessages(Language::American, L"SaveRetry.american.fxt");
        LoadMessages(Language::Russian, L"SaveRetry.russian.fxt");
        LoadMessages(Language::Spanish, L"SaveRetry.spanish.fxt");
    }
    if (!autosaveEnabled && !retryEnabled) {
        Log("Both gameplay features are disabled.");
        return;
    }
    // Plugin-SDK chains the Hoodlum frame call. HUD and game state
    // access stays on the game thread. A non-call patch cannot be chained safely.
    if (*reinterpret_cast<const unsigned char*>(0x53E981) != 0xE8 ||
        *reinterpret_cast<const unsigned char*>(0x53C6DB) != 0xE8) {
        Log("Game process or restart call site is unavailable. Gameplay disabled.");
        return;
    }
    plugin::Events::gameProcessEvent += Update;
    plugin::Events::restartGameEvent += ResetMission;
    Log("Autosave initialized.");
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) Initialize(module);
    return TRUE;
}
