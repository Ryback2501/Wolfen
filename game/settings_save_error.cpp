#include "settings_save_error.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace wolfen::game {

std::string settingsSaveError(const std::filesystem::path& path,
                              const std::optional<std::string>& reason) {
    // The path's own characters (UTF-8), whatever the system's code page.
    const std::u8string pathText = path.u8string();
    std::string error =
        "could not save settings to " + std::string(pathText.begin(), pathText.end());
    if (reason) {
        error += ": " + *reason;
    }
    return error;
}

} // namespace wolfen::game
