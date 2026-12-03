#include "path_text.hpp"
#include "settings_save_error.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <system_error>

using wolfen::game::settingsSaveError;
using wolfen::tests::pathText;

TEST_CASE("A failed save with no reason from the system: exactly the path, as before",
          "[settings]") {
    const std::filesystem::path path = std::filesystem::path{"game"} / "settings.ini";
    REQUIRE(settingsSaveError(path, std::error_code{}) ==
            "could not save settings to " + pathText(path));
}

TEST_CASE("A failed save with a reason from the system: the path, then the system's reason",
          "[settings]") {
    const std::filesystem::path path = std::filesystem::path{"game"} / "settings.ini";
    const std::error_code reason = std::make_error_code(std::errc::permission_denied);
    REQUIRE(settingsSaveError(path, reason) ==
            "could not save settings to " + pathText(path) + ": " + reason.message());
}
