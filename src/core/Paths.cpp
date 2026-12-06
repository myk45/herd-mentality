#include "core/Paths.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <SDL.h>

#include "core/Log.h"

namespace hm {
namespace {
std::filesystem::path g_assetRoot;

bool looksLikeAssetRoot(const std::filesystem::path& p) {
    std::error_code ec;
    return std::filesystem::is_directory(p / "models", ec) && std::filesystem::is_directory(p / "shaders", ec);
}
}  // namespace

void Paths::init(const char* /*argv0*/) {
    std::vector<std::filesystem::path> candidates;
    if (const char* env = std::getenv("HM_ASSET_DIR")) candidates.emplace_back(env);
    if (char* base = SDL_GetBasePath()) {
        candidates.emplace_back(std::filesystem::path(base) / "assets");
        SDL_free(base);
    }
    candidates.emplace_back(HM_SOURCE_ASSET_DIR);

    for (const auto& c : candidates) {
        if (looksLikeAssetRoot(c)) {
            g_assetRoot = c;
            log::info("assets: {}", g_assetRoot.string());
            return;
        }
    }
    throw std::runtime_error("could not locate the assets directory (set HM_ASSET_DIR)");
}

const std::filesystem::path& Paths::assetRoot() { return g_assetRoot; }

std::string readTextFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open " + path.string());
    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

}  // namespace hm
