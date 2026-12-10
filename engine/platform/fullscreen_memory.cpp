#include "platform/fullscreen_memory.hpp"

#include "core/size.hpp"

namespace wolfen::engine::platform {

void FullscreenMemory::openedInFullscreen(Size firstWindowedSize) noexcept {
    firstWindowedSize_ = firstWindowedSize;
}

void FullscreenMemory::enteredFullscreen(const WindowedPlacement& placement) noexcept {
    windowedPlacement_ = placement;
}

void FullscreenMemory::leftFullscreen() noexcept {
    firstWindowedSize_.reset();
    windowedPlacement_.reset();
}

FullscreenMemory::WayBack FullscreenMemory::wayBack() const noexcept {
    // A placement saved by F11 is newer than the size the window opened with.
    if (windowedPlacement_) {
        if (windowedPlacement_->isMaximized) {
            return MaximizeAgain{};
        }
        return BackToPlace{.position = windowedPlacement_->position,
                           .size = windowedPlacement_->size};
    }
    if (firstWindowedSize_) {
        return FirstSizeCentred{.size = *firstWindowedSize_};
    }
    return NothingToRestore{};
}

} // namespace wolfen::engine::platform
