#ifndef WOLFEN_ENGINE_CORE_FIRST_MATCH_HPP
#define WOLFEN_ENGINE_CORE_FIRST_MATCH_HPP

#include <array>
#include <concepts>
#include <cstddef>

namespace wolfen::engine {

// The first row of the table that `matches` accepts, or null. It returns a pointer and never an
// iterator: array iterators are plain pointers in some standard libraries and not in others, so
// code that keeps one in a variable cannot satisfy clang-tidy on one and still build on another.
template <typename Row, std::size_t rowCount, std::predicate<const Row&> Matches>
constexpr const Row* firstMatch(const std::array<Row, rowCount>& table, const Matches& matches) {
    for (const Row& row : table) {
        if (matches(row)) {
            return &row;
        }
    }
    return nullptr;
}

} // namespace wolfen::engine

#endif // WOLFEN_ENGINE_CORE_FIRST_MATCH_HPP
