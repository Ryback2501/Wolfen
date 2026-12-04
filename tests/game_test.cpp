#include "core/colour.hpp"
#include "core/point.hpp"
#include "core/version.hpp"
#include "fake_graphics.hpp"
#include "game.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"
#include "platform/window_mode.hpp"
#include "render/graphics_api_name.hpp"
#include "render/renderer.hpp"
#include "runs.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <variant>
#include <vector>

using wolfen::engine::Colour;
using wolfen::engine::Point;
using wolfen::engine::Size;
using wolfen::engine::Version;
using wolfen::engine::platform::Screen;
using wolfen::engine::platform::Window;
using wolfen::engine::platform::WindowMode;
using wolfen::engine::render::GraphicsApi;
using wolfen::engine::render::GraphicsApiName;
using wolfen::engine::render::Renderer;
using wolfen::game::Game;
using wolfen::tests::FakeGraphicsSystem;
using wolfen::tests::GameRun;
using wolfen::tests::versionLine;

TEST_CASE("The start line is printed before the window opens", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.outputWhenWindowOpened == versionLine());
    REQUIRE(run.out() == versionLine());
}

TEST_CASE("The window opens 1280x720, resizable, titled with the version", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    const GameRun run{graphicsSystem};
    REQUIRE_FALSE(graphicsSystem.record.steps.empty());
    REQUIRE(graphicsSystem.record.steps.front() == "open window");
    const auto& windowRequest = graphicsSystem.record.windowRequest;
    REQUIRE(windowRequest.windowedSize == Size{.width = 1280, .height = 720});
    REQUIRE(windowRequest.isResizable);
    REQUIRE(windowRequest.title == "Wolfen " + std::string{Version::current().text()});
}

TEST_CASE("The title shows the version and the renderer in use", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererDisplayName = "Vulkan";
    const GameRun run{graphicsSystem};
    REQUIRE_FALSE(graphicsSystem.record.titles.empty());
    REQUIRE(graphicsSystem.record.titles.back() ==
            "Wolfen " + std::string{Version::current().text()} + " (Vulkan)");
}

TEST_CASE("Every frame fills the window with cornflower blue", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}, {}, {}, {Window::Event::CloseRequested}};
    const GameRun run{graphicsSystem};
    const Colour cornflowerBlue{.red = 0x64, .green = 0x95, .blue = 0xED, .alpha = 0xFF};
    REQUIRE(graphicsSystem.record.frameColours == std::vector<Colour>(3, cornflowerBlue));
}

TEST_CASE("The close button ends the game", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}, {Window::Event::CloseRequested}, {}};
    const GameRun run{graphicsSystem};
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
    REQUIRE(graphicsSystem.record.frameColours.size() == 1);
    REQUIRE(run.err().empty());
}

TEST_CASE("Esc ends the game", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}, {Window::Event::EscapePressed}, {}};
    const GameRun run{graphicsSystem};
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
    REQUIRE(graphicsSystem.record.frameColours.size() == 1);
}

TEST_CASE("A normal end carries the screen the window was on at quit, or none when the system "
          "cannot say",
          "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}};
    const GameRun run{graphicsSystem};
    REQUIRE(std::get<Game::Ended>(run.outcome()).screenAtQuit ==
            Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}});

    FakeGraphicsSystem graphicsSystemWithNoScreen;
    graphicsSystemWithNoScreen.screen = std::nullopt;
    const GameRun runWithNoScreen{graphicsSystemWithNoScreen};
    REQUIRE_FALSE(std::get<Game::Ended>(runWithNoScreen.outcome()).screenAtQuit);
}

TEST_CASE("Resizing the window gives the renderer the new size in pixels", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.pixelSize = Size{.width = 1280, .height = 720};
    graphicsSystem.sizeAfterResize = Size{.width = 1600, .height = 900};
    graphicsSystem.events = {{}, {Window::Event::Resized}, {}};
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.resizedPixelSizes ==
            std::vector<Size>{Size{.width = 1600, .height = 900}});
}

TEST_CASE("When the game ends, the renderer closes before the window", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.steps == std::vector<std::string>{"open window", "start renderer",
                                                                    "close renderer",
                                                                    "close window"});
}

TEST_CASE("A window that cannot open: message on stderr, the game could not start",
          "[game][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.windowFailure = "no display available";
    const GameRun run{graphicsSystem};
    REQUIRE(std::holds_alternative<Game::CouldNotStart>(run.outcome()));
    REQUIRE(run.err() == "Wolfen could not start: no display available\n");
    REQUIRE(graphicsSystem.record.steps == std::vector<std::string>{"open window"});
}

TEST_CASE("A renderer that cannot start: message on stderr, the game could not start, window "
          "closed",
          "[game][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererFailure = Renderer::StartFailure{}; // bgfx only said it did not start
    const GameRun run{graphicsSystem};
    REQUIRE(std::holds_alternative<Game::CouldNotStart>(run.outcome()));
    REQUIRE(run.err() == "Wolfen could not start: no graphics API could start\n");
    REQUIRE(graphicsSystem.record.steps ==
            std::vector<std::string>{"open window", "start renderer", "close window"});
    REQUIRE(graphicsSystem.record.frameColours.empty());
}

TEST_CASE("Graphics API display names", "[graphics-api]") {
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::Vulkan, "Vulkan") == "Vulkan");
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::OpenGL, "OpenGL 2.1") == "OpenGL");
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::Metal, "Metal") == "Metal");
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::Direct3D11, "Direct3D 11") == "Direct3D 11");
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::Direct3D12, "Direct3D 12") == "Direct3D 12");
}

