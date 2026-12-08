#ifndef WOLFEN_GAME_COMMAND_LINE_HPP
#define WOLFEN_GAME_COMMAND_LINE_HPP

#include "platform/window_mode.hpp"
#include "render/graphics_api.hpp"

#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace wolfen::game {

// Reads the game's start options, for the graphics APIs available on this computer.
class CommandLine {
  public:
    // The options to play with.
    struct PlayOptions {
        // The graphics API asked for with --graphics-api, if any; never with --software.
        std::optional<engine::render::GraphicsApi> graphicsApi;
        // Fullscreen when --fullscreen was given, Windowed otherwise.
        engine::platform::WindowMode windowMode{engine::platform::WindowMode::Windowed};
        // Whether --software was given, so the game draws with the CPU on a graphics API it picks
        // itself.
        bool isSoftwareAsked{false};
    };
    // Show the usage (--help).
    struct ShowHelp {};
    // Show the version (--version).
    struct ShowVersion {};
    // What the start options ask the game to do.
    using StartRequest = std::variant<PlayOptions, ShowHelp, ShowVersion>;

    // availableGraphicsApis: the graphics APIs this computer supports.
    explicit CommandLine(std::span<const engine::render::GraphicsApi> availableGraphicsApis);

    // Reads what the player typed after the program's name: what the game should do, or the
    // message for the first wrong option, reading left to right. The help option, then the
    // version option, win over everything else wherever they are.
    [[nodiscard]] std::expected<StartRequest, std::string>
    read(std::span<const std::string_view> words) const;
    // The usage text, listing the graphics APIs available on this computer.
    [[nodiscard]] std::string usage() const;

    // The one line shown after an option error, pointing to --help.
    [[nodiscard]] static std::string hint();
    // The name of a graphics API as written in --graphics-api, for example "vulkan".
    [[nodiscard]] static std::string_view graphicsApiName(engine::render::GraphicsApi graphicsApi);

  private:
    std::vector<engine::render::GraphicsApi> availableGraphicsApis_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_COMMAND_LINE_HPP
