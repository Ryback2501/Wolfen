#include "app/sdl_bgfx_system.hpp"
#include "launcher.hpp"
#include "platform/game_folder.hpp"
#include "settings_file.hpp"

#include <iostream>

using wolfen::engine::app::SdlBgfxSystem;
using wolfen::engine::platform::GameFolder;
using wolfen::game::Launcher;
using wolfen::game::SettingsFile;

int main(int argc, char* argv[]) {
    SdlBgfxSystem graphicsSystem;
    const GameFolder gameFolder;
    const SettingsFile settingsFile{gameFolder.path()};
    Launcher launcher{std::cout, std::cerr, graphicsSystem, settingsFile};
    return launcher.run(argc, argv);
}