TEST_CASE("Any other graphics API shows the rendering library's own name", "[graphics-api]") {
    REQUIRE(GraphicsApiName::displayName(GraphicsApi::Other, "Noop") == "Noop");
}

TEST_CASE("A hidden window is not drawn; the game sleeps until it is shown again", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}, {Window::Event::Hidden}, {}, {}, {Window::Event::Shown}, {}, {}};
    const GameRun run{graphicsSystem};
    // Drawn after the 1st batch; not after Hidden (2nd) nor the batches waited for while hidden
    // (3rd, 4th); again after Shown (5th), the 6th and the 7th. The 8th poll finds none left and
    // closes.
    REQUIRE(graphicsSystem.record.frameColours.size() == 4);
    // The batches after Hidden (3rd, 4th, 5th) are waited for, not polled.
    REQUIRE(graphicsSystem.record.waitCount == 3);
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
}

TEST_CASE("A hidden window can still be closed", "[game]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{Window::Event::Hidden}, {Window::Event::CloseRequested}};
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.frameColours.empty());
    REQUIRE(graphicsSystem.record.waitCount == 1);
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
}

TEST_CASE("The game starts on the graphics API it is given, after the start line",
          "[game][graphics-api]") {
    for (const auto graphicsApi : {GraphicsApi::Vulkan, GraphicsApi::OpenGL}) {
        FakeGraphicsSystem graphicsSystem;
        const GameRun run{graphicsSystem, graphicsApi};
        REQUIRE(graphicsSystem.record.outputWhenWindowOpened == versionLine());
        REQUIRE(graphicsSystem.record.requestedGraphicsApi == graphicsApi);
        REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
    }
}

TEST_CASE("Given no graphics API, the game lets the engine choose", "[game][graphics-api]") {
    FakeGraphicsSystem graphicsSystem;
    const GameRun run{graphicsSystem, std::nullopt};
    REQUIRE(graphicsSystem.record.steps.size() >= 2);
    REQUIRE(graphicsSystem.record.steps.at(1) == "start renderer");
    REQUIRE_FALSE(graphicsSystem.record.requestedGraphicsApi.has_value());
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
}

TEST_CASE("A given graphics API that fails to start: reported, nothing printed, window closed",
          "[game][graphics-api][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererFailure =
        Renderer::StartFailure{.reason = "the window has no handle a graphics API can draw into"};
    const GameRun run{graphicsSystem, GraphicsApi::Vulkan};
    REQUIRE(std::holds_alternative<Game::ChosenGraphicsApiFailed>(run.outcome()));
    REQUIRE(run.out() == versionLine()); // the start line comes before the failure
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.steps ==
            std::vector<std::string>{"open window", "start renderer", "close window"});
}

TEST_CASE("Given no window mode, the game opens a window, not fullscreen", "[game][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Windowed);
}

TEST_CASE("Asked for fullscreen, the game opens its window fullscreen, 1280x720 for later",
          "[game][fullscreen]") {
    for (const auto graphicsApi :
         {std::optional<GraphicsApi>{}, std::optional<GraphicsApi>{GraphicsApi::OpenGL}}) {
        FakeGraphicsSystem graphicsSystem;
        const GameRun run{graphicsSystem, graphicsApi, WindowMode::Fullscreen};
        const auto& windowRequest = graphicsSystem.record.windowRequest;
        REQUIRE(windowRequest.placement.windowMode == WindowMode::Fullscreen);
        // The size the window gets when it first leaves fullscreen.
        REQUIRE(windowRequest.windowedSize == Size{.width = 1280, .height = 720});
        REQUIRE(graphicsSystem.record.requestedGraphicsApi == graphicsApi);
        REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
    }
}

TEST_CASE("Each F11 press switches fullscreen once, and the game keeps drawing",
          "[game][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {
        {Window::Event::FullscreenKeyPressed}, {}, {Window::Event::FullscreenKeyPressed}, {}};
    const GameRun run{graphicsSystem};
    REQUIRE(graphicsSystem.record.fullscreenSwitchCount == 2);
    REQUIRE(graphicsSystem.record.frameColours.size() == 4);
    REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
}

TEST_CASE("Switching fullscreen keeps the title with the renderer's name", "[game][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererDisplayName = "OpenGL";
    graphicsSystem.events = {{Window::Event::FullscreenKeyPressed}, {}};
    const GameRun run{graphicsSystem, GraphicsApi::OpenGL, WindowMode::Fullscreen};
    REQUIRE(graphicsSystem.record.fullscreenSwitchCount == 1);
    REQUIRE(
        graphicsSystem.record.titles ==
        std::vector<std::string>{"Wolfen " + std::string{Version::current().text()} + " (OpenGL)"});
}

TEST_CASE("In fullscreen, Esc and the close button still end the game", "[game][fullscreen]") {
    for (const auto quitEvent : {Window::Event::EscapePressed, Window::Event::CloseRequested}) {
        FakeGraphicsSystem graphicsSystem;
        graphicsSystem.events = {{}, {quitEvent}, {}};
        const GameRun run{graphicsSystem, std::nullopt, WindowMode::Fullscreen};
        REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Fullscreen);
        REQUIRE(graphicsSystem.record.frameColours.size() == 1);
        REQUIRE(std::holds_alternative<Game::Ended>(run.outcome()));
    }
}
