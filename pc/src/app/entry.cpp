// Shadow the Hedgehog PC port: host entry point.
//
// Stage 1 (this file): the native shell the game will run in. It opens the window, finds and
// checks the user's disc, keeps the settings, and lays out the game viewport for the chosen
// aspect ratio. The decompiled game is not linked in yet (see pc/ROADMAP.md); the window shows
// how far the port has got instead.
//
// Usage: ShadowPC.exe [--disc <image.iso | extracted folder>]
//        or drop the disc image onto the window.

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <memory>
#include <string>

#include "app/settings.h"
#include "disc/disc_image.h"
#include "disc/dvd.h"
#include "platform/crash.h"

#ifndef PC_UNITS_TOTAL
#define PC_UNITS_TOTAL 0
#endif
#ifndef PC_UNITS_COMPILING
#define PC_UNITS_COMPILING 0
#endif

namespace {

constexpr const char *kExpectedGameId = "GUPE8P"; // USA Rev 0, the version the decomp matches

struct App {
    pc::Config config;
    std::unique_ptr<pc::Disc> disc;
    std::string discStatus;
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
};

bool LoadDisc(App &app, const std::string &path) {
    std::string error;
    auto disc = pc::Disc::Open(std::filesystem::u8path(path), error);
    if (!disc) {
        app.discStatus = "Could not read " + path + ": " + error;
        return false;
    }
    const std::string id = disc->Header().gameId;
    if (id != kExpectedGameId) {
        app.discStatus = "This disc is " + id + " (" + disc->Header().title +
                         "). The port needs Shadow the Hedgehog, GameCube, USA (" + kExpectedGameId + ").";
        return false;
    }
    app.discStatus = id + "  \"" + disc->Header().title + "\"  rev " +
                     std::to_string(disc->Header().version) + ", " +
                     std::to_string(disc->Entries().size()) + " entries";
    app.disc = std::move(disc);
    pc::PlatformSetDisc(app.disc.get());
    app.config.discPath = path;
    app.config.Save();
    return true;
}

// The rectangle the game image goes in: the whole window for 16:9 output, pillarboxed for the
// original 4:3. "Auto" follows the window, which is what widescreen support will do in game.
SDL_FRect GameViewport(const App &app, int w, int h) {
    float target;
    switch (app.config.aspect) {
    case pc::AspectRatio::Original4x3:
        target = 4.0f / 3.0f;
        break;
    case pc::AspectRatio::Wide16x9:
        target = 16.0f / 9.0f;
        break;
    default:
        target = float(w) / float(h);
        break;
    }
    float vw = float(w), vh = float(h);
    if (vw / vh > target)
        vw = vh * target;
    else
        vh = vw / target;
    return SDL_FRect{(w - vw) * 0.5f, (h - vh) * 0.5f, vw, vh};
}

void DrawText(SDL_Renderer *r, float x, float y, float scale, const std::string &text) {
    SDL_SetRenderScale(r, scale, scale);
    SDL_RenderDebugText(r, x / scale, y / scale, text.c_str());
    SDL_SetRenderScale(r, 1.0f, 1.0f);
}

void Draw(App &app, bool present = true) {
    int w = 0, h = 0;
    SDL_GetRenderOutputSize(app.renderer, &w, &h);
    SDL_SetRenderDrawColor(app.renderer, 0, 0, 0, 255);
    SDL_RenderClear(app.renderer);

    const SDL_FRect vp = GameViewport(app, w, h);
    SDL_SetRenderDrawColor(app.renderer, 24, 10, 12, 255);
    SDL_RenderFillRect(app.renderer, &vp);
    SDL_SetRenderDrawColor(app.renderer, 170, 20, 30, 255);
    SDL_RenderRect(app.renderer, &vp);

    const float scale = SDL_max(1.0f, vp.h / 360.0f);
    const float line = 12.0f * scale;
    float x = vp.x + 16.0f * scale, y = vp.y + 16.0f * scale;
    SDL_SetRenderDrawColor(app.renderer, 255, 255, 255, 255);
    DrawText(app.renderer, x, y, scale * 2.0f, "Shadow the Hedgehog");
    y += line * 2.2f;
    SDL_SetRenderDrawColor(app.renderer, 200, 200, 200, 255);
    DrawText(app.renderer, x, y, scale, "PC port of the GameCube decompilation - host shell (stage 1)");
    y += line * 2.0f;

    SDL_SetRenderDrawColor(app.renderer, 255, 210, 80, 255);
    DrawText(app.renderer, x, y, scale, "Disc");
    y += line;
    SDL_SetRenderDrawColor(app.renderer, 230, 230, 230, 255);
    if (app.discStatus.empty())
        DrawText(app.renderer, x, y, scale, "Drop your GameCube ISO (GUPE8P) or extracted disc folder here.");
    else
        DrawText(app.renderer, x, y, scale, app.discStatus);
    y += line * 2.0f;

    SDL_SetRenderDrawColor(app.renderer, 255, 210, 80, 255);
    DrawText(app.renderer, x, y, scale, "Port");
    y += line;
    SDL_SetRenderDrawColor(app.renderer, 230, 230, 230, 255);
    DrawText(app.renderer, x, y, scale,
             std::to_string(PC_UNITS_COMPILING) + " of " + std::to_string(PC_UNITS_TOTAL) +
                 " decompiled units compile for PC. The game is not linked in yet.");
    y += line * 2.0f;

    SDL_SetRenderDrawColor(app.renderer, 255, 210, 80, 255);
    DrawText(app.renderer, x, y, scale, "Video");
    y += line;
    SDL_SetRenderDrawColor(app.renderer, 230, 230, 230, 255);
    char video[160];
    std::snprintf(video, sizeof(video), "%dx%d  aspect %s (A to change)  viewport %.0fx%.0f  %s", w, h,
                  pc::ToString(app.config.aspect), vp.w, vp.h, app.config.fullscreen ? "fullscreen" : "windowed");
    DrawText(app.renderer, x, y, scale, video);
    y += line * 2.0f;

    SDL_SetRenderDrawColor(app.renderer, 140, 140, 140, 255);
    DrawText(app.renderer, x, y, scale, "Alt+Enter fullscreen   A aspect ratio   Esc quit");

    if (present)
        SDL_RenderPresent(app.renderer);
}

// Renders one frame and writes it to a .bmp file (for checking the build without a person).
bool SaveScreenshot(App &app, const std::string &path) {
    Draw(app, false);
    SDL_Surface *shot = SDL_RenderReadPixels(app.renderer, nullptr);
    if (!shot)
        return false;
    const bool ok = SDL_SaveBMP(shot, path.c_str());
    SDL_DestroySurface(shot);
    return ok;
}

} // namespace

