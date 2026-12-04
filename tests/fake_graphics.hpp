#ifndef WOLFEN_TESTS_FAKE_GRAPHICS_HPP
#define WOLFEN_TESTS_FAKE_GRAPHICS_HPP

#include "app/graphics_system.hpp"
#include "core/colour.hpp"
#include "core/size.hpp"
#include "core/startup_error.hpp"
#include "platform/screen.hpp"
#include "platform/window.hpp"
#include "render/graphics_api_name.hpp"
#include "render/renderer.hpp"

#include <algorithm>
#include <deque>
#include <expected>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace wolfen::tests {

// What happened to the fake window and renderer, for the tests to check. It outlives them.
struct GraphicsRecord {
    std::vector<std::string> steps; // "open window", "start renderer", "close renderer", ...
    engine::platform::Window::Request windowRequest; // as asked for by the last openWindow()
    std::vector<std::string> titles;
    std::vector<engine::Colour> frameColours;
    std::vector<engine::Size> resizedPixelSizes;
    // As asked of the last startRenderer().
    std::optional<engine::render::GraphicsApi> requestedGraphicsApi;
    // Every startCpuRenderer() call, in order.
    std::vector<engine::render::GraphicsApi> triedCpuGraphicsApis;
    int waitCount{};                    // how many times the game slept until the window had events
    int fullscreenSwitchCount{};        // how many times the game switched fullscreen on or off
    std::string outputWhenWindowOpened; // what the game had printed when it opened the window
};

// A window that needs no screen: it hands out the events it was given, one batch per poll, and asks
// to close once they run out so a test can never loop forever. It has no native handle, and reports
// the screen and video driver it was given, if any.
class FakeWindow final : public engine::platform::Window {
  public:
    // What the fake window hands out and reports.
    struct Setup {
        std::deque<std::vector<engine::platform::Window::Event>> events; // one batch per poll
        engine::Size pixelSize;                                          // when the window opens
        engine::Size sizeAfterResize;                   // from the first Resized event on
        std::optional<engine::platform::Screen> screen; // nullopt when the system cannot say
        std::optional<std::string> videoDriver;         // nullopt when the system names none
    };

    FakeWindow(GraphicsRecord& record, Setup setup)
        : record_{&record}, events_{std::move(setup.events)}, pixelSize_{setup.pixelSize},
          sizeAfterResize_{setup.sizeAfterResize}, screen_{std::move(setup.screen)},
          videoDriver_{std::move(setup.videoDriver)} {}
    FakeWindow(const FakeWindow&) = delete;
    FakeWindow& operator=(const FakeWindow&) = delete;
    FakeWindow(FakeWindow&&) = delete;
    FakeWindow& operator=(FakeWindow&&) = delete;
    ~FakeWindow() override {
        record_->steps.emplace_back("close window");
    }

    std::vector<engine::platform::Window::Event> pollEvents() override {
        if (events_.empty()) {
            return {engine::platform::Window::Event::CloseRequested};
        }
        auto batch = std::move(events_.front());
        events_.pop_front();
        for (const auto event : batch) {
            if (event == engine::platform::Window::Event::Resized) {
                pixelSize_ = sizeAfterResize_;
            }
        }
        return batch;
    }
    std::vector<engine::platform::Window::Event> waitEvents() override {
        ++record_->waitCount;
        return pollEvents();
    }
    [[nodiscard]] engine::Size pixelSize() const override {
        return pixelSize_;
    }
    void setTitle(std::string_view title) override {
        record_->titles.emplace_back(title);
    }
    void switchFullscreen() override {
        ++record_->fullscreenSwitchCount;
    }
    [[nodiscard]] std::optional<engine::platform::Screen> screen() const override {
        return screen_;
    }
    [[nodiscard]] engine::platform::Window::NativeHandles nativeHandles() const override {
        return {.videoDriver = videoDriver_};
    }

  private:
    GraphicsRecord* record_;
    std::deque<std::vector<engine::platform::Window::Event>> events_;
    engine::Size pixelSize_;
    engine::Size sizeAfterResize_;
    std::optional<engine::platform::Screen> screen_;
    std::optional<std::string> videoDriver_;
};

// A renderer that draws nothing and records every frame.
class FakeRenderer final : public engine::render::Renderer {
  public:
    // What the fake renderer reports, and what it does at every frame.
    struct Behaviour {
        std::string displayName;
        bool drawsWithCpu{};
        std::function<void()> duringFrame; // when set, called at every frame (a test may throw)
    };

    FakeRenderer(GraphicsRecord& record, Behaviour behaviour)
        : record_{&record}, behaviour_{std::move(behaviour)} {}
    FakeRenderer(const FakeRenderer&) = delete;
    FakeRenderer& operator=(const FakeRenderer&) = delete;
    FakeRenderer(FakeRenderer&&) = delete;
    FakeRenderer& operator=(FakeRenderer&&) = delete;
    ~FakeRenderer() override {
        record_->steps.emplace_back("close renderer");
    }

