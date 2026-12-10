#include "catch_names.hpp"
#include "core/point.hpp"
#include "fake_graphics.hpp"
#include "path_text.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"
#include "platform/window_mode.hpp"
#include "render/graphics_api.hpp"
#include "render/renderer.hpp"
#include "runs.hpp"
#include "temp_folder.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using wolfen::engine::Point;
using wolfen::engine::platform::Screen;
using wolfen::engine::platform::Window;
using wolfen::engine::platform::WindowMode;
using wolfen::engine::render::GraphicsApi;
using wolfen::engine::render::Renderer;
using wolfen::tests::FakeGraphicsSystem;
using wolfen::tests::LauncherRun;
using wolfen::tests::pathText;
using wolfen::tests::TempFolder;
using wolfen::tests::versionLine;

namespace {

// An error that is not a standard exception, so it has no text.
struct NotAStandardError {};

// The usage text approved for #3, as changed by #4 (the --fullscreen line, and no keys), #8 (the
// --software line) and #41 (the --graphics-api line), with the given list of available graphics
// APIs.
std::string usage(std::string_view availableNames) {
    return "Usage: wolfen [options]\n"
           "\n"
           "Options:\n"
           "  --graphics-api <name>  Draw with this graphics API. Available on this computer: " +
           std::string{availableNames} +
           "\n"
           "  --fullscreen           Start in borderless fullscreen.\n"
           "  --software             Draw with the CPU instead of the graphics card.\n"
           "  --help                 Show this help and exit.\n"
           "  --version              Show the version and exit.\n";
}

const std::string usageHere = usage("vulkan, opengl"); // the fake's default available graphics APIs

// The one line shown after an option error, instead of the usage.
const std::string hintLine = "Run 'wolfen --help' to see the available options.\n";

// An option error: the message on stderr, then the hint line; nothing on stdout, no window, exit 1.
void requireOptionError(FakeGraphicsSystem& graphicsSystem,
                        const std::vector<std::string_view>& words, const std::string& message) {
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(run.err() == message + "\n" + hintLine);
    REQUIRE(run.out().empty());
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(run.exitCode() == 1);
}

// A start in fullscreen with the given graphics API choice: the start line, no error, exit 0.
void requireFullscreenStart(std::initializer_list<std::string_view> words,
                            std::optional<GraphicsApi> graphicsApi) {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Fullscreen);
    REQUIRE(graphicsSystem.record.requestedGraphicsApi == graphicsApi);
    REQUIRE(run.exitCode() == 0);
}

// A screen, and the text of the settings file that saves it. The text is a view of a string
// literal: building it cannot throw once the screen is built.
struct SavedScreen {
    Screen screen;
    std::string_view settingsText;
};

// A start with the given settings file (nullopt: none) that has no usable screen, on a computer
// whose window ends on the given screen: the window is asked for no screen (the primary one), and
// a normal quit saves the screen it was on.
void requirePrimaryScreenThenSaved(const std::optional<std::string>& settingsText,
                                   const SavedScreen& screenAtQuit) {
    const TempFolder folder;
    if (settingsText) {
        folder.write("settings.ini", *settingsText);
    }
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = screenAtQuit.screen;
    const LauncherRun run{graphicsSystem, folder.path(), {"--fullscreen"}};
    REQUIRE_FALSE(graphicsSystem.record.windowRequest.placement.screen);
    REQUIRE(folder.text("settings.ini") == screenAtQuit.settingsText);
    REQUIRE(run.err().empty());
    REQUIRE(run.exitCode() == 0);
}

// A start with the given options in a window on the given screen that ends with the given quit
// event: that screen is saved in the game's folder, with no warning, exit 0.
void requireScreenSavedOnQuit(Window::Event quitEvent,
                              std::initializer_list<std::string_view> words,
                              const SavedScreen& screenAtQuit) {
    const TempFolder folder;
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = screenAtQuit.screen;
    graphicsSystem.events = {{}, {quitEvent}};
    const LauncherRun run{graphicsSystem, folder.path(), words};
    REQUIRE(folder.text("settings.ini") == screenAtQuit.settingsText);
    REQUIRE(run.err().empty());
    REQUIRE(run.exitCode() == 0);
}

