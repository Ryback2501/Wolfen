#include "game.hpp"

#include "app/graphics_system.hpp"
#include "console.hpp"
#include "core/colour.hpp"
#include "core/size.hpp"
#include "core/startup_error.hpp"
#include "core/version.hpp"
#include "platform/window.hpp"
#include "render/graphics_api.hpp"
#include "render/renderer.hpp"

#include <algorithm>
#include <array>
#include <expected>
#include <iterator>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wolfen::game {

using engine::Colour;
using engine::Size;
using engine::StartupError;
using engine::Version;
using engine::app::GraphicsSystem;
using engine::platform::Window;
using engine::render::GraphicsApi;
using engine::render::Renderer;

namespace {

constexpr Size windowSize{.width = 1280, .height = 720};
constexpr Colour backgroundColour{.red = 0x64, .green = 0x95, .blue = 0xED, .alpha = 0xFF};

// The graphics APIs that can draw with the CPU, in the order runWithCpu() tries them.
constexpr std::array cpuGraphicsApis{GraphicsApi::Vulkan, GraphicsApi::Direct3D11,
                                     GraphicsApi::Direct3D12};

// Says that the game could not start with the best graphics API for this computer, and why when
// the engine knows it.
void printNoGraphicsApiStarted(std::ostream& errorOutput, const Renderer::StartFailure& failure) {
    errorOutput << "Wolfen could not start: ";
    if (failure.reason) {
        errorOutput << *failure.reason << ".\n";
    } else {
        errorOutput << "no graphics API could start\n";
    }
}

// Whether the event ends the game: the window's close button, or Esc.
bool isQuit(Window::Event event) {
    return event == Window::Event::CloseRequested || event == Window::Event::EscapePressed;
}

// The game's main loop: it handles the window's events and draws a frame each time round, until
// the player quits.
class MainLoop {
  public:
    // window and renderer: what the game plays in and draws with; both outlive the loop.
    MainLoop(Window& window, Renderer& renderer) : window_{&window}, renderer_{&renderer} {}

    // Runs until the player quits. The events that came before the quit are still handled.
    void run() {
        while (true) {
            const std::vector<Window::Event> events = takeEvents();
            const auto quitEvent = std::ranges::find_if(events, isQuit);
            std::ranges::for_each(events.begin(), quitEvent,
                                  [this](Window::Event event) { handle(event); });
            if (quitEvent != events.end()) {
                return;
            }
            if (isVisible_) {
                renderer_->drawFrame(backgroundColour);
            }
        }
    }

  private:
    // Takes the window's next events. A hidden window is not drawn, so for one the game sleeps
    // until something happens instead of spinning.
    std::vector<Window::Event> takeEvents() {
        return isVisible_ ? window_->pollEvents() : window_->waitEvents();
    }

    // Does what an event other than a quit asks for.
    void handle(Window::Event event) {
        switch (event) {
        case Window::Event::CloseRequested:
        case Window::Event::EscapePressed:
            break; // run() ends the loop before these
        case Window::Event::Resized:
            renderer_->resize(window_->pixelSize());
            break;
        case Window::Event::Hidden:
            isVisible_ = false;
            break;
        case Window::Event::Shown:
            isVisible_ = true;
            break;
        case Window::Event::FullscreenKeyPressed:
            window_->switchFullscreen();
            break;
        }
    }

    Window* window_;
    Renderer* renderer_;
    bool isVisible_{true};
};

} // namespace

Game::Game(Console console, GraphicsSystem& graphicsSystem)
    : console_{console}, graphicsSystem_{&graphicsSystem} {}

std::string Game::name() {
    return "Wolfen " + std::string{Version::current().text()};
}

Game::Outcome Game::run(std::optional<GraphicsApi> graphicsApi,
                        const Window::Placement& placement) {
    const std::array<RendererStart, 1> rendererStarts{[this, graphicsApi](Window& window) {
        return graphicsSystem_->startRenderer(window, graphicsApi);
    }};
    std::expected<Outcome, std::vector<Renderer::StartFailure>> outcomeOrFailures =
        runWith(placement, rendererStarts);
    if (outcomeOrFailures) {
        return *std::move(outcomeOrFailures);
    }
    const Renderer::StartFailure& failure = outcomeOrFailures.error().front(); // the only try
    if (graphicsApi) {
        return ChosenGraphicsApiFailed{.reason = failure.reason};
    }
    // The best graphics API for this computer failed: the game cannot start.
    printNoGraphicsApiStarted(console_.errorOutput.get(), failure);
    return CouldNotStart{};
}

Game::Outcome Game::runWithCpu(const Window::Placement& placement) {
    const std::vector<GraphicsApi> availableGraphicsApis = graphicsSystem_->availableGraphicsApis();
    std::vector<GraphicsApi> triedGraphicsApis;
    std::vector<RendererStart> rendererStarts;
    for (const GraphicsApi graphicsApi : cpuGraphicsApis) {
        if (!std::ranges::contains(availableGraphicsApis, graphicsApi)) {
            continue;
        }
        // When this one has no CPU device, the next one is tried.
        triedGraphicsApis.push_back(graphicsApi);
        rendererStarts.emplace_back([this, graphicsApi](Window& window) {
            return graphicsSystem_->startCpuRenderer(window, graphicsApi);
        });
    }
    std::expected<Outcome, std::vector<Renderer::StartFailure>> outcomeOrFailures =
        runWith(placement, rendererStarts);
    if (outcomeOrFailures) {
        return *std::move(outcomeOrFailures);
    }
    // runWith gives one failure for each graphics API tried, in the same order.
    NoCpuGraphicsApi noCpuGraphicsApi;
    std::ranges::transform(
        triedGraphicsApis, outcomeOrFailures.error(), std::back_inserter(noCpuGraphicsApi.failures),
        [](GraphicsApi graphicsApi, const Renderer::StartFailure& failure) {
            return CpuStartFailure{.graphicsApi = graphicsApi, .reason = failure.reason};
        });
    return noCpuGraphicsApi;
}

std::expected<Game::Outcome, std::vector<Renderer::StartFailure>>
Game::runWith(const Window::Placement& placement, std::span<const RendererStart> rendererStarts) {
    const std::string title = name();
    // Flushed, so it shows before the window opens.
    console_.output.get() << title << '\n' << std::flush;
    std::vector<Renderer::StartFailure> failures;
    try {
        for (const RendererStart& rendererStart : rendererStarts) {
            // Declared in this order so the renderer is destroyed before the window it draws into.
            const auto window = graphicsSystem_->openWindow({.title = title,
                                                             .windowedSize = windowSize,
                                                             .isResizable = true,
                                                             .placement = placement});
            auto startedRenderer = rendererStart(*window);
            if (!startedRenderer) {
                failures.push_back(std::move(startedRenderer).error());
                continue; // its window closes here, before the next try opens a new one
            }
            const std::unique_ptr<Renderer> renderer = std::move(*startedRenderer);
            const std::string_view softwareSuffix = renderer->drawsWithCpu() ? ", software" : "";
            window->setTitle(title + " (" + std::string{renderer->displayName()} +
                             std::string{softwareSuffix} + ")");
            MainLoop{*window, *renderer}.run();
            return Ended{.screenAtQuit = window->screen()}; // while the window is still open
        }
    } catch (const StartupError& error) {
        console_.errorOutput.get() << "Wolfen could not start: " << error.what() << '\n';
        return CouldNotStart{};
    }
    return std::unexpected{std::move(failures)};
}

} // namespace wolfen::game