    [[nodiscard]] std::string_view displayName() const override {
        return behaviour_.displayName;
    }
    [[nodiscard]] bool drawsWithCpu() const override {
        return behaviour_.drawsWithCpu;
    }
    void resize(engine::Size pixelSize) override {
        record_->resizedPixelSizes.push_back(pixelSize);
    }
    void drawFrame(engine::Colour backgroundColour) override {
        record_->frameColours.push_back(backgroundColour);
        if (behaviour_.duringFrame) {
            behaviour_.duringFrame();
        }
    }

  private:
    GraphicsRecord* record_;
    Behaviour behaviour_;
};

// A graphics system with no screen. Each test sets what it should do, then runs the game with it.
class FakeGraphicsSystem final : public engine::app::GraphicsSystem {
  public:
    GraphicsRecord record;
    std::deque<std::vector<engine::platform::Window::Event>> events; // one batch per poll
    engine::Size pixelSize{.width = 1280, .height = 720};            // when the window opens
    engine::Size sizeAfterResize{.width = 1280, .height = 720}; // from the first Resized event on
    std::string rendererDisplayName{"Fake"};
    bool rendererDrawsWithCpu{false}; // whether startRenderer() ends up on a CPU device
    // The graphics APIs that can start on a CPU device; startCpuRenderer() fails for the others.
    std::vector<engine::render::GraphicsApi> cpuGraphicsApis;
    // Why startCpuRenderer() fails for a graphics API that cannot start on a CPU device; one not
    // listed here fails with no reason, as when bgfx only says it did not start.
    std::map<engine::render::GraphicsApi, std::string> cpuFailureReasons;
    // The screen the window is on, as the system knows it; nullopt when the system cannot say.
    std::optional<engine::platform::Screen> screen{
        engine::platform::Screen{.name = "Fake screen", .position = std::nullopt}};
    std::optional<std::string> windowFailure; // when set, openWindow() fails with it
    // When set, startRenderer() fails with it.
    std::optional<engine::render::Renderer::StartFailure> rendererFailure;
    std::vector<engine::render::GraphicsApi> availableGraphicsApisOnThisComputer{
        engine::render::GraphicsApi::Vulkan, engine::render::GraphicsApi::OpenGL};
    const std::ostringstream* watchedOutput{}; // when set, recorded when the window opens
    std::function<void()> duringFrame;         // when set, the renderer calls it at every frame

    [[nodiscard]] std::vector<engine::render::GraphicsApi> availableGraphicsApis() const override {
        return availableGraphicsApisOnThisComputer;
    }

    std::unique_ptr<engine::platform::Window>
    openWindow(const engine::platform::Window::Request& request) override {
        record.steps.emplace_back("open window");
        record.windowRequest = request;
        if (watchedOutput != nullptr) {
            record.outputWhenWindowOpened = watchedOutput->str();
        }
        if (windowFailure) {
            throw engine::StartupError{*windowFailure};
        }
        return std::make_unique<FakeWindow>(record,
                                            FakeWindow::Setup{.events = std::move(events),
                                                              .pixelSize = pixelSize,
                                                              .sizeAfterResize = sizeAfterResize,
                                                              .screen = screen,
                                                              .videoDriver = std::nullopt});
    }

    std::expected<std::unique_ptr<engine::render::Renderer>, engine::render::Renderer::StartFailure>
    startRenderer(engine::platform::Window& /*window*/,
                  std::optional<engine::render::GraphicsApi> graphicsApi) override {
        record.requestedGraphicsApi = graphicsApi;
        record.steps.emplace_back("start renderer");
        if (rendererFailure) {
            return std::unexpected{*rendererFailure};
        }
        return std::make_unique<FakeRenderer>(
            record, FakeRenderer::Behaviour{.displayName = rendererDisplayName,
                                            .drawsWithCpu = rendererDrawsWithCpu,
                                            .duringFrame = duringFrame});
    }

    std::expected<std::unique_ptr<engine::render::Renderer>, engine::render::Renderer::StartFailure>
    startCpuRenderer(engine::platform::Window& /*window*/,
                     engine::render::GraphicsApi graphicsApi) override {
        record.steps.emplace_back("start CPU renderer");
        record.triedCpuGraphicsApis.push_back(graphicsApi);
        if (std::ranges::find(cpuGraphicsApis, graphicsApi) == cpuGraphicsApis.end()) {
            const auto reason = cpuFailureReasons.find(graphicsApi);
            return std::unexpected{engine::render::Renderer::StartFailure{
                .reason = reason == cpuFailureReasons.end()
                              ? std::nullopt
                              : std::optional<std::string>{reason->second}}};
        }
        return std::make_unique<FakeRenderer>(
            record,
            FakeRenderer::Behaviour{
                .displayName =
                    std::string{engine::render::GraphicsApiName::displayName(graphicsApi, "")},
                .drawsWithCpu = true,
                .duringFrame = duringFrame});
    }
};

} // namespace wolfen::tests

#endif // WOLFEN_TESTS_FAKE_GRAPHICS_HPP
