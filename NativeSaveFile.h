#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <Windows.h>

namespace save_retry {

enum class SaveFileKind { Autosave, NewAutosave };

inline bool IsValidPcSave(const char* path) {
    // Hoodlum PC saves have a four-byte little-endian sum of the preceding bytes.
    constexpr std::size_t saveSize = 202752;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() != static_cast<std::streamoff>(saveSize)) return false;
    file.seekg(0);
    std::vector<unsigned char> bytes(saveSize);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), bytes.size()) ||
        std::memcmp(bytes.data(), "BLOCK", 5) != 0) return false;
    std::uint32_t checksum = 0;
    for (std::size_t index = 0; index < saveSize - sizeof(checksum); ++index) checksum += bytes[index];
    std::uint32_t stored{};
    std::memcpy(&stored, bytes.data() + saveSize - sizeof(stored), sizeof(stored));
    return checksum == stored;
}

template<class Serialize>
bool WriteNativeSaveFile(const std::string& finalPath, SaveFileKind kind, Serialize serialize) {
    const std::string_view numberedSavePath = finalPath;
    const auto separator = numberedSavePath.find_last_of("\\/");
    const auto filename = separator == std::string_view::npos ?
        numberedSavePath : numberedSavePath.substr(separator + 1);
    if (filename.size() != 10 || !filename.starts_with("GTASAsf") ||
        filename[7] < '1' || filename[7] > '8' || filename.substr(8) != ".b") return false;

    const std::string directory = separator == std::string_view::npos ?
        "." : std::string(numberedSavePath.substr(0, separator + 1));
    std::array<char, MAX_PATH> temporary{};
    if (!GetTempFileNameA(directory.c_str(), "SRT", 0, temporary.data())) return false;
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (kind == SaveFileKind::Autosave ? MOVEFILE_REPLACE_EXISTING : 0);
    if (serialize(temporary.data()) && IsValidPcSave(temporary.data()) &&
        MoveFileExA(temporary.data(), finalPath.c_str(), flags)) return true;
    DeleteFileA(temporary.data());
    return false;
}

}
