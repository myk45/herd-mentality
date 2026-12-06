#include "game/Theme.h"

namespace hm {
namespace {

glm::vec3 hex(std::uint32_t rgb) {
    return {static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
            static_cast<float>(rgb & 0xFF) / 255.0f};
}
glm::vec4 hex4(std::uint32_t rgb) { return glm::vec4(hex(rgb), 1.0f); }

std::array<Theme, kThemeCount> buildThemes() {
    std::array<Theme, kThemeCount> t{};

    t[0] = Theme{
        ThemeId::Classic, "CLASSIC FARM", "Red barns and rolling meadows",
        "barn", "windmill", 0.6f, "coop", "fence", "lantern_classic", 2.0f, "cow", "pumpkin",
        {{"tree_oak", 0.65f}, {"tree_pine", 0.35f}},
        {{"tree_pine", 0.55f}, {"tree_oak", 0.45f}},
        {{"haybale", {4.6f, -31.0f}, 0.3f, 1.0f, 0.65f}, {"haybale", {5.0f, -33.4f}, 1.2f, 1.0f, 0.65f},
         {"haybale", {-4.8f, -31.5f}, 2.0f, 1.0f, 0.65f}},
        {hex(0x549432), hex(0x78b044), hex(0x99b34d), hex(0x40782f), hex(0x5c8c38), hex(0xa8855a), hex(0x94734d),
         hex(0x6b4d30), hex(0x5c4029), hex(0xcab47f), hex(0x56663f)},
        {hex4(0xffffff), hex4(0xffd940), hex4(0xd973f2), hex4(0xff7373), hex4(0x80b3ff)},
        {2.4f, 1.35f, 0.55f}, MusicStyle::Classic};

    t[1] = Theme{
        ThemeId::Indian, "INDIAN VILLAGE", "Palm groves, mud houses and marigolds",
        "house_indian", "well_indian", 0.9f, "coop_indian", "fence_bamboo", "lamp_indian", 2.1f, "cow_zebu", "pot",
        {{"palm", 0.55f}, {"banyan", 0.45f}},
        {{"palm", 0.5f}, {"banyan", 0.25f}, {"tree_oak", 0.25f}},
        {{"haystack", {4.8f, -31.0f}, 0.0f, 1.0f, 1.0f}, {"haystack", {-5.0f, -31.8f}, 0.0f, 0.85f, 0.85f},
         {"cart", {6.0f, -26.0f}, 0.6f, 1.0f, 1.0f}, {"shrine", {-14.0f, -12.0f}, 0.4f, 1.0f, 1.1f}},
        {hex(0x6a9a35), hex(0x8fae45), hex(0xb9ad55), hex(0x4f7d2e), hex(0x739437), hex(0xa36a48), hex(0x93603f),
         hex(0x6e4a2c), hex(0x5e3d24), hex(0xd9b27a), hex(0x5d6a3a)},
        {hex4(0xff9a1f), hex4(0xffc72c), hex4(0xff6a3d), hex4(0xffffff), hex4(0xe8487f)},
        {2.6f, 1.25f, 0.4f}, MusicStyle::Indian};

    t[2] = Theme{
        ThemeId::French, "FRENCH COUNTRYSIDE", "Lavender, stone walls and cypress",
        "farmhouse_french", "windmill_stone", 0.5f, "coop", "fence_stone", "lamp_french", 2.4f, "cow", "lavender",
        {{"cypress", 0.6f}, {"olive", 0.4f}},
        {{"cypress", 0.4f}, {"olive", 0.35f}, {"tree_oak", 0.25f}},
        {{"barrel", {4.6f, -31.0f}, 0.0f, 1.0f, 0.5f}, {"barrel", {5.4f, -31.6f}, 0.7f, 1.0f, 0.5f},
         {"barrel", {-4.8f, -31.4f}, 0.2f, 1.0f, 0.5f}, {"lavender", {-18.0f, 30.0f}, 0.0f, 1.2f, 0.0f},
         {"lavender", {-20.0f, 30.0f}, 0.0f, 1.2f, 0.0f}, {"lavender", {-22.0f, 30.0f}, 0.0f, 1.2f, 0.0f}},
        {hex(0x7a9a45), hex(0x9cb25a), hex(0xc4b768), hex(0x5f7e3a), hex(0x7d9446), hex(0xbfae8a), hex(0xb0a07c),
         hex(0x7a5b3b), hex(0x6a4c30), hex(0xe2d3a8), hex(0x667044)},
        {hex4(0x9b7fe0), hex4(0xd8343a), hex4(0xffd23f), hex4(0xffffff), hex4(0xb06fd8)},
        {2.2f, 1.5f, 0.75f}, MusicStyle::French};

    t[3] = Theme{
        ThemeId::Japanese, "JAPANESE VILLAGE", "Cherry blossoms, bamboo and stone lanterns",
        "minka", "pagoda", 0.0f, "coop", "fence_bamboo_jp", "toro", 1.15f, "cow", "bamboo",
        {{"sakura", 0.55f}, {"pine_japanese", 0.45f}},
        {{"pine_japanese", 0.4f}, {"sakura", 0.3f}, {"bamboo", 0.3f}},
        {{"torii", {0.0f, 30.0f}, 0.0f, 1.0f, 0.0f}, {"bamboo", {-6.0f, -30.0f}, 0.0f, 1.2f, 0.6f},
         {"bamboo", {6.5f, -29.0f}, 1.0f, 1.0f, 0.6f}},
        {hex(0x5f9a45), hex(0x7fb255), hex(0x9fb560), hex(0x3f7a3c), hex(0x5a8e45), hex(0xb5ad9c), hex(0xa69e8c),
         hex(0x6a5038), hex(0x5a4430), hex(0xd6c8a4), hex(0x4f6a48)},
        {hex4(0xffb7d0), hex4(0xffffff), hex4(0xff8fb3), hex4(0xc4a0ff), hex4(0xfff09a)},
        {2.3f, 1.4f, 0.65f}, MusicStyle::Japanese};
    return t;
}

}  // namespace

const Theme& theme(ThemeId id) {
    static const std::array<Theme, kThemeCount> kThemes = buildThemes();
    return kThemes[static_cast<std::size_t>(id)];
}

ThemeId nextTheme(ThemeId id, int step) {
    const int n = static_cast<int>(kThemeCount);
    return static_cast<ThemeId>(((static_cast<int>(id) + step) % n + n) % n);
}

}  // namespace hm
