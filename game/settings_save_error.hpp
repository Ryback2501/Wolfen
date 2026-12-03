#ifndef WOLFEN_GAME_SETTINGS_SAVE_ERROR_HPP
#define WOLFEN_GAME_SETTINGS_SAVE_ERROR_HPP

#include <filesystem>
#include <string>
#include <system_error>

namespace wolfen::game {

// Why the settings file at this path could not be saved: "could not save settings to <path>",
// followed by ": <the system's reason>" when the system gave one (reason is set).
std::string settingsSaveError(const std::filesystem::path& path, std::error_code reason);

} // namespace wolfen::game

#endif // WOLFEN_GAME_SETTINGS_SAVE_ERROR_HPP
