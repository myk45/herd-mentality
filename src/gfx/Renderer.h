#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "gfx/Camera.h"
#include "gfx/Mesh.h"
#include "gfx/Model.h"
#include "gfx/RenderTarget.h"
#include "gfx/Shader.h"

namespace hm {

class PostProcess;

/// Per-instance GPU data (matches attrib::kInstanceModel / kInstanceTint).
struct InstanceData {
    glm::mat4 model{1.0f};
    glm::vec4 tint{1.0f};
};

/// How a batch is drawn. Combine with bitwise OR.
namespace draw {
inline constexpr std::uint32_t kDefault = 0;
inline constexpr std::uint32_t kNoShadow = 1u << 0;    // skip the shadow pass
inline constexpr std::uint32_t kGrassWind = 1u << 1;   // strong height-based sway (grass, flowers)
inline constexpr std::uint32_t kFoliageWind = 1u << 2; // gentle sway (trees)
inline constexpr std::uint32_t kWater = 1u << 3;       // ray-traced reflective water surface
}  // namespace draw

/// Quality knobs. `rayTracing` enables the ray-marched effects: screen-space ray-traced
/// water reflections, ray-marched ambient occlusion and volumetric light shafts.
struct GraphicsSettings {
    bool rayTracing = true;
    bool bloom = true;
    bool fxaa = true;
    int shadowMapSize = 2048;
    float renderScale = 1.0f;
    int maxPointLights = 16;
    float grassDensity = 1.0f;

    static GraphicsSettings high();
    static GraphicsSettings low();
};

struct PointLight {
    glm::vec3 position{0.0f};
    float radius = 8.0f;
    glm::vec3 color{1.0f};  // linear, may exceed 1
};

/// Everything about the sky and light for one frame (all colours linear).
struct Environment {
    glm::vec3 sunDirection{0.4f, 0.8f, 0.3f};  // toward the key light (the moon at night)
    glm::vec3 sunColor{1.0f};
    glm::vec3 skyAmbient{0.35f, 0.42f, 0.55f};
    glm::vec3 groundAmbient{0.2f, 0.18f, 0.12f};
    glm::vec3 zenithColor{0.25f, 0.45f, 0.85f};
    glm::vec3 horizonColor{0.7f, 0.8f, 0.9f};
    glm::vec3 cloudColor{1.0f};
    float fogDensity = 0.008f;
    float cloudCover = 0.3f;    // 0 clear .. 1 overcast
    float storm = 0.0f;         // 0..1
    float flash = 0.0f;         // lightning flash intensity
    float wind = 0.3f;          // grass sway amplitude
    float time = 0.0f;
    float night = 0.0f;         // 0 day .. 1 night: stars, moon disc
    float emissive = 0.0f;      // how strongly lanterns/windows glow
    float exposure = 1.0f;
    float volumetric = 0.02f;   // light-shaft scattering density
};

struct RenderStats {
    int drawCalls = 0;
    int instances = 0;
    int lights = 0;
};

/// HDR forward renderer: batches instanced draws by (mesh, flags), renders a sun shadow
/// map, then sky + opaque scene + ray-traced water into an HDR target. Particles may be
/// drawn into that target before `present()` runs post-processing to the screen.
class Renderer {
public:
    explicit Renderer(const GraphicsSettings& settings);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void applySettings(const GraphicsSettings& settings);
    const GraphicsSettings& settings() const { return settings_; }

    void beginFrame(const Camera& camera, const Environment& env, glm::ivec2 viewport, glm::vec3 shadowFocus);
    void addLight(const PointLight& light);

    void submit(const Mesh& mesh, const glm::mat4& model, const glm::vec4& tint = glm::vec4(1.0f),
                std::uint32_t flags = draw::kDefault);
    /// Submits every part; `pose` (optional) holds one local animation transform per part.
    void submitModel(const Model& model, const glm::mat4& world, std::span<const glm::mat4> pose = {},
                     const glm::vec4& tint = glm::vec4(1.0f), std::uint32_t flags = draw::kDefault);

    /// Uploads instances once; drawn every frame until clearStatic().
    void addStatic(const Mesh& mesh, std::span<const InstanceData> instances, std::uint32_t flags = draw::kDefault);
    void addStaticModel(const Model& model, std::span<const glm::mat4> worlds, const glm::vec4& tint = glm::vec4(1.0f),
                        std::uint32_t flags = draw::kDefault);
    void clearStatic();

    /// Shadow pass, then the scene into the HDR target (left bound for particles).
    void renderScene();
    /// Post-processing (ray-marched AO + volumetrics, bloom, tone mapping, FXAA) to the screen.
    void present();

    const RenderStats& stats() const { return stats_; }

private:
    struct Batch {
        const Mesh* mesh = nullptr;
        std::uint32_t flags = 0;
        std::vector<InstanceData> instances;
        std::size_t firstInstance = 0;
    };
    struct StaticBatch {
        const Mesh* mesh = nullptr;
        std::uint32_t flags = 0;
        GLuint buffer = 0;
        GLsizei count = 0;
    };
    struct BatchKey {
        const Mesh* mesh;
        std::uint32_t flags;
        bool operator==(const BatchKey&) const = default;
    };
    struct BatchKeyHash {
        std::size_t operator()(const BatchKey& k) const {
            return std::hash<const void*>()(k.mesh) ^ (static_cast<std::size_t>(k.flags) * 0x9E3779B97F4A7C15ull);
        }
    };

    void createShadowMap();
    void ensureTargets();
    void uploadDynamic();
    void renderShadowPass();
    void renderSky();
    void renderOpaque();
    void renderWater();
    void drawInstanced(const Mesh& mesh, GLuint buffer, std::size_t firstInstance, GLsizei count);
    void setFrameUniforms(Shader& shader);
    template <typename Fn>
    void forEachBatch(Fn&& fn);

    GraphicsSettings settings_;
    Shader litShader_;
    Shader waterShader_;
    Shader shadowShader_;
    Shader skyShader_;
    std::unique_ptr<PostProcess> post_;

    std::vector<Batch> batches_;
    std::unordered_map<BatchKey, std::size_t, BatchKeyHash> batchLookup_;
    std::vector<StaticBatch> staticBatches_;
    std::vector<InstanceData> uploadScratch_;
    GLuint dynamicBuffer_ = 0;
    std::size_t dynamicCapacity_ = 0;
    GLuint emptyVao_ = 0;

    GLuint shadowFbo_ = 0;
    GLuint shadowTexture_ = 0;
    float shadowRadius_ = 48.0f;

    RenderTarget scene_;      // HDR colour + depth
    RenderTarget sceneCopy_;  // snapshot of the opaque scene, read by the water shader

    std::vector<PointLight> lights_;
    std::vector<glm::vec4> lightPosRadius_;
    std::vector<glm::vec3> lightColors_;

    Camera camera_;
    Environment env_;
    glm::ivec2 viewport_{1, 1};
    glm::ivec2 renderSize_{1, 1};
    glm::mat4 lightViewProj_{1.0f};
    RenderStats stats_;
};

}  // namespace hm
