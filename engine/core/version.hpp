#ifndef WOLFEN_ENGINE_CORE_VERSION_HPP
#define WOLFEN_ENGINE_CORE_VERSION_HPP

#include <string_view>

namespace wolfen::engine {

// The project version, exactly as written in the VERSION file (for example "v0.0.1").
class Version {
  public:
    // The version this build was made from.
    static Version current();

    [[nodiscard]] std::string_view text() const noexcept;

  private:
    explicit Version(std::string_view text);

    std::string_view text_;
};

} // namespace wolfen::engine

#endif // WOLFEN_ENGINE_CORE_VERSION_HPP
