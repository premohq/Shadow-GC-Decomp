#include "app/settings.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace pc {
namespace fs = std::filesystem;

const char *ToString(AspectRatio a) {
    switch (a) {
    case AspectRatio::Wide16x9:
        return "16:9";
    case AspectRatio::Original4x3:
        return "4:3";
    default:
        return "auto";
    }
}

static AspectRatio ParseAspect(const std::string &s) {
    if (s == "16:9")
        return AspectRatio::Wide16x9;
    if (s == "4:3")
        return AspectRatio::Original4x3;
    return AspectRatio::Auto;
}

fs::path Config::Directory() {
    if (const char *appData = std::getenv("APPDATA"))
        return fs::u8path(appData) / "ShadowPC";
    return fs::current_path();
}

void Config::Load() {
    std::ifstream f(File());
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[')
            continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        auto trim = [](std::string s) {
            const size_t a = s.find_first_not_of(" \t\r");
            const size_t b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        if (key == "disc")
            discPath = value;
        else if (key == "window_width")
            windowWidth = std::atoi(value.c_str());
        else if (key == "window_height")
            windowHeight = std::atoi(value.c_str());
        else if (key == "fullscreen")
            fullscreen = value == "true";
        else if (key == "aspect_ratio")
            aspect = ParseAspect(value);
        else if (key == "resolution_scale")
            resolutionScale = float(std::atof(value.c_str()));
        else if (key == "vsync")
            vsync = value != "false";
    }
    if (windowWidth < 320)
        windowWidth = 1280;
    if (windowHeight < 240)
        windowHeight = 720;
    if (resolutionScale < 0.25f || resolutionScale > 8.0f)
        resolutionScale = 1.0f;
}

void Config::Save() const {
    std::error_code ec;
    fs::create_directories(Directory(), ec);
    std::ofstream f(File());
    f << "# Shadow the Hedgehog PC port settings\n"
      << "[game]\n"
      << "disc = " << discPath << "\n"
      << "[video]\n"
      << "window_width = " << windowWidth << "\n"
      << "window_height = " << windowHeight << "\n"
      << "fullscreen = " << (fullscreen ? "true" : "false") << "\n"
      << "aspect_ratio = " << ToString(aspect) << "\n"
      << "resolution_scale = " << resolutionScale << "\n"
      << "vsync = " << (vsync ? "true" : "false") << "\n";
}

} // namespace pc
