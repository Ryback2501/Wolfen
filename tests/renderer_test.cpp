#include "fake_graphics.hpp"
#include "render/renderer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <utility>

using wolfen::engine::render::Renderer;
using wolfen::tests::FakeRenderer;

TEST_CASE("Every renderer gives its graphics API's name and whether it draws with the CPU without "
          "ever throwing",
          "[renderer]") {
    // The promise is part of the interface, so every renderer, the test fake included, keeps it.
    STATIC_REQUIRE(noexcept(std::declval<const Renderer&>().displayName()));
    STATIC_REQUIRE(noexcept(std::declval<const Renderer&>().drawsWithCpu()));
    STATIC_REQUIRE(noexcept(std::declval<const FakeRenderer&>().displayName()));
    STATIC_REQUIRE(noexcept(std::declval<const FakeRenderer&>().drawsWithCpu()));
}
