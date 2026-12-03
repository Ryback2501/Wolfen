#include "launcher.hpp"

#include "command_line.hpp"
#include "game.hpp"

#include <cstddef>
#include <exception>
#include <filesystem>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wolfen::game {

using engine::app::GraphicsSystem;
using engine::platform::Screen;
using engine::render::GraphicsApi;

Launcher::Launcher(std::ostream& out, std::ostream& err, GraphicsSystem& graphicsSystem,
                   std::optional<std::filesystem::path> gameFolder)
    : out_{&out}, err_{&err}, graphicsSystem_{&graphicsSystem}, gameFolder_{std::move(gameFolder)} {
}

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

    // Read only now, just before the window opens: the screen to open on.
    std::optional<SettingsFile> settingsFile;
    if (gameFolder_) {
        settingsFile.emplace(*gameFolder_ / "settings.ini");
    }
    const Screen screen = settingsFile ? settingsFile->screen() : Screen{};

    const std::optional<GraphicsApi> graphicsApi = commandLine.graphicsApi();
    Game game{*out_, *err_, *graphicsSystem_};
    const Game::Outcome outcome = commandLine.isSoftwareAsked()
                                      ? game.runWithCpu(commandLine.windowMode(), screen)
                                      : game.run(graphicsApi, commandLine.windowMode(), screen);
    switch (outcome) {
    case Game::Outcome::Ended:
        saveScreen(settingsFile, game.screenAtQuit());
        return 0;
    case Game::Outcome::ChosenGraphicsApiFailed:
        *err_ << "Graphics API '"
              << CommandLine::graphicsApiName(graphicsApi.value_or(GraphicsApi::Other))
              << "' could not be started on this computer.\n";
        return 1;
    case Game::Outcome::NoCpuGraphicsApi:
        *err_ << "No graphics API can draw with the CPU on this computer.\n";
        return 1;
    case Game::Outcome::CouldNotStart:
        break; // the game has already said why
    }
    return 1;
}

void Launcher::saveScreen(const std::optional<SettingsFile>& settingsFile,
                          const Screen& screen) const {
    if (!settingsFile) {
        *err_ << "Warning: could not save settings: the game's folder is unknown\n";
        return;
    }
    if (!settingsFile->save(screen)) {
        // The path's own characters (UTF-8), whatever the system's code page.
        const std::u8string pathText = settingsFile->path().u8string();
        *err_ << "Warning: could not save settings to "
              << std::string(pathText.begin(), pathText.end()) << '\n';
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
