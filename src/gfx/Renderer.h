#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "gfx/Camera.h"
#include "gfx/Mesh.h"
#include "gfx/Model.h"
#include "gfx/Shader.h"

namespace hm {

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
inline constexpr std::uint32_t kWater = 1u << 3;       // transparent animated water surface
}  // namespace draw

/// Everything about the sky and light for one frame (all colours linear).
struct Environment {
    glm::vec3 sunDirection{0.4f, 0.8f, 0.3f};  // unit vector pointing toward the sun
    glm::vec3 sunColor{1.0f};
    glm::vec3 skyAmbient{0.35f, 0.42f, 0.55f};
    glm::vec3 groundAmbient{0.2f, 0.18f, 0.12f};
    glm::vec3 zenithColor{0.25f, 0.45f, 0.85f};
    glm::vec3 horizonColor{0.7f, 0.8f, 0.9f};
    glm::vec3 cloudColor{1.0f};
    float fogDensity = 0.008f;
    float cloudCover = 0.3f;  // 0 clear .. 1 overcast
    float storm = 0.0f;       // 0..1
    float flash = 0.0f;       // lightning flash intensity
    float wind = 0.3f;        // grass sway amplitude
    float time = 0.0f;
};

struct RenderStats {
    int drawCalls = 0;
    int instances = 0;
};

using StaticBatchId = std::size_t;

/// Forward renderer: batches instanced draws by (mesh, flags), renders a sun shadow map,
/// procedural sky, opaque scene, then transparent water.
class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void beginFrame(const Camera& camera, const Environment& env, glm::ivec2 viewport, glm::vec3 shadowFocus);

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

    /// Executes all passes for the batches submitted since beginFrame().
    void render();

    const RenderStats& stats() const { return stats_; }

private:
    struct Batch {
        const Mesh* mesh = nullptr;
        std::uint32_t flags = 0;
        std::vector<InstanceData> instances;
        std::size_t firstInstance = 0;  // offset into the frame's dynamic buffer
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

    void uploadDynamic();
    void renderShadowPass();
    void renderSky();
    void renderLit(bool transparent);
    void drawInstanced(const Mesh& mesh, GLuint buffer, std::size_t firstInstance, GLsizei count);
    void setLitUniforms(std::uint32_t flags);

    Shader litShader_;
    Shader shadowShader_;
    Shader skyShader_;

    std::vector<Batch> batches_;
    std::unordered_map<BatchKey, std::size_t, BatchKeyHash> batchLookup_;
    std::vector<StaticBatch> staticBatches_;
    std::vector<InstanceData> uploadScratch_;
    GLuint dynamicBuffer_ = 0;
    std::size_t dynamicCapacity_ = 0;
    GLuint emptyVao_ = 0;

    GLuint shadowFbo_ = 0;
    GLuint shadowTexture_ = 0;
    int shadowSize_ = 2048;
    float shadowRadius_ = 48.0f;

    Camera camera_;
    Environment env_;
    glm::ivec2 viewport_{1, 1};
    glm::mat4 lightViewProj_{1.0f};
    RenderStats stats_;
};

}  // namespace hm
