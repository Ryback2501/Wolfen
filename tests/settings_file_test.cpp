#include "core/point.hpp"
#include "path_text.hpp"
#include "platform/screen.hpp"
#include "settings_file.hpp"
#include "temp_folder.hpp"

#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

using wolfen::engine::Point;
using wolfen::engine::platform::Screen;
using wolfen::game::SettingsFile;
using wolfen::tests::pathText;
using wolfen::tests::TempFolder;

namespace {

// The settings file of a game whose folder is the given one.
SettingsFile settingsIn(const TempFolder& folder) {
    return SettingsFile{folder.path()};
}

} // namespace

TEST_CASE("No settings file: no saved screen", "[settings]") {
    const TempFolder folder;
    REQUIRE_FALSE(settingsIn(folder).screen());
}

TEST_CASE("An empty or broken file, or a screen line with no name: no saved screen", "[settings]") {
    for (const std::string text : {"", "garbage", "screen=", "screen=  \r\n", "foo=bar\n"}) {
        const TempFolder folder;
        folder.write("settings.ini", text);
        REQUIRE_FALSE(settingsIn(folder).screen());
    }
}

TEST_CASE("The saved screen is read without spaces or a CR at the ends, among other lines",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "screen=  DP 2  \r\nfoo=bar\r\n");
    REQUIRE(settingsIn(folder).screen().value_or(Screen{}).name == "DP 2");

    const TempFolder otherLineFirst;
    otherLineFirst.write("settings.ini", "foo=bar\r\nscreen= HDMI-1 \r\n");
    REQUIRE(settingsIn(otherLineFirst).screen().value_or(Screen{}).name == "HDMI-1");
}

TEST_CASE("Only the first line that starts with screen= counts, and the name is everything after "
          "the first '='",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "myscreen=A\n screen=B\nscreen=C=D\nscreen=E\n");
    REQUIRE(settingsIn(folder).screen().value_or(Screen{}).name == "C=D");
}

TEST_CASE("Saving writes two lines, screen=<name> and screen_position=<x>,<y>, in place of what "
          "was there",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "foo=bar\nscreen=a much longer old name\n");
    const Screen savedScreen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}};
    REQUIRE(settingsIn(folder).save(savedScreen));
    REQUIRE(folder.text("settings.ini") == "screen=HDMI-2\nscreen_position=1920,0\n");
    REQUIRE(settingsIn(folder).screen() == savedScreen);

    const TempFolder leftAndAbove;
    const Screen screenLeftAndAbove{.name = "DP-1", .position = Point{.x = -1920, .y = -200}};
    REQUIRE(settingsIn(leftAndAbove).save(screenLeftAndAbove));
    REQUIRE(leftAndAbove.text("settings.ini") == "screen=DP-1\nscreen_position=-1920,-200\n");
    REQUIRE(settingsIn(leftAndAbove).screen() == screenLeftAndAbove);
}

TEST_CASE("No screen is saved as an empty screen= and screen_position=, and read back as no saved "
          "screen",
          "[settings]") {
    const TempFolder folder;
    REQUIRE(settingsIn(folder).save(std::nullopt));
    REQUIRE(folder.text("settings.ini") == "screen=\nscreen_position=\n");
    REQUIRE_FALSE(settingsIn(folder).screen());
}

TEST_CASE("A screen whose position is unknown is saved with an empty screen_position= and read "
          "back with no position",
          "[settings]") {
    const TempFolder folder;
    const Screen savedScreen{.name = "HDMI-2", .position = std::nullopt};
    REQUIRE(settingsIn(folder).save(savedScreen));
    REQUIRE(folder.text("settings.ini") == "screen=HDMI-2\nscreen_position=\n");
    REQUIRE(settingsIn(folder).screen() == savedScreen);
}

TEST_CASE("The saved position is read with spaces around each number, and only the first "
          "screen_position= line counts",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini",
                 "screen_position= -1920 , 0 \r\nscreen=A\r\nscreen_position=5,5\n");
    REQUIRE(settingsIn(folder).screen() ==
            Screen{.name = "A", .position = Point{.x = -1920, .y = 0}});
}

