#ifndef WOLFEN_GAME_CONSOLE_HPP
#define WOLFEN_GAME_CONSOLE_HPP

#include <functional>
#include <iosfwd>

namespace wolfen::game {

// Where the game prints its text: the normal output (the start line, the help, the version) and
// the error output (errors and warnings). Both streams outlive whoever is given the console.
struct Console {
    std::reference_wrapper<std::ostream> output;
    std::reference_wrapper<std::ostream> errorOutput;
};

} // namespace wolfen::game

#endif // WOLFEN_GAME_CONSOLE_HPP
