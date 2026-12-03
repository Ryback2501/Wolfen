#ifndef WOLFEN_TESTS_PATH_TEXT_HPP
#define WOLFEN_TESTS_PATH_TEXT_HPP

#include <filesystem>
#include <string>

namespace wolfen::tests {

// A path as the game's messages write it: its own characters (UTF-8), whatever the system's code
// page.
inline std::string pathText(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace wolfen::tests

#endif // WOLFEN_TESTS_PATH_TEXT_HPP
