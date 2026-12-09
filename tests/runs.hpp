#ifndef WOLFEN_TESTS_RUNS_HPP
#define WOLFEN_TESTS_RUNS_HPP

#include "console.hpp"
#include "core/version.hpp"
#include "fake_graphics.hpp"
#include "game.hpp"
#include "launcher.hpp"
#include "platform/window.hpp"
#include "platform/window_mode.hpp"
#include "render/graphics_api.hpp"
#include "settings_file.hpp"
#include "temp_folder.hpp"

#include <expected>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wolfen::tests {

// The line the game prints when it starts, and for --version: "Wolfen vX.Y.Z".
inline std::string versionLine() {
    return "Wolfen " + std::string{engine::Version::current().text()} + "\n";
}

// What one run printed on its two output streams.
class RunOutput {
  public:
    [[nodiscard]] std::string out() const {
        return out_.str();
    }
    [[nodiscard]] std::string err() const {
        return err_.str();
    }

  protected:
    RunOutput() = default;

    // The stream the run prints its normal output to.
    [[nodiscard]] std::ostringstream& outStream() {
        return out_;
    }
    // The console the run prints to: its two streams.
    [[nodiscard]] game::Console console() {
        return {.output = out_, .errorOutput = err_};
    }

  private:
    std::ostringstream out_;
    std::ostringstream err_;
};

// Runs the game once with the given fake graphics system, and records what the game had printed
// when it opened the window.
class GameRun final : public RunOutput {
  public:
    // With the best graphics API for this computer, in a window on the primary screen.
    explicit GameRun(FakeGraphicsSystem& graphicsSystem)
        : outcome_{watchedGame(graphicsSystem)
                       .run(std::nullopt, engine::platform::Window::Placement{})} {}
    // Runs it with the given graphics API choice, already checked by the launcher, in the given
    // window mode, on the primary screen.
    GameRun(FakeGraphicsSystem& graphicsSystem,
            std::optional<engine::render::GraphicsApi> graphicsApi,
            engine::platform::WindowMode windowMode = engine::platform::WindowMode::Windowed)
        : outcome_{watchedGame(graphicsSystem)
                       .run(graphicsApi, {.windowMode = windowMode, .screen = std::nullopt})} {}

    [[nodiscard]] const game::Game::Outcome& outcome() const {
        return outcome_;
    }

  private:
    // A game printing to this run's streams; the graphics system records what it had printed
    // when the window opened.
    game::Game watchedGame(FakeGraphicsSystem& graphicsSystem) {
        graphicsSystem.watchedOutput = &outStream();
        return game::Game{console(), graphicsSystem};
    }

    game::Game::Outcome outcome_;
};

// Runs the launcher once with the given words and fake graphics system, handing it the settings
// file of the game's folder. Unless a game folder is given, the game's folder is a new temporary
// one, deleted after the run.
class LauncherRun final : public RunOutput {
  public:
    // Says that the list starts with the program's name, as the operating system gives it.
    struct ProgramNameFirst {};

    // words: what was typed after the program's name.
    LauncherRun(FakeGraphicsSystem& graphicsSystem, std::initializer_list<std::string_view> words)
        : exitCode_{launcher(graphicsSystem, game::SettingsFile{ownFolder_.emplace().path()})
                        .run(std::vector<std::string_view>{words})} {}

    // The same, with the words in a vector, which a test can keep from one run to the next (as
    // GENERATE does); a braced list cannot.
    LauncherRun(FakeGraphicsSystem& graphicsSystem, const std::vector<std::string_view>& words)
        : exitCode_{launcher(graphicsSystem, game::SettingsFile{ownFolder_.emplace().path()})
                        .run(words)} {}

    // gameFolder: where the settings file is kept, or the reason the system cannot say.
    LauncherRun(FakeGraphicsSystem& graphicsSystem,
                const std::expected<std::filesystem::path, std::string>& gameFolder,
                std::initializer_list<std::string_view> words)
        : exitCode_{launcher(graphicsSystem, game::SettingsFile{gameFolder})
                        .run(std::vector<std::string_view>{words})} {}

    // wordsWithProgramName: the program's name and the words after it, for example {"wolfen",
    // "--version"}.
    LauncherRun(FakeGraphicsSystem& graphicsSystem, ProgramNameFirst /*tag*/,
                std::initializer_list<std::string_view> wordsWithProgramName) {
        // main() receives non-const char* words, so the words are copied into strings this
        // constructor owns. The list points to them: argc pointers, then a null one.
        std::vector<std::string> copies(wordsWithProgramName.begin(), wordsWithProgramName.end());
        std::vector<char*> argv;
        argv.reserve(copies.size() + 1);
        for (std::string& copy : copies) {
            argv.push_back(copy.data());
        }
        argv.push_back(nullptr);
        const int argc = static_cast<int>(copies.size());
        exitCode_ = launcher(graphicsSystem, game::SettingsFile{ownFolder_.emplace().path()})
                        .run(argc, argv.data());
    }

    [[nodiscard]] int exitCode() const {
        return exitCode_;
    }
    // The game's folder this run made for itself (a run that was given one has none).
    [[nodiscard]] const TempFolder& ownFolder() const {
        if (!ownFolder_) {
            throw std::logic_error{"this run was given a game folder, so it made none of its own"};
        }
        return *ownFolder_;
    }

  private:
    // A launcher printing to this run's streams.
    game::Launcher launcher(FakeGraphicsSystem& graphicsSystem, game::SettingsFile settingsFile) {
        return game::Launcher{console(), graphicsSystem, std::move(settingsFile)};
    }

    // The game's folder, made only for a run that is not given one. Declared first, so it can be
    // made before the run.
    std::optional<TempFolder> ownFolder_;
    int exitCode_{};
};

} // namespace wolfen::tests

#endif // WOLFEN_TESTS_RUNS_HPP
