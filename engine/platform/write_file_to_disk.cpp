#include "platform/write_file_to_disk.hpp"

#include <SDL3/SDL.h>

#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace wolfen::engine::platform {

namespace {

// Closes an SDL file stream left open by a failure. Closing it can fail too, but the first
// failure's reason is the one reported.
struct SdlStreamCloser {
    void operator()(SDL_IOStream* stream) const {
        static_cast<void>(SDL_CloseIO(stream));
    }
};

// The reason SDL gave for the call that just failed, or nullopt when it gave none.
std::optional<std::string> sdlReason() {
    const std::string_view reason = SDL_GetError();
    if (reason.empty()) {
        return std::nullopt;
    }
    return std::string{reason};
}

} // namespace

std::expected<void, std::optional<std::string>> writeFileToDisk(const std::filesystem::path& path,
                                                                std::string_view text) {
    // Cleared first, so a reason left by an earlier SDL call is never reported as this one's.
    static_cast<void>(SDL_ClearError());
    // The path's own characters (UTF-8), which SDL expects on every system. "wb": SDL never
    // turns "\n" into "\r\n", so the bytes are the same on every system.
    const std::u8string pathText = path.u8string();
    std::unique_ptr<SDL_IOStream, SdlStreamCloser> stream{
        SDL_IOFromFile(std::string(pathText.begin(), pathText.end()).c_str(), "wb")};
    if (stream == nullptr) {
        return std::unexpected{sdlReason()};
    }
    if (SDL_WriteIO(stream.get(), text.data(), text.size()) != text.size() ||
        !SDL_FlushIO(stream.get())) {
        return std::unexpected{sdlReason()};
    }
    // Closed here rather than by the closer, so a failure to close is reported too.
    if (!SDL_CloseIO(stream.release())) {
        return std::unexpected{sdlReason()};
    }
    return {};
}

} // namespace wolfen::engine::platform
