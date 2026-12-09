#include "launcher.hpp"

#include "app/graphics_system.hpp"
#include "command_line.hpp"
#include "console.hpp"
#include "game.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"
#include "render/graphics_api.hpp"
#include "settings_file.hpp"

#include <cstddef>
#include <exception>
#include <expected>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace wolfen::game {

using engine::app::GraphicsSystem;
using engine::platform::Screen;
using engine::platform::Window;
using engine::render::GraphicsApi;
using engine::render::shortName;

namespace {

// One callable made of the given lambdas: std::visit calls the one that takes the kind of value
// it finds, and the code does not compile while a kind has none.
template <typename... Lambdas> struct Overloaded : Lambdas... {
    using Lambdas::operator()...;
};
template <typename... Lambdas> Overloaded(Lambdas...) -> Overloaded<Lambdas...>;

// Says that the chosen graphics API could not start, and why when the engine knows it.
void printChosenGraphicsApiFailed(std::ostream& errorOutput, GraphicsApi graphicsApi,
                                  const Game::ChosenGraphicsApiFailed& failure) {
    errorOutput << "Graphics API '" << shortName(graphicsApi)
                << "' could not be started on this computer";
    if (failure.reason) {
        errorOutput << ": " << *failure.reason;
    }
    errorOutput << ".\n";
}

// Says that no graphics API can draw with the CPU, then why each one tried failed, in the order
// tried.
void printNoCpuGraphicsApi(std::ostream& errorOutput, const Game::NoCpuGraphicsApi& failure) {
    errorOutput << "No graphics API can draw with the CPU on this computer.\n";
    for (const Game::CpuStartFailure& cpuStartFailure : failure.failures) {
        errorOutput << "  " << shortName(cpuStartFailure.graphicsApi) << ": "
                    << cpuStartFailure.reason.value_or("it could not start") << ".\n";
    }
}

} // namespace

Launcher::Launcher(Console console, GraphicsSystem& graphicsSystem, SettingsFile settingsFile)
    : console_{console}, graphicsSystem_{&graphicsSystem}, settingsFile_{std::move(settingsFile)} {}

int Launcher::run(std::span<const std::string_view> words) {
    const CommandLine commandLine{graphicsSystem_->availableGraphicsApis()};
    const std::expected<CommandLine::StartRequest, std::string> request = commandLine.read(words);
    if (!request) {
        console_.errorOutput.get() << request.error() << '\n' << CommandLine::hint() << '\n';
        return 1;
    }
    // The program's exit code for each request.
    const Overloaded exitCodeAfter{
        [this, &commandLine](const CommandLine::ShowHelp& /*showHelp*/) {
            console_.output.get() << commandLine.usage();
            return 0;
        },
        [this](const CommandLine::ShowVersion& /*showVersion*/) {
            console_.output.get() << Game::name() << '\n';
            return 0;
        },
        [this](const CommandLine::PlayOptions& playOptions) { return runGame(playOptions); },
    };
    return std::visit(exitCodeAfter, *request);
}

int Launcher::runGame(const CommandLine::PlayOptions& playOptions) {
    // The settings file is read only now, just before the window opens: the screen to open on.
    const Window::Placement placement{.windowMode = playOptions.windowMode,
                                      .screen = settingsFile_.screen()};
    const std::optional<GraphicsApi> graphicsApi = playOptions.graphicsApi;
    Game game{console_, *graphicsSystem_};
    const Game::Outcome outcome =
        playOptions.isSoftwareAsked ? game.runWithCpu(placement) : game.run(graphicsApi, placement);
    // After a normal quit the screen is saved; an unknown one is not, so the one saved before is
    // kept.
    if (const auto* ended = std::get_if<Game::Ended>(&outcome);
        ended != nullptr && ended->screenAtQuit) {
        saveScreen(*ended->screenAtQuit);
    }
    // The program's exit code for each way the game can end.
    const Overloaded exitCodeAfter{
        [](const Game::Ended& /*ended*/) { return 0; },
        [this, &graphicsApi](const Game::ChosenGraphicsApiFailed& failure) {
            // The game reports this only for a chosen graphics API, so Other is never named here.
            printChosenGraphicsApiFailed(console_.errorOutput.get(),
                                         graphicsApi.value_or(GraphicsApi::Other), failure);
            return 1;
        },
        [this](const Game::NoCpuGraphicsApi& failure) {
            printNoCpuGraphicsApi(console_.errorOutput.get(), failure);
            return 1;
        },
        [](const Game::CouldNotStart& /*failure*/) {
            return 1; // the game has already said why
        },
    };
    return std::visit(exitCodeAfter, outcome);
}

void Launcher::saveScreen(const Screen& screen) const {
    if (const auto saved = settingsFile_.save(screen); !saved) {
        console_.errorOutput.get() << "Warning: " << saved.error() << '\n';
    }
}

int Launcher::run(int argc, char** argv) {
    // The game's entry point, so the one place that catches everything: an error nobody handled
    // would otherwise make the C++ runtime abort, maybe without closing the renderer and window.
    try {
        // The words after the program's own name.
        const std::span<char*> wordsWithProgramName{argv, static_cast<std::size_t>(argc)};
        const std::vector<std::string_view> words(wordsWithProgramName.empty()
                                                      ? wordsWithProgramName.end()
                                                      : wordsWithProgramName.begin() + 1,
                                                  wordsWithProgramName.end());
        return run(words);
    } catch (const std::exception& error) {
        reportUnexpectedError(error.what());
    } catch (...) {
        reportUnexpectedError({});
    }
    return 1;
}

void Launcher::reportUnexpectedError(std::string_view text) const {
    std::ostream& errorOutput = console_.errorOutput;
    errorOutput << "Wolfen stopped because of an unexpected error";
    if (text.empty()) {
        errorOutput << ".\n";
    } else {
        errorOutput << ": " << text << '\n';
    }
}

} // namespace wolfen::game