// A start with the given options and the given saved screen: the window is asked for that screen,
// by its name and its position.
void requireOpensOnSavedScreen(std::initializer_list<std::string_view> words,
                               const SavedScreen& savedScreen) {
    const TempFolder folder;
    folder.write("settings.ini", savedScreen.settingsText);
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, folder.path(), words};
    REQUIRE(graphicsSystem.record.windowRequest.placement.screen == savedScreen.screen);
    REQUIRE(run.exitCode() == 0);
}

// The window title with the given renderer text: "Wolfen vX.Y.Z (<renderer>)".
std::string titleWith(std::string_view rendererDisplayName) {
    std::string title = versionLine();
    title.pop_back(); // the line's newline
    return title + " (" + std::string{rendererDisplayName} + ")";
}

// The number of times the steps hold the given one.
std::ptrdiff_t countOf(const std::vector<std::string>& steps, std::string_view step) {
    return std::ranges::count(steps, step);
}

// A start with the given options on a computer where only the given graphics API can draw with the
// CPU, and it is the first one tried: the game draws with the CPU on it, never starts a renderer on
// the graphics card, shows the given renderer text in the title, and exits with 0.
void requireSoftwareStart(std::initializer_list<std::string_view> words, GraphicsApi cpuGraphicsApi,
                          std::string_view rendererText) {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.cpuGraphicsApis = {cpuGraphicsApi};
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.triedCpuGraphicsApis == std::vector<GraphicsApi>{cpuGraphicsApi});
    REQUIRE(countOf(graphicsSystem.record.steps, "start renderer") == 0);
    REQUIRE(graphicsSystem.record.titles == std::vector<std::string>{titleWith(rendererText)});
    REQUIRE(run.exitCode() == 0);
}

// A start with --software where no graphics API can draw with the CPU: the given message, no window
// left open, exit 1.
void requireNoCpuGraphicsApi(FakeGraphicsSystem& graphicsSystem, std::string_view message) {
    const LauncherRun run{graphicsSystem, {"--software"}};
    REQUIRE(run.err() == message);
    REQUIRE(countOf(graphicsSystem.record.steps, "open window") ==
            countOf(graphicsSystem.record.steps, "close window"));
    REQUIRE(countOf(graphicsSystem.record.steps, "start renderer") == 0);
    REQUIRE(run.exitCode() == 1);
}

} // namespace

TEST_CASE("The --help option prints the usage, opens no window and exits with 0",
          "[options][help]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--help"}};
    REQUIRE(run.out() == usageHere); // the usage only: no start line
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The --help option wins over a wrong option and over --version", "[options][help]") {
    const std::vector<std::string_view> words =
        GENERATE(std::vector<std::string_view>{"--bogus", "--help"},
                 std::vector<std::string_view>{"--version", "--help"},
                 std::vector<std::string_view>{"--graphics-api", "--help"});
    CAPTURE(words);
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(run.out() == usageHere);
    REQUIRE(run.err().empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The usage lists only the graphics APIs available on this computer, in a fixed order",
          "[options][help]") {
    const auto [availableGraphicsApis, availableNames] =
        GENERATE(table<std::vector<GraphicsApi>, std::string_view>(
            {{{GraphicsApi::OpenGL, GraphicsApi::Vulkan, GraphicsApi::Direct3D12},
              "vulkan, opengl, d3d12"},
             {{GraphicsApi::Metal}, "metal"},
             {std::vector<GraphicsApi>{}, "(none)"}}));
    CAPTURE(availableGraphicsApis, availableNames);
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.availableGraphicsApisOnThisComputer = availableGraphicsApis;
    REQUIRE(LauncherRun{graphicsSystem, {"--help"}}.out() == usage(availableNames));
}

TEST_CASE("The --version option prints exactly the version line, opens no window and exits with 0",
          "[options][version]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--version"}};
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The --version option wins over wrong and repeated options", "[options][version]") {
    const std::vector<std::string_view> words =
        GENERATE(std::vector<std::string_view>{"--version", "--bogus"},
                 std::vector<std::string_view>{"--graphics-api", "foo", "--version"},
                 std::vector<std::string_view>{"--version", "--version"},
                 std::vector<std::string_view>{"--graphics-api", "--version"});
    CAPTURE(words);
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The --graphics-api option starts only the chosen graphics API, after the start line",
          "[options][graphics-api]") {
    const auto [name, graphicsApi] = GENERATE(table<std::string_view, GraphicsApi>(
        {{"vulkan", GraphicsApi::Vulkan}, {"opengl", GraphicsApi::OpenGL}}));
    CAPTURE(name, graphicsApi);
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--graphics-api", name}};
    REQUIRE(run.out() == versionLine());
    REQUIRE(graphicsSystem.record.requestedGraphicsApi == graphicsApi);
    REQUIRE(graphicsSystem.record.steps.front() == "open window");
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("With no options the game lets the engine choose the graphics API",
          "[options][graphics-api]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {}};
    REQUIRE_FALSE(graphicsSystem.record.requestedGraphicsApi.has_value());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("A graphics API that is not available on this computer", "[options][graphics-api]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--graphics-api", "metal"},
                       "Graphics API 'metal' is not available on this computer. Available: vulkan, "
                       "opengl");
}

