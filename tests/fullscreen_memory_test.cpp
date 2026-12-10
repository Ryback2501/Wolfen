#include "catch_names.hpp"
#include "core/point.hpp"
#include "core/size.hpp"
#include "platform/fullscreen_memory.hpp"

#include <catch2/catch_test_macros.hpp>

using wolfen::engine::Point;
using wolfen::engine::Size;
using wolfen::engine::platform::FullscreenMemory;

TEST_CASE("F11 from a window, then F11 again: back to the window's old position and size",
          "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.enteredFullscreen({.position = Point{.x = 100, .y = 80},
                                        .size = Size{.width = 800, .height = 600},
                                        .isMaximized = false});
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{FullscreenMemory::BackToPlace{
                .position = Point{.x = 100, .y = 80}, .size = Size{.width = 800, .height = 600}}});
}

TEST_CASE("F11 from a maximized window, then F11 again: maximized again", "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.enteredFullscreen({.position = Point{.x = 0, .y = 0},
                                        .size = Size{.width = 1920, .height = 1080},
                                        .isMaximized = true});
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{FullscreenMemory::MaximizeAgain{}});
}

TEST_CASE("Started with --fullscreen, then F11: the first windowed size, centred on the same "
          "screen",
          "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.openedInFullscreen(Size{.width = 1280, .height = 720});
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{
                FullscreenMemory::FirstSizeCentred{.size = Size{.width = 1280, .height = 720}}});
}

TEST_CASE("When the system takes the window out of fullscreen, its place from before F11 is "
          "forgotten",
          "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.enteredFullscreen({.position = Point{.x = 100, .y = 80},
                                        .size = Size{.width = 800, .height = 600},
                                        .isMaximized = false});
    fullscreenMemory.leftFullscreen();
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{FullscreenMemory::NothingToRestore{}});
}

TEST_CASE("When the system takes a window that started fullscreen out of it, its first windowed "
          "size is forgotten",
          "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.openedInFullscreen(Size{.width = 1280, .height = 720});
    fullscreenMemory.leftFullscreen();
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{FullscreenMemory::NothingToRestore{}});
}

TEST_CASE("A window the system put in fullscreen has nothing to restore when F11 takes it out",
          "[fullscreen]") {
    const FullscreenMemory fullscreenMemory;
    REQUIRE(fullscreenMemory.wayBack() ==
            FullscreenMemory::WayBack{FullscreenMemory::NothingToRestore{}});
}

TEST_CASE("Started in fullscreen, the system took it out, then F11 twice: back to the place it "
          "had at the first F11, not to the first windowed size",
          "[fullscreen]") {
    FullscreenMemory fullscreenMemory;
    fullscreenMemory.openedInFullscreen(Size{.width = 1280, .height = 720});
    fullscreenMemory.leftFullscreen(); // the system took it out
    // The first F11, from where the player then had the window.
    fullscreenMemory.enteredFullscreen({.position = Point{.x = 300, .y = 200},
                                        .size = Size{.width = 1024, .height = 768},
                                        .isMaximized = false});
    // The second F11.
    REQUIRE(fullscreenMemory.wayBack() == FullscreenMemory::WayBack{FullscreenMemory::BackToPlace{
                                              .position = Point{.x = 300, .y = 200},
                                              .size = Size{.width = 1024, .height = 768}}});
}
