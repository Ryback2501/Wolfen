#ifndef WOLFEN_GAME_SETTINGS_FILE_HPP
#define WOLFEN_GAME_SETTINGS_FILE_HPP

#include "platform/screen.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace wolfen::game {

// The game's settings file, settings.ini in the game's folder: a plain text file of `key=value`
// lines. For now it holds one setting: the screen the game was on when it last quit.
class SettingsFile {
  public:
    // gameFolder: the folder that holds the game's executable, or the system's reason when it
    // cannot say where it is. Then screen() gives no saved screen, and save() always fails.
    explicit SettingsFile(const std::expected<std::filesystem::path, std::string>& gameFolder);

    // The saved screen. For each key, the first line that starts with it counts, and its value is
    // everything after the first '=', without spaces or a CR at the ends.
    // - The name comes from "screen=". There is no saved screen (nullopt) when there is no name:
    //   no such file, no such line, an empty name, a file that cannot be read, or a game's folder
    //   that is unknown.
    // - The position comes from "screen_position=<x>,<y>": two whole numbers, with optional spaces
    //   around each. It is unknown (nullopt) when the line is missing, empty or anything else.
    [[nodiscard]] std::optional<engine::platform::Screen> screen() const;
    // Writes the file again with the given screen (for no screen, both lines with no value),
    // through settings.ini.tmp next to it, which then
    // replaces it in one step: if the game is killed or crashes while saving, settings.ini is
    // either the old file or the new one. Or says why it could not: "could not save settings to
    // <the file's full path>: <the system's reason>", or "could not save settings: the game's
    // folder is unknown (<the system's reason>)". Each leaves out the reason when the system gave
    // none.
    [[nodiscard]] std::expected<void, std::string>
    save(const std::optional<engine::platform::Screen>& screen) const;

  private:
    // The file's full path, or the system's reason why the game's folder is unknown.
    std::expected<std::filesystem::path, std::string> path_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_SETTINGS_FILE_HPP