int main(int argc, char **argv) {
    pc::InstallCrashHandler();
    App app;
    app.config.Load();

    std::string discArg;
    bool discInfo = false;
    std::string screenshotPath;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if ((a == "--disc" || a == "-d") && i + 1 < argc)
            discArg = argv[++i];
        else if (a == "--disc-info")
            discInfo = true;
        else if (a == "--screenshot" && i + 1 < argc)
            screenshotPath = argv[++i];
        else if (a == "--help" || a == "-h") {
            std::printf("usage: ShadowPC [--disc <image.iso | extracted disc folder>] [--disc-info] [--screenshot <file.bmp>]\n");
            return 0;
        }
    }

    // --disc-info: check the disc and list what is on it, without opening a window.
    if (discInfo) {
        const std::string path = discArg.empty() ? app.config.discPath : discArg;
        if (path.empty() || !LoadDisc(app, path)) {
            std::printf("%s\n", app.discStatus.empty() ? "no disc given (--disc <path>)" : app.discStatus.c_str());
            return 1;
        }
        std::printf("%s\n", app.discStatus.c_str());
        size_t files = 0, dirs = 0;
        uint64_t bytes = 0;
        for (const pc::DiscEntry &e : app.disc->Entries()) {
            if (e.isDir) {
                dirs++;
            } else {
                files++;
                bytes += e.size;
            }
        }
        std::printf("%zu files in %zu directories, %.1f MB\n", files, dirs, bytes / 1048576.0);
        // The same file through the SDK's DVD functions, as the game will read it.
        {
            unsigned char head[4] = {};
            const long len = pc::PlatformDvdSelfTest("/csdFiles/2P_Ring.gncp", head, 4);
            std::printf("DVD API: DVDOpen + DVDReadPrio(\"/csdFiles/2P_Ring.gncp\") -> %ld bytes, starts %02X %02X %02X %02X %s\n",
                        len, head[0], head[1], head[2], head[3], len > 0 ? "OK" : "FAILED");
        }
        for (const char *probe : {"csdFiles", "sound", "movie", "stg0100"}) {
            const int32_t e = app.disc->FindEntry(probe);
            std::printf("  %-10s %s\n", probe, e >= 0 ? "found" : "-");
        }
        for (size_t i = 1, shown = 0; i < app.disc->Entries().size() && shown < 12; i++) {
            const pc::DiscEntry &e = app.disc->Entries()[i];
            if (!e.isDir && e.path.find("csdFiles/") == 0) {
                uint8_t head[4] = {};
                app.disc->ReadFile(int32_t(i), 0, head, sizeof(head));
                std::printf("  %-48s %8u bytes  starts %02X %02X %02X %02X\n", e.path.c_str(), e.size, head[0],
                            head[1], head[2], head[3]);
                shown++;
            }
        }
        return 0;
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (app.config.fullscreen)
        flags |= SDL_WINDOW_FULLSCREEN;
    if (!SDL_CreateWindowAndRenderer("Shadow the Hedgehog (PC port)", app.config.windowWidth,
                                     app.config.windowHeight, flags, &app.window, &app.renderer)) {
        std::fprintf(stderr, "could not create the window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(app.renderer, app.config.vsync ? 1 : 0);

    if (!discArg.empty())
        LoadDisc(app, discArg);
    else if (!app.config.discPath.empty())
        LoadDisc(app, app.config.discPath);

    if (!screenshotPath.empty()) {
        const bool ok = SaveScreenshot(app, screenshotPath);
        SDL_DestroyRenderer(app.renderer);
        SDL_DestroyWindow(app.window);
        SDL_Quit();
        return ok ? 0 : 1;
    }

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.key == SDLK_ESCAPE)
                    running = false;
                else if (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)) {
                    app.config.fullscreen = !app.config.fullscreen;
                    SDL_SetWindowFullscreen(app.window, app.config.fullscreen);
                    app.config.Save();
                } else if (e.key.key == SDLK_A) {
                    app.config.aspect = pc::AspectRatio((int(app.config.aspect) + 1) % 3);
                    app.config.Save();
                }
                break;
            case SDL_EVENT_DROP_FILE:
                LoadDisc(app, e.drop.data);
                break;
            case SDL_EVENT_WINDOW_RESIZED:
                if (!app.config.fullscreen) {
                    SDL_GetWindowSize(app.window, &app.config.windowWidth, &app.config.windowHeight);
                    app.config.Save();
                }
                break;
            default:
                break;
            }
        }
        Draw(app);
    }

    SDL_DestroyRenderer(app.renderer);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
    return 0;
}
