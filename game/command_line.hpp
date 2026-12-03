#ifndef WOLFEN_GAME_COMMAND_LINE_HPP
#define WOLFEN_GAME_COMMAND_LINE_HPP

#include "platform/window_mode.hpp"
#include "render/graphics_api.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace wolfen::game {

// The game's start options, read once from the command line.
class CommandLine {
  public:
    // What the game should do with these options.
    enum class Action : std::uint8_t { Run, Help, Version, Error };

    // words: what the player typed after the program's name. availableGraphicsApis: the graphics
    // APIs this computer supports.
    CommandLine(std::span<const std::string_view> words,
                std::span<const engine::render::GraphicsApi> availableGraphicsApis);

    [[nodiscard]] Action action() const;
    // For Run: the graphics API asked for with --graphics-api, if any; never with --software.
    [[nodiscard]] std::optional<engine::render::GraphicsApi> graphicsApi() const;
    // For Run: Fullscreen when --fullscreen was given, Windowed otherwise.
    [[nodiscard]] engine::platform::WindowMode windowMode() const;
    // For Run: whether --software was given, so the game draws with the CPU on a graphics API it
    // picks itself.
    [[nodiscard]] bool isSoftwareAsked() const;
    // For Error: the message to show, without the usage.
    [[nodiscard]] const std::string& errorMessage() const;

    // The usage text, listing the graphics APIs available on this computer.
    [[nodiscard]] static std::string
    usage(std::span<const engine::render::GraphicsApi> availableGraphicsApis);
    // The one line shown after an option error, pointing to --help.
    [[nodiscard]] static std::string hint();
    // The name of a graphics API as written in --graphics-api, for example "vulkan".
    [[nodiscard]] static std::string_view graphicsApiName(engine::render::GraphicsApi graphicsApi);

  private:
    // Reads the value of --graphics-api: the graphics API it names, if Wolfen knows it and this
    // computer supports it; otherwise records the error.
    void readGraphicsApi(std::string_view name,
                         std::span<const engine::render::GraphicsApi> availableGraphicsApis);
    // Records the error to report, unless an earlier one is already recorded.
    void fail(std::string message);

    Action action_{Action::Run};
    std::optional<engine::render::GraphicsApi> graphicsApi_;
    engine::platform::WindowMode windowMode_{engine::platform::WindowMode::Windowed};
    bool isSoftwareAsked_{false};
    std::string errorMessage_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_COMMAND_LINE_HPP
