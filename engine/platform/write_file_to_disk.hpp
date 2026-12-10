#ifndef WOLFEN_ENGINE_PLATFORM_WRITE_FILE_TO_DISK_HPP
#define WOLFEN_ENGINE_PLATFORM_WRITE_FILE_TO_DISK_HPP

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace wolfen::engine::platform {

// Writes the text to the file at this path, byte for byte, in place of what was there, and forces
// its contents to disk before returning. The folder's entry for the file is not forced, so a file
// created here can still be missing after a power cut, but never there and empty. On failure, the
// system's reason, or nullopt when it gave none.
[[nodiscard]] std::expected<void, std::optional<std::string>>
writeFileToDisk(const std::filesystem::path& path, std::string_view text);

} // namespace wolfen::engine::platform

#endif // WOLFEN_ENGINE_PLATFORM_WRITE_FILE_TO_DISK_HPP
