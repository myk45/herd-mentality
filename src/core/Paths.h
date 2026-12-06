#pragma once

#include <filesystem>
#include <string>

namespace hm {

/// Locates the asset directory: $HM_ASSET_DIR, then ./assets next to the executable,
/// then the source tree the binary was built from.
class Paths {
public:
    static void init(const char* argv0);
    static const std::filesystem::path& assetRoot();
    static std::filesystem::path asset(const std::string& relative) { return assetRoot() / relative; }
};

std::string readTextFile(const std::filesystem::path& path);

}  // namespace hm
