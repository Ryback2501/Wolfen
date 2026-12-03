#ifndef WOLFEN_ENGINE_PLATFORM_GAME_FOLDER_HPP
#define WOLFEN_ENGINE_PLATFORM_GAME_FOLDER_HPP

#include <expected>
#include <filesystem>
#include <string>

namespace wolfen::engine::platform {

// The folder that holds the game's executable, asked of the system when the object is built.
// Every file the game writes lives there, never in the working directory or a per-user folder, so
// the game stays portable.
class GameFolder {
  public:
    GameFolder();

    // The folder's full path, or the system's reason when it cannot say where it is.
    [[nodiscard]] const std::expected<std::filesystem::path, std::string>& path() const;

  private:
    std::expected<std::filesystem::path, std::string> path_;
};

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_GAME_FOLDER_HPP
