#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <string>

// Compiles only when Wolfen's own code is built as C++23: std::expected is the first C++23 feature
// the code relies on, so CI proves it on every system.
TEST_CASE("Wolfen's own code is built as C++23, with std::expected available", "[build]") {
    const std::expected<int, std::string> result{42};
    REQUIRE(result.has_value());
    REQUIRE(*result == 42);
}