TEST_CASE("A graphics API name Wolfen does not know", "[options][graphics-api]") {
    const std::string_view name = GENERATE(std::string_view{"foo"}, std::string_view{"Vulkan"});
    CAPTURE(name);
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--graphics-api", name},
                       "Unknown graphics API '" + std::string{name} +
                           "'. Available: vulkan, opengl");
}

TEST_CASE("The --graphics-api option with no name", "[options][graphics-api]") {
    // A word starting with '-' is never a name: the first error is the missing name.
    const std::vector<std::string_view> words =
        GENERATE(std::vector<std::string_view>{"--graphics-api"},
                 std::vector<std::string_view>{"--graphics-api", "--bogus"});
    CAPTURE(words);
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, words, "Option '--graphics-api' needs a graphics API name");
}

TEST_CASE("The --graphics-api option given twice", "[options][graphics-api]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--graphics-api", "opengl", "--graphics-api", "vulkan"},
                       "Option '--graphics-api' given twice");
}

TEST_CASE("The old --renderer option is unknown", "[options][graphics-api]") {
    const std::vector<std::string_view> words =
        GENERATE(std::vector<std::string_view>{"--renderer", "vulkan"},
                 std::vector<std::string_view>{"--renderer"});
    CAPTURE(words);
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, words, "Unknown option '--renderer'");
}

TEST_CASE("Unknown options, including the --option=value form", "[options]") {
    const std::string_view word = GENERATE(std::string_view{"--bogus"}, std::string_view{"foo"},
                                           std::string_view{"--graphics-api=vulkan"});
    CAPTURE(word);
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {word}, "Unknown option '" + std::string{word} + "'");
}

TEST_CASE("Only the first error, reading left to right, is printed", "[options]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--bogus", "--graphics-api", "foo"},
                       "Unknown option '--bogus'");
}

