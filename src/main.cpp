// Herd Mentality — a corgi's race to pen the farm animals before the storm.

#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>

#include <SDL.h>

#include "core/Log.h"
#include "core/Paths.h"
#include "game/Game.h"

namespace {

void printUsage() {
    std::puts(
        "Usage: herd_mentality [options]\n"
        "  --width N --height N     window size (default 1600x900)\n"
        "  --fullscreen             start fullscreen\n"
        "  --no-vsync               uncap the frame rate\n"
        "  --msaa N                 multisample count (default 0; FXAA is used)\n"
        "  --mute                   no audio\n"
        "  --day N                  start on day N (skips the title)\n"
        "  --skip-title             start playing immediately\n"
        "  --progress P             jump to fraction P (0..1) of the day\n"
        "  --autopilot              let the herding AI play\n"
        "  --seed N                 deterministic animal placement\n"
        "  --benchmark SECONDS      run the autopilot uncapped and report FPS\n"
        "  --screenshot FILE        save a PNG after --screenshot-delay seconds and exit\n"
        "  --screenshot-delay S     (default 4)\n"
        "  --time-scale S           simulation speed multiplier (testing)\n"
        "  --theme NAME             classic | indian | french | japanese\n"
        "  --night                  moonlit night mode\n"
        "  --fast                   fast graphics (no ray-marched effects)\n"
        "  --ui-scale S             UI scale (default: automatic)\n");
}

hm::GameOptions parseArgs(int argc, char** argv) {
    hm::GameOptions o;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const auto next = [&]() -> const char* {
            if (i + 1 >= argc) {
                hm::log::error("missing value for {}", arg);
                std::exit(2);
            }
            return argv[++i];
        };
        if (arg == "--width") o.window.width = std::atoi(next());
        else if (arg == "--height") o.window.height = std::atoi(next());
        else if (arg == "--fullscreen") o.window.fullscreen = true;
        else if (arg == "--no-vsync") o.window.vsync = false;
        else if (arg == "--msaa") o.window.msaaSamples = std::atoi(next());
        else if (arg == "--mute") o.mute = true;
        else if (arg == "--day") { o.startDay = std::max(1, std::atoi(next())); o.skipTitle = true; }
        else if (arg == "--skip-title") o.skipTitle = true;
        else if (arg == "--progress") { o.startProgress = static_cast<float>(std::atof(next())); o.skipTitle = true; }
        else if (arg == "--autopilot") o.autopilot = true;
        else if (arg == "--seed") o.seed = std::strtoull(next(), nullptr, 10);
        else if (arg == "--benchmark") o.benchmarkSeconds = static_cast<float>(std::atof(next()));
        else if (arg == "--screenshot") o.screenshotPath = next();
        else if (arg == "--time-scale") o.timeScale = std::max(0.1f, static_cast<float>(std::atof(next())));
        else if (arg == "--screenshot-delay") o.screenshotDelay = static_cast<float>(std::atof(next()));
        else if (arg == "--theme") {
            const std::string_view t = next();
            o.theme = t == "indian" ? hm::ThemeId::Indian
                      : t == "french" ? hm::ThemeId::French
                      : t == "japanese" ? hm::ThemeId::Japanese
                                        : hm::ThemeId::Classic;
        }
        else if (arg == "--night") o.night = true;
        else if (arg == "--fast") o.rayTracing = false;
        else if (arg == "--ui-scale") o.uiScale = static_cast<float>(std::atof(next()));
        else if (arg == "--help" || arg == "-h") { printUsage(); std::exit(0); }
        else { hm::log::warn("unknown option {}", arg); }
    }
    return o;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const hm::GameOptions options = parseArgs(argc, argv);
        if (SDL_Init(0) != 0) throw std::runtime_error(SDL_GetError());
        hm::Assets::init();
        int code = 0;
        {
            hm::Game game(options);
            code = game.run();
        }
        SDL_Quit();
        return code;
    } catch (const std::exception& e) {
        hm::log::error("fatal: {}", e.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Herd Mentality", e.what(), nullptr);
        return 1;
    }
}