TEST_CASE("A missing, empty or broken position: the screen is found by its name alone",
          "[settings]") {
    const TempFolder noPositionLine;
    noPositionLine.write("settings.ini", "screen=A\n");
    REQUIRE(settingsIn(noPositionLine).screen() == Screen{.name = "A", .position = std::nullopt});

    for (const std::string positionText : {"", "garbage", "+5,0", "1.5,0", "1,2,3", "1", "1,", ",2",
                                           "- 1,0", "99999999999,0", "0x10,0", "1;2"}) {
        const TempFolder folder;
        folder.write("settings.ini", "screen=A\nscreen_position=" + positionText + "\n");
        REQUIRE(settingsIn(folder).screen() == Screen{.name = "A", .position = std::nullopt});
    }
}

TEST_CASE(
    "Saving leaves no settings.ini.tmp behind, and overwrites one left by an interrupted save",
    "[settings]") {
    const TempFolder folder;
    REQUIRE(
        settingsIn(folder).save(Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}}));
    REQUIRE(folder.text("settings.ini") == "screen=HDMI-2\nscreen_position=1920,0\n");
    REQUIRE_FALSE(folder.hasFile("settings.ini.tmp"));

    const TempFolder interrupted;
    interrupted.write("settings.ini", "screen=DP-1\nscreen_position=0,0\n");
    interrupted.write("settings.ini.tmp", "screen=half-wri");
    REQUIRE(settingsIn(interrupted).save(Screen{.name = "HDMI-2", .position = std::nullopt}));
    REQUIRE(interrupted.text("settings.ini") == "screen=HDMI-2\nscreen_position=\n");
    REQUIRE_FALSE(interrupted.hasFile("settings.ini.tmp"));
}

TEST_CASE("A settings.ini.tmp that is a folder: saving fails with settings.ini's path and the "
          "system's reason, and settings.ini is unchanged",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini", "screen=DP-1\nscreen_position=0,0\n");
    std::filesystem::create_directory(folder.path() / "settings.ini.tmp");
    const auto saved =
        settingsIn(folder).save(Screen{.name = "HDMI-2", .position = Point{.x = 1920, .y = 0}});
    REQUIRE_FALSE(saved.has_value());
    // The system's words differ ("Is a directory" on Linux and macOS), so only their presence is
    // checked.
    const std::string pathPart =
        "could not save settings to " + pathText(folder.path() / "settings.ini") + ": ";
    REQUIRE(saved.error().starts_with(pathPart));
    REQUIRE(saved.error().size() > pathPart.size());
    REQUIRE(folder.text("settings.ini") == "screen=DP-1\nscreen_position=0,0\n");
}

TEST_CASE("A settings.ini that is a folder: no saved screen, and saving fails with its path and "
          "the system's reason",
          "[settings]") {
    const TempFolder folder;
    std::filesystem::create_directory(folder.path() / "settings.ini");
    REQUIRE_FALSE(settingsIn(folder).screen());
    const auto saved =
        settingsIn(folder).save(Screen{.name = "HDMI-2", .position = Point{.x = 0, .y = 0}});
    REQUIRE_FALSE(saved.has_value());
    // The system's words differ ("Is a directory" on Linux and macOS), so only their presence is
    // checked.
    const std::string pathPart =
        "could not save settings to " + pathText(folder.path() / "settings.ini") + ": ";
    REQUIRE(saved.error().starts_with(pathPart));
    REQUIRE(saved.error().size() > pathPart.size());
}

TEST_CASE("When the game's folder is unknown: no saved screen, and saving fails saying so, with "
          "the system's reason in parentheses",
          "[settings]") {
    const SettingsFile settingsFile{std::unexpected{std::string{"no base path"}}};
    REQUIRE_FALSE(settingsFile.screen());
    const auto saved =
        settingsFile.save(Screen{.name = "HDMI-2", .position = Point{.x = 0, .y = 0}});
    REQUIRE_FALSE(saved.has_value());
    REQUIRE(saved.error() ==
            "could not save settings: the game's folder is unknown (no base path)");
}

TEST_CASE("When the game's folder is unknown and the system gives no reason: the error is exactly "
          "as before",
          "[settings]") {
    const SettingsFile settingsFile{std::unexpected{std::string{}}};
    const auto saved =
        settingsFile.save(Screen{.name = "HDMI-2", .position = Point{.x = 0, .y = 0}});
    REQUIRE_FALSE(saved.has_value());
    REQUIRE(saved.error() == "could not save settings: the game's folder is unknown");
}