TEST_CASE("A chosen graphics API that bgfx could not start: its own message with no reason, exit "
          "1, window closed",
          "[options][graphics-api][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererFailure = Renderer::StartFailure{}; // bgfx only said it did not start
    const LauncherRun run{graphicsSystem, {"--graphics-api", "vulkan"}};
    REQUIRE(run.out() == versionLine()); // the start line comes before the failure
    REQUIRE(run.err() == "Graphics API 'vulkan' could not be started on this computer.\n");
    REQUIRE(graphicsSystem.record.steps ==
            std::vector<std::string>{"open window", "start renderer", "close window"});
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("A chosen graphics API that cannot start for a reason the engine knows: its message with "
          "the reason, exit 1, window closed",
          "[options][graphics-api][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererFailure = Renderer::StartFailure{
        .reason =
            "the window has no handle a graphics API can draw into (video driver 'offscreen')"};
    const LauncherRun run{graphicsSystem, {"--graphics-api", "vulkan"}};
    REQUIRE(run.err() ==
            "Graphics API 'vulkan' could not be started on this computer: the window "
            "has no handle a graphics API can draw into (video driver 'offscreen').\n");
    REQUIRE(graphicsSystem.record.steps ==
            std::vector<std::string>{"open window", "start renderer", "close window"});
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("With no options, a renderer that cannot start for a reason the engine knows: 'Wolfen "
          "could not start' with the reason, exit 1",
          "[options][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererFailure = Renderer::StartFailure{
        .reason =
            "the window has no handle a graphics API can draw into (video driver 'offscreen')"};
    const LauncherRun run{graphicsSystem, {}};
    REQUIRE(run.err() == "Wolfen could not start: the window has no handle a graphics API can "
                         "draw into (video driver 'offscreen').\n");
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("A start failure exits with 1", "[options][startup]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.windowFailure = "no display available";
    const LauncherRun run{graphicsSystem, {}};
    REQUIRE(run.err() == "Wolfen could not start: no display available\n");
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("Words as the system gives them: 'wolfen --version' prints the version line, exit 0",
          "[options][version][main]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, LauncherRun::ProgramNameFirst{}, {"wolfen", "--version"}};
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.err().empty());
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE(
    "Words as the system gives them: 'wolfen' alone plays with no graphics API choice, exit 0",
    "[options][graphics-api][main]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, LauncherRun::ProgramNameFirst{}, {"wolfen"}};
    REQUIRE(run.out() == versionLine());
    REQUIRE(graphicsSystem.record.steps.front() == "open window");
    REQUIRE_FALSE(graphicsSystem.record.requestedGraphicsApi.has_value());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("An unexpected error while the game runs: one line on stderr, exit 1, the renderer "
          "closed before the window, the settings file not written",
          "[startup][main]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}}; // one empty batch, so the game draws a frame
    graphicsSystem.duringFrame = [] { throw std::runtime_error{"the disk went away"}; };
    const LauncherRun run{graphicsSystem, LauncherRun::ProgramNameFirst{}, {"wolfen"}};
    REQUIRE(run.err() == "Wolfen stopped because of an unexpected error: the disk went away\n");
    REQUIRE(run.exitCode() == 1);
    REQUIRE(graphicsSystem.record.steps == std::vector<std::string>{"open window", "start renderer",
                                                                    "close renderer",
                                                                    "close window"});
    REQUIRE_FALSE(run.ownFolder().hasFile("settings.ini"));
}

TEST_CASE("An unexpected error that is not a standard exception: the short line on stderr, exit 1",
          "[startup][main]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}}; // one empty batch, so the game draws a frame
    graphicsSystem.duringFrame = [] { throw NotAStandardError{}; };
    const LauncherRun run{graphicsSystem, LauncherRun::ProgramNameFirst{}, {"wolfen"}};
    REQUIRE(run.err() == "Wolfen stopped because of an unexpected error.\n");
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("An unexpected error with an empty text: the short line on stderr, exit 1",
          "[startup][main]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}}; // one empty batch, so the game draws a frame
    graphicsSystem.duringFrame = [] { throw std::runtime_error{""}; };
    const LauncherRun run{graphicsSystem, LauncherRun::ProgramNameFirst{}, {"wolfen"}};
    REQUIRE(run.err() == "Wolfen stopped because of an unexpected error.\n");
    REQUIRE(run.exitCode() == 1);
}

TEST_CASE("The usage lists --fullscreen right after --graphics-api, and mentions no keys",
          "[options][help][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    const std::string usageText = LauncherRun{graphicsSystem, {"--help"}}.out();
    REQUIRE(usageText == usageHere);
    REQUIRE(usageText.find("F11") == std::string::npos);
    REQUIRE(usageText.find("Esc") == std::string::npos);
}

TEST_CASE("The --fullscreen option starts the game fullscreen, in any order with --graphics-api",
          "[options][fullscreen]") {
    requireFullscreenStart({"--fullscreen"}, std::nullopt);
    requireFullscreenStart({"--fullscreen", "--graphics-api", "opengl"}, GraphicsApi::OpenGL);
    requireFullscreenStart({"--graphics-api", "opengl", "--fullscreen"}, GraphicsApi::OpenGL);
}

TEST_CASE("Without --fullscreen the game starts in a window", "[options][fullscreen]") {
    const std::vector<std::string_view> words = GENERATE(
        std::vector<std::string_view>{}, std::vector<std::string_view>{"--graphics-api", "vulkan"});
    CAPTURE(words);
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, words};
    REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Windowed);
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("In fullscreen, Esc quits with exit code 0", "[options][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.events = {{}, {Window::Event::EscapePressed}};
    const LauncherRun run{graphicsSystem, {"--fullscreen"}};
    REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Fullscreen);
    REQUIRE(graphicsSystem.record.frameColours.size() == 1);
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The --fullscreen option given twice", "[options][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--fullscreen", "--fullscreen"},
                       "Option '--fullscreen' given twice");
    // Only the first error, reading left to right, is printed.
    FakeGraphicsSystem thenUnknown;
    requireOptionError(thenUnknown, {"--fullscreen", "--fullscreen", "--bogus"},
                       "Option '--fullscreen' given twice");
}

TEST_CASE("A normal quit saves the screen the window was on in the game's folder, in a window or "
          "fullscreen",
          "[settings]") {
    const Window::Event quitEvent =
        GENERATE(Window::Event::CloseRequested, Window::Event::EscapePressed);
    CAPTURE(quitEvent);
    const SavedScreen screenAtQuit{
        .screen = {.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}},
        .settingsText = "screen=HDMI-2\nscreen_position=1920,0\n"};
    requireScreenSavedOnQuit(quitEvent, {}, screenAtQuit);
    requireScreenSavedOnQuit(quitEvent, {"--fullscreen"}, screenAtQuit);
}

TEST_CASE("The game opens on the saved screen, in a window or fullscreen", "[settings]") {
    const SavedScreen savedScreen{
        .screen = {.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}},
        .settingsText = "screen=HDMI-2\nscreen_position=1920,0\n"};
    requireOpensOnSavedScreen({}, savedScreen);
    requireOpensOnSavedScreen({"--fullscreen"}, savedScreen);
}

