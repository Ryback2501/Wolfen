#ifndef WOLFEN_GAME_LAUNCHER_HPP
#define WOLFEN_GAME_LAUNCHER_HPP

#include "app/graphics_system.hpp"
#include "command_line.hpp"
#include "platform/screen.hpp"
#include "settings_file.hpp"

#include <iosfwd>
#include <span>
#include <string_view>

namespace wolfen::game {

// Reads the start options and decides what to do with them: answers --help, --version and wrong
// options by itself, and starts the game only when there is a game to play. It decides when the
// settings file is used: a game starts on the screen saved there, and a normal quit saves the
// screen it was on, when the system can say which one it was.
class Launcher {
  public:
    Launcher(std::ostream& out, std::ostream& err, engine::app::GraphicsSystem& graphicsSystem,
             SettingsFile settingsFile);

    // Handles the words typed after the program's name; returns the program's exit code.
    int run(std::span<const std::string_view> words);
    // The same, from what the operating system gives main(): the program's name first, then the
    // words after it. An error nobody else handled ends the game here, with one line on stderr and
    // exit code 1.
    int run(int argc, char** argv);

  private:
    // Plays the game the start options ask for, on the screen in the settings file; returns the
    // program's exit code.
    int runGame(const CommandLine& commandLine);
    // Saves the screen the game was on after a normal quit, or prints why it could not.
    void saveScreen(const engine::platform::Screen& screen) const;
    // Prints the line for an error nobody expected, with its text when it has one.
    void reportUnexpectedError(std::string_view text) const;

    std::ostream* out_;
    std::ostream* err_;
    engine::app::GraphicsSystem* graphicsSystem_;
    SettingsFile settingsFile_;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_LAUNCHER_HPP
