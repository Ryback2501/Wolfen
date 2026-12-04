#ifndef WOLFEN_GAME_GAME_HPP
#define WOLFEN_GAME_GAME_HPP

#include "app/graphics_system.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"

#include <expected>
#include <functional>
#include <iosfwd>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>

namespace wolfen::game {

// The Wolfen game. It talks to people through the two streams it is given (normal output and
// errors) and draws through the graphics system. The start options are read before it starts, by
// the launcher.
class Game {
  public:
    // Played until the player quit.
    struct Ended {
        // The screen the window was on then, or nullopt when the system could not say.
        std::optional<engine::platform::Screen> screenAtQuit;
    };
    // The graphics API it was given could not start; nothing on stderr.
    struct ChosenGraphicsApiFailed {};
    // It could not start; "Wolfen could not start: ..." was printed.
    struct CouldNotStart {};
    // No graphics API could start on a CPU device; nothing on stderr.
    struct NoCpuGraphicsApi {};
    // How a run of the game ended.
    using Outcome = std::variant<Ended, ChosenGraphicsApiFailed, CouldNotStart, NoCpuGraphicsApi>;

    Game(std::ostream& out, std::ostream& err, engine::app::GraphicsSystem& graphicsSystem);

    // "Wolfen" and the version, for example "Wolfen v1.2.3".
    [[nodiscard]] static std::string name();

    // Runs the game with the given graphics API, or the best one for this computer when none is
    // given, with its window placed as given, until it ends; returns how it ended. The window is
    // closed by then.
    Outcome run(std::optional<engine::render::GraphicsApi> graphicsApi,
                const engine::platform::Window::Placement& placement);
    // Runs the game like run(), but drawing with the CPU: on the first graphics API, in the order
    // Vulkan, Direct3D 11, Direct3D 12 and among those this computer supports, that starts on a
    // CPU device. Each try has a window of its own. Ends with NoCpuGraphicsApi, no window left
    // open, when none does.
    Outcome runWithCpu(const engine::platform::Window::Placement& placement);

  private:
    // Starts a renderer for the window, or says why the renderer asked for cannot start.
    using RendererStart =
        std::function<std::expected<std::unique_ptr<engine::render::Renderer>, std::string>(
            engine::platform::Window&)>;

    // Prints the start line, then tries each way to start a renderer in turn, each in a window of
    // its own: a window whose renderer does not start closes before the next try, so no graphics
    // API ever reuses another's window. Plays with the first renderer that starts, until the game
    // ends. Ends with `noRendererOutcome` when none starts.
    Outcome runWith(const engine::platform::Window::Placement& placement,
                    std::span<const RendererStart> rendererStarts,
                    const Outcome& noRendererOutcome);
    // The main loop: handles the window's events and draws a frame, until the game should end.
    static void play(engine::platform::Window& window, engine::render::Renderer& renderer);

    std::ostream* out_;
    std::ostream* err_;
    engine::app::GraphicsSystem* graphicsSystem_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_GAME_HPP
