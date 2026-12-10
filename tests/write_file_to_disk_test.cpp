#include "platform/write_file_to_disk.hpp"
#include "temp_folder.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>

using wolfen::engine::platform::writeFileToDisk;
using wolfen::tests::TempFolder;

namespace {

// The file's bytes exactly as they are on disk, with no line-ending translation.
std::string bytesOf(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

} // namespace

TEST_CASE("Writing a file to disk writes exactly the given bytes, with \\n line endings on every "
          "system, in place of what was there",
          "[settings]") {
    const TempFolder folder;
    folder.write("settings.ini.tmp", "a much longer old text that was there before\r\n");
    const std::filesystem::path path = folder.path() / "settings.ini.tmp";
    REQUIRE(writeFileToDisk(path, "screen=HDMI-2\nscreen_position=1920,0\n"));
    REQUIRE(bytesOf(path) == "screen=HDMI-2\nscreen_position=1920,0\n");
}

TEST_CASE("Writing a file to disk where a folder is in the way fails, with the system's reason",
          "[settings]") {
    const TempFolder folder;
    const std::filesystem::path path = folder.path() / "settings.ini.tmp";
    std::filesystem::create_directory(path);
    const auto written = writeFileToDisk(path, "screen=HDMI-2\nscreen_position=1920,0\n");
    REQUIRE_FALSE(written.has_value());
    // The system's words differ from one system to another, so only their presence is checked.
    REQUIRE(written.error().has_value());
    REQUIRE_FALSE(written.error().value_or("").empty());
    REQUIRE(std::filesystem::is_directory(path));
}
