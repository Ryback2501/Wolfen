#ifndef WOLFEN_GAME_GAME_HPP
#define WOLFEN_GAME_GAME_HPP

#include "app/graphics_system.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"
#include "platform/window_mode.hpp"

#include <cstdint>
#include <expected>
#include <functional>
#include <iosfwd>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace wolfen::game {

// The Wolfen game. It talks to people through the two streams it is given (normal output and
// errors) and draws through the graphics system. The start options are read before it starts, by
// the launcher.
class Game {
  public:
    // How a run of the game ended.
    enum class Outcome : std::uint8_t {
        Ended,                   // played until the player closed it
        ChosenGraphicsApiFailed, // the graphics API it was given could not start; nothing on stderr
        CouldNotStart,           // it could not start; "Wolfen could not start: ..." was printed
        NoCpuGraphicsApi,        // no graphics API could start on a CPU device; nothing on stderr
    };

    Game(std::ostream& out, std::ostream& err, engine::app::GraphicsSystem& graphicsSystem);

    // "Wolfen" and the version, for example "Wolfen v1.2.3".
    [[nodiscard]] static std::string name();

    // Runs the game with the given graphics API, or the best one for this computer when none is
    // given, in a window or in fullscreen, on the given screen (with none: the primary one), until
    // it ends; returns how it ended. The window is closed by then.
    Outcome run(std::optional<engine::render::GraphicsApi> graphicsApi,
                engine::platform::WindowMode windowMode,
                const std::optional<engine::platform::Screen>& screen);
    // Runs the game in a window on the primary screen, with the best graphics API for this
    // computer.
    Outcome run();
    // Runs the game like run(), but drawing with the CPU: on the first graphics API, in the order
    // Vulkan, Direct3D 11, Direct3D 12 and among those this computer supports, that starts on a
    // CPU device. Each try has a window of its own. Ends with NoCpuGraphicsApi, no window left
    // open, when none does.
    Outcome runWithCpu(engine::platform::WindowMode windowMode,
                       const std::optional<engine::platform::Screen>& screen);

    // The screen the window was on when the player quit, or nullopt when the system could not say.
    // Only meaningful after a run that ended with Outcome::Ended.
    [[nodiscard]] const std::optional<engine::platform::Screen>& screenAtQuit() const;

  private:
    // Starts a renderer for the window, or says why the renderer asked for cannot start.
    using RendererStart =
        std::function<std::expected<std::unique_ptr<engine::render::Renderer>, std::string>(
            engine::platform::Window&)>;

    // Prints the start line, then tries each way to start a renderer in turn, each in a window of
    // its own: a window whose renderer does not start closes before the next try, so no graphics
    // API ever reuses another's window. Plays with the first renderer that starts, until the game
    // ends. Ends with `noRendererOutcome` when none starts.
    Outcome runWith(engine::platform::WindowMode windowMode,
                    const std::optional<engine::platform::Screen>& screen,
                    std::span<const RendererStart> rendererStarts, Outcome noRendererOutcome);
    // The main loop: handles the window's events and draws a frame, until the game should end.
    static void play(engine::platform::Window& window, engine::render::Renderer& renderer);

    std::ostream* out_;
    std::ostream* err_;
    engine::app::GraphicsSystem* graphicsSystem_;
    std::optional<engine::platform::Screen> screenAtQuit_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_GAME_HPP
