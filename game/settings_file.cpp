#include "settings_file.hpp"

#include "core/point.hpp"
#include "settings_save_error.hpp"

#include <cerrno>
#include <charconv>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace wolfen::game {

using engine::Point;
using engine::platform::Screen;

namespace {

// The file's name, in the game's folder.
constexpr std::string_view fileName = "settings.ini";
// What a save writes first, next to it: the file's name with this ending.
constexpr std::string_view temporaryFileEnding = ".tmp";

// The starts of the lines that hold the screen's name and its position.
constexpr std::string_view screenNameKey = "screen=";
constexpr std::string_view screenPositionKey = "screen_position=";

// The text without spaces or CRs at either end.
std::string_view withoutSpacesAtTheEnds(std::string_view text) {
    constexpr std::string_view trimmedCharacters = " \r";
    const std::size_t first = text.find_first_not_of(trimmedCharacters);
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(trimmedCharacters);
    return text.substr(first, last - first + 1);
}

// A whole number with optional spaces around it: an optional '-', then digits. nullopt for
// anything else, or for a number too large for an int.
std::optional<int> wholeNumber(std::string_view text) {
    text = withoutSpacesAtTheEnds(text);
    const std::string numberText{text}; // from_chars reads characters between two plain pointers
    const char* begin = numberText.c_str();
    const char* end = std::next(begin, static_cast<std::ptrdiff_t>(numberText.size()));
    int number = 0;
    const auto [parsedEnd, errorCode] = std::from_chars(begin, end, number);
    if (errorCode != std::errc{} || parsedEnd != end) {
        return std::nullopt;
    }
    return number;
}

// The position written as "<x>,<y>", or nullopt when it is anything else.
std::optional<Point> positionFrom(std::string_view text) {
    const std::size_t commaIndex = text.find(',');
    if (commaIndex == std::string_view::npos) {
        return std::nullopt;
    }
    const std::optional<int> x = wholeNumber(text.substr(0, commaIndex));
    const std::optional<int> y = wholeNumber(text.substr(commaIndex + 1));
    if (!x || !y) {
        return std::nullopt;
    }
    return Point{.x = *x, .y = *y};
}

// What follows the key at the start of the line, without spaces or a CR at the ends.
std::string_view valueAfter(std::string_view key, std::string_view line) {
    return withoutSpacesAtTheEnds(line.substr(key.size()));
}

// Why the settings cannot be saved when the game's folder is unknown, with the system's reason in
// parentheses when it gave one.
std::string unknownFolderError(const std::string& reason) {
    std::string error = "could not save settings: the game's folder is unknown";
    if (!reason.empty()) {
        error += " (" + reason + ")";
    }
    return error;
}

// The system's reason for the file operation that just failed; empty (no error) when it gave none.
// The standard does not promise that file streams set errno, but the standard libraries of GCC,
// Apple and Visual Studio leave the failed system call's errno there.
std::error_code systemReason() {
    return {errno, std::generic_category()};
}

// Writes the screen's two lines to the file at this path, in place of what was there (both with no
// value for no screen), or gives the system's reason when it could not (empty when the system gave
// none).
std::expected<void, std::error_code> writeScreen(const std::filesystem::path& path,
                                                 const std::optional<Screen>& screen) {
    errno = 0;
    std::ofstream file{path};
    if (!file.is_open()) {
        return std::unexpected{systemReason()};
    }
    file << screenNameKey << (screen ? screen->name : "") << '\n' << screenPositionKey;
    if (screen && screen->position) {
        file << screen->position->x << ',' << screen->position->y;
    }
    file << '\n';
    errno = 0;
    file.close(); // the lines reach the file here, so a failed write shows here too
    if (file.fail()) {
        return std::unexpected{systemReason()};
    }
    return {};
}

// The settings file's full path in the game's folder, or the reason the folder is unknown.
std::expected<std::filesystem::path, std::string>
settingsFilePath(const std::expected<std::filesystem::path, std::string>& gameFolder) {
    if (!gameFolder) {
        return std::unexpected{gameFolder.error()};
    }
    return *gameFolder / fileName;
}

} // namespace

SettingsFile::SettingsFile(const std::expected<std::filesystem::path, std::string>& gameFolder)
    : path_{settingsFilePath(gameFolder)} {}

std::optional<Screen> SettingsFile::screen() const {
    if (!path_) {
        return std::nullopt;
    }
    // A file that is missing or cannot be read gives no lines. For each key, the first line counts.
    std::ifstream file{*path_};
    Screen screen;
    bool hasNameLine = false;
    bool hasPositionLine = false;
    std::string line;
    while (std::getline(file, line)) {
        if (!hasNameLine && line.starts_with(screenNameKey)) {
            screen.name = valueAfter(screenNameKey, line);
            hasNameLine = true;
        } else if (!hasPositionLine && line.starts_with(screenPositionKey)) {
            screen.position = positionFrom(valueAfter(screenPositionKey, line));
            hasPositionLine = true;
        }
    }
    // In the file, an empty "screen=" is how no screen is written.
    if (screen.name.empty()) {
        return std::nullopt;
    }
    return screen;
}

std::expected<void, std::string> SettingsFile::save(const std::optional<Screen>& screen) const {
    if (!path_) {
        return std::unexpected{unknownFolderError(path_.error())};
    }
    // Written next to it first, then swapped in at once, so settings.ini is never left empty or
    // half-written when the game is killed or crashes while saving. A power cut right after can
    // still empty it: the swap may reach the disk before the new file's contents (#80).
    std::filesystem::path temporaryPath = *path_;
    temporaryPath += temporaryFileEnding;
    const std::expected<void, std::error_code> written = writeScreen(temporaryPath, screen);
    if (!written) {
        return std::unexpected{settingsSaveError(*path_, written.error())};
    }
    std::error_code swapReason;
    std::filesystem::rename(temporaryPath, *path_, swapReason); // replaces settings.ini
    if (swapReason) {
        return std::unexpected{settingsSaveError(*path_, swapReason)};
    }
    return {};
}

} // namespace wolfen::game