TEST_CASE("With no settings file, an empty or broken one, or no name, the game opens on the "
          "primary screen and saves a correct file",
          "[settings]") {
    const std::optional<std::string> settingsText =
        GENERATE(std::optional<std::string>{}, std::optional<std::string>{""},
                 std::optional<std::string>{"garbage"}, std::optional<std::string>{"screen="});
    CAPTURE(settingsText);
    const SavedScreen screenAtQuit{.screen = {.name = "DP-1", .position = Point{.x = 0, .y = 0}},
                                   .settingsText = "screen=DP-1\nscreen_position=0,0\n"};
    requirePrimaryScreenThenSaved(settingsText, screenAtQuit);
}

TEST_CASE("A saved name with spaces around it, Windows line endings and another line is found",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "screen=  HDMI-2  \r\nfoo=bar\r\n");
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, folder.path(), {"--fullscreen"}};
    REQUIRE(graphicsSystem.record.windowRequest.placement.screen.value_or(Screen{}).name ==
            "HDMI-2");
}

TEST_CASE("Fullscreen is not remembered: after quitting fullscreen, the next start opens a window "
          "on the same screen",
          "[settings][fullscreen]") {
    const TempFolder folder;
    FakeGraphicsSystem first;
    first.screen = Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}};
    first.events = {{Window::Event::FullscreenKeyPressed}, {Window::Event::CloseRequested}};
    const LauncherRun firstRun{first, folder.path(), {}};
    REQUIRE(first.record.fullscreenSwitchCount == 1);

    FakeGraphicsSystem next;
    const LauncherRun nextRun{next, folder.path(), {}};
    REQUIRE(next.record.windowRequest.placement.windowMode == WindowMode::Windowed);
    REQUIRE(next.record.windowRequest.placement.screen == first.screen);
}

TEST_CASE("With --help, --version or a wrong option, no window opens and the settings file is "
          "left alone",
          "[settings][options]") {
    const std::vector<std::string_view> words = GENERATE(
        std::vector<std::string_view>{"--help"}, std::vector<std::string_view>{"--version"},
        std::vector<std::string_view>{"--graphics-api", "nope"},
        std::vector<std::string_view>{"--bogus"});
    CAPTURE(words);
    const std::string settingsText = "screen=HDMI-2\n";
    const TempFolder folder;
    folder.write("settings.ini", settingsText);
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = Screen{.name = "DP-1", .position = std::nullopt};
    const LauncherRun run{graphicsSystem, folder.path(), words};
    REQUIRE(graphicsSystem.record.steps.empty());
    REQUIRE(folder.text("settings.ini") == settingsText);

    // With no settings file, none is created.
    const TempFolder noFile;
    FakeGraphicsSystem again;
    const LauncherRun runAgain{again, noFile.path(), words};
    REQUIRE_FALSE(noFile.hasFile("settings.ini"));
}

