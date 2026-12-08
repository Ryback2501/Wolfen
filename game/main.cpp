#include "app/sdl_bgfx_system.hpp"
#include "console.hpp"
#include "launcher.hpp"
#include "platform/game_folder.hpp"
#include "settings_file.hpp"

#include <iostream>

using wolfen::engine::app::SdlBgfxSystem;
using wolfen::engine::platform::GameFolder;
using wolfen::game::Console;
using wolfen::game::Launcher;
using wolfen::game::SettingsFile;

int main(int argc, char* argv[]) {
    SdlBgfxSystem graphicsSystem;
    const GameFolder gameFolder;
    Launcher launcher{Console{.output = std::cout, .errorOutput = std::cerr}, graphicsSystem,
                      SettingsFile{gameFolder.path()}};
    return launcher.run(argc, argv);
}
