#include "core/first_match.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string_view>

using wolfen::engine::firstMatch;

namespace {

struct Row {
    int key;
    std::string_view name;
};

constexpr std::array rows{
    Row{.key = 1, .name = "one"},
    Row{.key = 2, .name = "two"},
    Row{.key = 2, .name = "second two"},
};

// Whether firstMatch accepts `Matches` as the test for rows of `rows`.
template <typename Matches>
concept IsAcceptedTest = requires(const Matches& matches) { firstMatch(rows, matches); };

} // namespace

TEST_CASE("firstMatch gives the first row that matches, when several do", "[first-match]") {
    const Row* row = firstMatch(rows, [](const Row& candidate) { return candidate.key == 2; });

    REQUIRE(row == &rows.at(1));
}

TEST_CASE("firstMatch gives null when no row matches", "[first-match]") {
    REQUIRE(firstMatch(rows, [](const Row& candidate) { return candidate.key == 3; }) == nullptr);
}

TEST_CASE("firstMatch works while compiling", "[first-match]") {
    STATIC_REQUIRE(
        firstMatch(rows, [](const Row& candidate) { return candidate.key == 1; })->name == "one");
}

TEST_CASE("firstMatch takes only a yes/no test of a row", "[first-match]") {
    STATIC_REQUIRE(IsAcceptedTest<bool (*)(const Row&)>);
    STATIC_REQUIRE_FALSE(IsAcceptedTest<int>);
    STATIC_REQUIRE_FALSE(IsAcceptedTest<bool (*)(std::string_view)>);
}