TEST_CASE("A start that fails never writes the settings file", "[settings][startup]") {
    // The options, what fails (the window, with its message, or the renderer), and the settings
    // file before the start (nullopt: none).
    const auto [words, windowFailure, rendererFailure, settingsText] =
        GENERATE(table<std::vector<std::string_view>, std::optional<std::string>,
                       std::optional<Renderer::StartFailure>, std::optional<std::string_view>>(
            {{{"--graphics-api", "vulkan"},
              std::nullopt,
              Renderer::StartFailure{},
              "screen=HDMI-2\n"},
             {{}, std::nullopt, Renderer::StartFailure{}, "screen=HDMI-2\n"},
             {{}, "no display available", std::nullopt, std::nullopt}}));
    CAPTURE(words, windowFailure, settingsText);
    const TempFolder folder;
    if (settingsText) {
        folder.write("settings.ini", *settingsText);
    }
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = Screen{.name = "DP-1", .position = std::nullopt};
    graphicsSystem.windowFailure = windowFailure;
    graphicsSystem.rendererFailure = rendererFailure;
    const LauncherRun run{graphicsSystem, folder.path(), words};
    REQUIRE(run.exitCode() == 1);
    if (settingsText) {
        REQUIRE(folder.text("settings.ini") == *settingsText);
    } else {
        REQUIRE_FALSE(folder.hasFile("settings.ini"));
    }
}

TEST_CASE("When the settings file cannot be written: one warning line with its full path and the "
          "system's reason, exit 0",
          "[settings]") {
    const TempFolder folder;
    std::filesystem::create_directory(folder.path() / "settings.ini");
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, folder.path(), {}};
    REQUIRE(run.out() == versionLine());
    // The system's words differ ("Is a directory" on Linux and macOS), so only their presence is
    // checked, on one line.
    const std::string pathPart =
        "Warning: could not save settings to " + pathText(folder.path() / "settings.ini") + ": ";
    REQUIRE(run.err().starts_with(pathPart));
    REQUIRE(run.err().size() > pathPart.size() + 1);
    REQUIRE(run.err().find('\n') == run.err().size() - 1);
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("When the game's folder is unknown: the primary screen, one warning line on quit with "
          "the system's reason, exit 0",
          "[settings]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{
        graphicsSystem, std::unexpected{std::string{"no base path"}}, {"--fullscreen"}};
    REQUIRE_FALSE(graphicsSystem.record.windowRequest.placement.screen);
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.err() ==
            "Warning: could not save settings: the game's folder is unknown (no base path)\n");
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE(
    "When the game's folder is unknown and the system gives no reason: the warning is exactly "
    "as before",
    "[settings]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, std::unexpected{std::string{}}, {}};
    REQUIRE(run.err() == "Warning: could not save settings: the game's folder is unknown\n");
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("When the screen at quit is unknown (the system gives it no name, or cannot say which "
          "it is), the settings file is left exactly as it was, or not created, with no warning",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "screen=HDMI-2\nscreen_position=1920,0\n");
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = std::nullopt;
    const LauncherRun run{graphicsSystem, folder.path(), {}};
    REQUIRE(folder.text("settings.ini") == "screen=HDMI-2\nscreen_position=1920,0\n");
    REQUIRE(run.err().empty());
    REQUIRE(run.exitCode() == 0);

    const TempFolder noFile;
    FakeGraphicsSystem again;
    again.screen = std::nullopt;
    const LauncherRun runAgain{again, noFile.path(), {}};
    REQUIRE_FALSE(noFile.hasFile("settings.ini"));
    REQUIRE(runAgain.err().empty());
    REQUIRE(runAgain.exitCode() == 0);
}

TEST_CASE("A screen whose position the system cannot give is saved with an empty screen_position=",
          "[settings]") {
    const TempFolder folder;
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.screen = Screen{.name = "HDMI-2", .position = std::nullopt};
    const LauncherRun run{graphicsSystem, folder.path(), {}};
    REQUIRE(folder.text("settings.ini") == "screen=HDMI-2\nscreen_position=\n");
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("The usage lists --software right after --fullscreen", "[options][help][software]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--help"}};
    REQUIRE(run.out() == usageHere);
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("With --software the game draws with the CPU, and the title says so", "[software]") {
    requireSoftwareStart({"--software"}, GraphicsApi::Vulkan, "Vulkan, software");
}

