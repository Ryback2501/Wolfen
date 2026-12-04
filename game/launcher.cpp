#include "launcher.hpp"

#include "command_line.hpp"
#include "game.hpp"
#include "platform/window.hpp"

#include <cstddef>
#include <exception>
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

namespace {

// One callable made of the given lambdas: std::visit calls the one that takes the kind of value
// it finds, and the code does not compile while a kind has none.
template <typename... Lambdas> struct Overloaded : Lambdas... {
    using Lambdas::operator()...;
};
template <typename... Lambdas> Overloaded(Lambdas...) -> Overloaded<Lambdas...>;

} // namespace

Launcher::Launcher(std::ostream& out, std::ostream& err, GraphicsSystem& graphicsSystem,
                   SettingsFile settingsFile)
    : out_{&out}, err_{&err}, graphicsSystem_{&graphicsSystem},
      settingsFile_{std::move(settingsFile)} {}

int Launcher::run(std::span<const std::string_view> words) {
    const std::vector<GraphicsApi> availableGraphicsApis = graphicsSystem_->availableGraphicsApis();
    const CommandLine commandLine{words, availableGraphicsApis};

    switch (commandLine.action()) {
    case CommandLine::Action::Help:
        *out_ << CommandLine::usage(availableGraphicsApis);
        return 0;
    case CommandLine::Action::Version:
        *out_ << Game::name() << '\n';
        return 0;
    case CommandLine::Action::Error:
        *err_ << commandLine.errorMessage() << '\n' << CommandLine::hint() << '\n';
        return 1;
    case CommandLine::Action::Run:
        break;
    }
    return runGame(commandLine);
}

int Launcher::runGame(const CommandLine& commandLine) {
    // The settings file is read only now, just before the window opens: the screen to open on.
    const Window::Placement placement{.windowMode = commandLine.windowMode(),
                                      .screen = settingsFile_.screen()};
    const std::optional<GraphicsApi> graphicsApi = commandLine.graphicsApi();
    Game game{*out_, *err_, *graphicsSystem_};
    const Game::Outcome outcome = commandLine.isSoftwareAsked() ? game.runWithCpu(placement)
                                                                : game.run(graphicsApi, placement);
    // After a normal quit the screen is saved; an unknown one is not, so the one saved before is
    // kept.
    if (const auto* ended = std::get_if<Game::Ended>(&outcome);
        ended != nullptr && ended->screenAtQuit) {
        saveScreen(*ended->screenAtQuit);
    }
    // The program's exit code for each way the game can end.
    const Overloaded exitCodeAfter{
        [](const Game::Ended& /*ended*/) { return 0; },
        [this, &graphicsApi](const Game::ChosenGraphicsApiFailed& /*failure*/) {
            *err_ << "Graphics API '"
                  << CommandLine::graphicsApiName(graphicsApi.value_or(GraphicsApi::Other))
                  << "' could not be started on this computer.\n";
            return 1;
        },
        [this](const Game::NoCpuGraphicsApi& /*failure*/) {
            *err_ << "No graphics API can draw with the CPU on this computer.\n";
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
        *err_ << "Warning: " << saved.error() << '\n';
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
    *err_ << "Wolfen stopped because of an unexpected error";
    if (text.empty()) {
        *err_ << ".\n";
    } else {
        *err_ << ": " << text << '\n';
    }
}

} // namespace wolfen::game
