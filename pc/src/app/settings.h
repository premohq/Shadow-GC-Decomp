// User settings of the PC port, kept in %APPDATA%\ShadowPC\config.ini.
// These are the hooks the enhancement options (resolution, aspect ratio, HUD scale) attach to
// once the game runs; for now the host reads and writes them.
#pragma once

#include <filesystem>
#include <string>

namespace pc {

enum class AspectRatio { Auto, Wide16x9, Original4x3 };

struct Config {
    std::string discPath;      // disc image or extracted disc folder
    int windowWidth = 1280;
    int windowHeight = 720;
    bool fullscreen = false;
    AspectRatio aspect = AspectRatio::Auto;
    float resolutionScale = 1.0f; // render scale relative to the window (1 = native)
    bool vsync = true;

    static std::filesystem::path Directory();
    static std::filesystem::path File() { return Directory() / "config.ini"; }

    void Load();
    void Save() const;
};

const char *ToString(AspectRatio a);

} // namespace pc