TEST_CASE(
    "With --software the graphics APIs that can draw with the CPU are tried in a fixed order, "
    "Vulkan, Direct3D 11, Direct3D 12, each in a window of its own",
    "[software]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.availableGraphicsApisOnThisComputer = {
        GraphicsApi::Direct3D12, GraphicsApi::OpenGL, GraphicsApi::Direct3D11, GraphicsApi::Vulkan};
    graphicsSystem.cpuGraphicsApis = {GraphicsApi::Direct3D12};
    const LauncherRun run{graphicsSystem, {"--software"}};
    REQUIRE(graphicsSystem.record.triedCpuGraphicsApis ==
            std::vector<GraphicsApi>{GraphicsApi::Vulkan, GraphicsApi::Direct3D11,
                                     GraphicsApi::Direct3D12});
    // A failed try closes its window: a renderer on another graphics API never reuses it.
    REQUIRE(graphicsSystem.record.steps ==
            std::vector<std::string>{"open window", "start CPU renderer", "close window",
                                     "open window", "start CPU renderer", "close window",
                                     "open window", "start CPU renderer", "close renderer",
                                     "close window"});
    REQUIRE(graphicsSystem.record.titles ==
            std::vector<std::string>{titleWith("Direct3D 12, software")});
    REQUIRE(run.err().empty());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("With --software only the graphics APIs available on this computer are tried",
          "[software]") {
    FakeGraphicsSystem windows;
    windows.availableGraphicsApisOnThisComputer = {GraphicsApi::OpenGL, GraphicsApi::Direct3D11};
    windows.cpuGraphicsApis = {GraphicsApi::Direct3D11};
    const LauncherRun windowsRun{windows, {"--software"}};
    REQUIRE(windows.record.triedCpuGraphicsApis ==
            std::vector<GraphicsApi>{GraphicsApi::Direct3D11});
    REQUIRE(windows.record.titles == std::vector<std::string>{titleWith("Direct3D 11, software")});
}

TEST_CASE("With --software, --graphics-api is ignored completely", "[software][graphics-api]") {
    const GraphicsApi cpuGraphicsApi = GraphicsApi::Vulkan;
    const std::string_view rendererText = "Vulkan, software";
    requireSoftwareStart({"--graphics-api", "opengl", "--software"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--software", "--graphics-api", "opengl"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--graphics-api", "foo", "--software"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--graphics-api", "--software"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--software", "--graphics-api"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--graphics-api", "vulkan", "--graphics-api", "opengl", "--software"},
                         cpuGraphicsApi, rendererText);
}

TEST_CASE("The --software option starts fullscreen with --fullscreen in either order",
          "[software][fullscreen]") {
    const GraphicsApi cpuGraphicsApi = GraphicsApi::Vulkan;
    const std::string_view rendererText = "Vulkan, software";
    requireSoftwareStart({"--software", "--fullscreen"}, cpuGraphicsApi, rendererText);
    requireSoftwareStart({"--fullscreen", "--software"}, cpuGraphicsApi, rendererText);
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.cpuGraphicsApis = {cpuGraphicsApi};
    const LauncherRun run{graphicsSystem, {"--fullscreen", "--software"}};
    REQUIRE(graphicsSystem.record.windowRequest.placement.windowMode == WindowMode::Fullscreen);
}

TEST_CASE("With --software, F11 still switches fullscreen", "[software][fullscreen]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.cpuGraphicsApis = {GraphicsApi::Vulkan};
    graphicsSystem.events = {{Window::Event::FullscreenKeyPressed}, {}};
    const LauncherRun run{graphicsSystem, {"--fullscreen", "--software"}};
    REQUIRE(graphicsSystem.record.fullscreenSwitchCount == 1);
    REQUIRE(graphicsSystem.record.titles ==
            std::vector<std::string>{titleWith("Vulkan, software")});
}

TEST_CASE("The --software option given twice", "[software][options]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--software", "--software"},
                       "Option '--software' given twice");
}

TEST_CASE("With --software, an unknown option is still an error", "[software][options]") {
    FakeGraphicsSystem graphicsSystem;
    requireOptionError(graphicsSystem, {"--software", "--bogus"}, "Unknown option '--bogus'");
}

TEST_CASE("With --software, --help still wins", "[software][options]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--help", "--software"}};
    REQUIRE(run.out() == usageHere);
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("With --software, --version still wins", "[software][options]") {
    FakeGraphicsSystem graphicsSystem;
    const LauncherRun run{graphicsSystem, {"--version", "--software"}};
    REQUIRE(run.out() == versionLine());
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("When no graphics API that can draw with the CPU is available: the message, nothing "
          "tried, exit 1",
          "[software]") {
    FakeGraphicsSystem noneAvailable; // as on macOS: no graphics API that can draw with the CPU
    noneAvailable.availableGraphicsApisOnThisComputer = {GraphicsApi::OpenGL, GraphicsApi::Metal};
    requireNoCpuGraphicsApi(noneAvailable,
                            "No graphics API can draw with the CPU on this computer.\n");
    REQUIRE(noneAvailable.record.triedCpuGraphicsApis.empty());
}

TEST_CASE("When the graphics APIs that can draw with the CPU all fail: the message, one line per "
          "graphics API tried, no window left open, exit 1",
          "[software]") {
    FakeGraphicsSystem noneStarts; // as on Linux without a CPU Vulkan driver
    noneStarts.availableGraphicsApisOnThisComputer = {GraphicsApi::Vulkan, GraphicsApi::OpenGL};
    noneStarts.cpuFailureReasons = {
        {GraphicsApi::Vulkan,
         "it started on the graphics card, and this computer has no CPU device for it"}};
    requireNoCpuGraphicsApi(noneStarts,
                            "No graphics API can draw with the CPU on this computer.\n"
                            "  vulkan: it started on the graphics card, and this computer has no "
                            "CPU device for it.\n");
    REQUIRE(noneStarts.record.triedCpuGraphicsApis ==
            std::vector<GraphicsApi>{GraphicsApi::Vulkan});
}

TEST_CASE("When no graphics API can draw with the CPU on Windows: one line for each of Vulkan, "
          "Direct3D 11 and Direct3D 12, in the order tried",
          "[software]") {
    FakeGraphicsSystem windows;
    windows.availableGraphicsApisOnThisComputer = {GraphicsApi::Vulkan, GraphicsApi::Direct3D11,
                                                   GraphicsApi::Direct3D12};
    windows.cpuFailureReasons = {
        {GraphicsApi::Vulkan,
         "it started on the graphics card, and this computer has no CPU device for it"},
        {GraphicsApi::Direct3D12,
         "it started on the graphics card, and this computer has no CPU device for it"}};
    requireNoCpuGraphicsApi(windows,
                            "No graphics API can draw with the CPU on this computer.\n"
                            "  vulkan: it started on the graphics card, and this computer has no "
                            "CPU device for it.\n"
                            "  d3d11: it could not start.\n"
                            "  d3d12: it started on the graphics card, and this computer has no "
                            "CPU device for it.\n");
}

TEST_CASE("With --software, a window with no native handle: the message, then the reason for each "
          "graphics API tried",
          "[software]") {
    FakeGraphicsSystem graphicsSystem; // as on Linux with SDL_VIDEO_DRIVER=offscreen
    graphicsSystem.availableGraphicsApisOnThisComputer = {GraphicsApi::Vulkan, GraphicsApi::OpenGL};
    graphicsSystem.cpuFailureReasons = {
        {GraphicsApi::Vulkan,
         "the window has no handle a graphics API can draw into (video driver 'offscreen')"}};
    requireNoCpuGraphicsApi(graphicsSystem,
                            "No graphics API can draw with the CPU on this computer.\n"
                            "  vulkan: the window has no handle a graphics API can draw into "
                            "(video driver 'offscreen').\n");
}

TEST_CASE("Without --software, a renderer on the graphics card has no ', software' in the title",
          "[software]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererDisplayName = "Vulkan";
    const LauncherRun run{graphicsSystem, {}};
    REQUIRE(graphicsSystem.record.triedCpuGraphicsApis.empty());
    REQUIRE(graphicsSystem.record.titles == std::vector<std::string>{titleWith("Vulkan")});
}

TEST_CASE("Without --software, a renderer that ends up on a CPU device says so in the title",
          "[software]") {
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.rendererDisplayName = "Vulkan";
    graphicsSystem.rendererDrawsWithCpu = true; // as on a virtual machine with no graphics card
    const LauncherRun run{graphicsSystem, {}};
    REQUIRE(graphicsSystem.record.titles ==
            std::vector<std::string>{titleWith("Vulkan, software")});
    REQUIRE(run.exitCode() == 0);
}

TEST_CASE("With --software the saved screen is used, and saved again after a normal quit",
          "[software][settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "screen=HDMI-2\nscreen_position=1920,0\n");
    FakeGraphicsSystem graphicsSystem;
    graphicsSystem.cpuGraphicsApis = {GraphicsApi::Vulkan};
    graphicsSystem.screen = Screen{.name = "DP-1", .position = Point{.x = 0, .y = 0}};
    const LauncherRun run{graphicsSystem, folder.path(), {"--software"}};
    REQUIRE(graphicsSystem.record.windowRequest.placement.screen ==
            Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}});
    REQUIRE(folder.text("settings.ini") == "screen=DP-1\nscreen_position=0,0\n");
    REQUIRE(run.exitCode() == 0);
}
