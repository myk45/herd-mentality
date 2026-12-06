#include "gfx/Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

#include <glm/gtc/matrix_transform.hpp>

#include "core/Paths.h"
#include "gfx/PostProcess.h"

namespace hm {
namespace {

void bindInstanceAttributes(GLuint buffer, std::size_t firstInstance) {
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    const auto stride = static_cast<GLsizei>(sizeof(InstanceData));
    const std::size_t base = firstInstance * sizeof(InstanceData);
    for (GLuint col = 0; col < 4; ++col) {
        glVertexAttribPointer(attrib::kInstanceModel + col, 4, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(base + col * sizeof(glm::vec4)));
    }
    glVertexAttribPointer(attrib::kInstanceTint, 4, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(base + offsetof(InstanceData, tint)));
}

}  // namespace

GraphicsSettings GraphicsSettings::high() { return {}; }

GraphicsSettings GraphicsSettings::low() {
    GraphicsSettings s;
    s.rayTracing = false;
    s.bloom = true;
    s.fxaa = true;
    s.shadowMapSize = 1024;
    s.renderScale = 0.8f;
    s.maxPointLights = 8;
    s.grassDensity = 0.45f;
    return s;
}

Renderer::Renderer(const GraphicsSettings& settings)
    : settings_(settings),
      litShader_(Shader::load("lit")),
      waterShader_(Shader::fromSource(Assets::readText("shaders/lit.vert"), Assets::readText("shaders/water.frag"),
                                      "water")),
      shadowShader_(Shader::load("shadow")),
      skyShader_(Shader::fromSource(Assets::readText("shaders/fullscreen.vert"), Assets::readText("shaders/sky.frag"),
                                    "sky")),
      post_(std::make_unique<PostProcess>()) {
    glGenBuffers(1, &dynamicBuffer_);
    glGenVertexArrays(1, &emptyVao_);
    createShadowMap();
}

Renderer::~Renderer() {
    clearStatic();
    glDeleteBuffers(1, &dynamicBuffer_);
    glDeleteVertexArrays(1, &emptyVao_);
    glDeleteFramebuffers(1, &shadowFbo_);
    glDeleteTextures(1, &shadowTexture_);
}

void Renderer::createShadowMap() {
    if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
    if (shadowTexture_) glDeleteTextures(1, &shadowTexture_);
    shadowTexture_ = createTexture(glm::ivec2(settings_.shadowMapSize), TexFormat::Depth24, false);
    glBindTexture(GL_TEXTURE_2D, shadowTexture_);
    // Hardware 2x2 PCF: linear filtering with depth comparison.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glGenFramebuffers(1, &shadowFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTexture_, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("shadow framebuffer incomplete");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::applySettings(const GraphicsSettings& settings) {
    const bool shadowChanged = settings.shadowMapSize != settings_.shadowMapSize;
    settings_ = settings;
    if (shadowChanged) createShadowMap();
    scene_ = RenderTarget{};  // recreated at the new render scale next frame
}

void Renderer::ensureTargets() {
    const glm::ivec2 size = glm::max(glm::ivec2(glm::vec2(viewport_) * settings_.renderScale), glm::ivec2(1));
    if (scene_.valid() && scene_.size() == size) return;
    renderSize_ = size;
    scene_ = RenderTarget(size, TexFormat::RGBA16F, true);
    sceneCopy_ = RenderTarget(size, TexFormat::RGBA16F, true);
}

void Renderer::beginFrame(const Camera& camera, const Environment& env, glm::ivec2 viewport, glm::vec3 shadowFocus) {
    camera_ = camera;
    env_ = env;
    viewport_ = glm::max(viewport, glm::ivec2(1));
    for (Batch& b : batches_) b.instances.clear();
    lights_.clear();
    stats_ = {};

    // Orthographic key-light frustum around the focus point, snapped to texels to stop shimmering.
    const glm::vec3 sun = glm::normalize(env.sunDirection);
    const glm::vec3 up = std::abs(sun.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::mat4 lightView = glm::lookAt(glm::vec3(0.0f), -sun, up);
    glm::vec4 focusLS = lightView * glm::vec4(shadowFocus, 1.0f);
    const float texel = 2.0f * shadowRadius_ / static_cast<float>(settings_.shadowMapSize);
    focusLS.x = std::floor(focusLS.x / texel) * texel;
    focusLS.y = std::floor(focusLS.y / texel) * texel;
    const glm::mat4 lightProj = glm::ortho(focusLS.x - shadowRadius_, focusLS.x + shadowRadius_,
                                           focusLS.y - shadowRadius_, focusLS.y + shadowRadius_,
                                           -focusLS.z - 120.0f, -focusLS.z + 120.0f);
    lightViewProj_ = lightProj * lightView;
}

void Renderer::addLight(const PointLight& light) { lights_.push_back(light); }

void Renderer::submit(const Mesh& mesh, const glm::mat4& model, const glm::vec4& tint, std::uint32_t flags) {
    const BatchKey key{&mesh, flags};
    auto it = batchLookup_.find(key);
    if (it == batchLookup_.end()) {
        it = batchLookup_.emplace(key, batches_.size()).first;
        batches_.push_back({&mesh, flags, {}, 0});
    }
    batches_[it->second].instances.push_back({model, tint});
}

void Renderer::submitModel(const Model& model, const glm::mat4& world, std::span<const glm::mat4> pose,
                           const glm::vec4& tint, std::uint32_t flags) {
    const auto& parts = model.parts();
    for (std::size_t i = 0; i < parts.size(); ++i) {
        glm::mat4 m = world * parts[i].bind;
        if (i < pose.size()) m = m * pose[i];
        submit(parts[i].mesh, m, tint, flags);
    }
}

void Renderer::addStatic(const Mesh& mesh, std::span<const InstanceData> instances, std::uint32_t flags) {
    if (instances.empty()) return;
    StaticBatch batch{&mesh, flags, 0, static_cast<GLsizei>(instances.size())};
    glGenBuffers(1, &batch.buffer);
    glBindBuffer(GL_ARRAY_BUFFER, batch.buffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(instances.size_bytes()), instances.data(), GL_STATIC_DRAW);
    staticBatches_.push_back(batch);
}

void Renderer::addStaticModel(const Model& model, std::span<const glm::mat4> worlds, const glm::vec4& tint,
                              std::uint32_t flags) {
    std::vector<InstanceData> instances(worlds.size());
    for (const ModelPart& part : model.parts()) {
        for (std::size_t i = 0; i < worlds.size(); ++i) instances[i] = {worlds[i] * part.bind, tint};
        addStatic(part.mesh, instances, flags);
    }
}

void Renderer::clearStatic() {
    for (StaticBatch& b : staticBatches_) glDeleteBuffers(1, &b.buffer);
    staticBatches_.clear();
}

void Renderer::uploadDynamic() {
    uploadScratch_.clear();
    for (Batch& b : batches_) {
        b.firstInstance = uploadScratch_.size();
        uploadScratch_.insert(uploadScratch_.end(), b.instances.begin(), b.instances.end());
    }
    glBindBuffer(GL_ARRAY_BUFFER, dynamicBuffer_);
    const std::size_t bytes = uploadScratch_.size() * sizeof(InstanceData);
    if (bytes > dynamicCapacity_) dynamicCapacity_ = bytes * 2;
    // Orphan last frame's storage so the driver never stalls on in-flight draws.
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<std::size_t>(dynamicCapacity_, 64)), nullptr,
                 GL_STREAM_DRAW);
    if (bytes > 0) glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), uploadScratch_.data());
}

void Renderer::drawInstanced(const Mesh& mesh, GLuint buffer, std::size_t firstInstance, GLsizei count) {
    mesh.bind();
    bindInstanceAttributes(buffer, firstInstance);
    glDrawElementsInstanced(GL_TRIANGLES, mesh.indexCount(), GL_UNSIGNED_INT, nullptr, count);
    stats_.drawCalls++;
    stats_.instances += count;
}

template <typename Fn>
void Renderer::forEachBatch(Fn&& fn) {
    for (const StaticBatch& b : staticBatches_) fn(*b.mesh, b.flags, b.buffer, std::size_t{0}, b.count);
    for (const Batch& b : batches_) {
        if (!b.instances.empty()) {
            fn(*b.mesh, b.flags, dynamicBuffer_, b.firstInstance, static_cast<GLsizei>(b.instances.size()));
        }
    }
}

void Renderer::renderScene() {
    ensureTargets();
    uploadDynamic();

    // Keep the nearest lights to the camera, up to the quality budget.
    const glm::vec3 eye = camera_.position();
    std::sort(lights_.begin(), lights_.end(), [&](const PointLight& a, const PointLight& b) {
        return glm::dot(a.position - eye, a.position - eye) < glm::dot(b.position - eye, b.position - eye);
    });
    if (static_cast<int>(lights_.size()) > settings_.maxPointLights) lights_.resize(static_cast<std::size_t>(settings_.maxPointLights));
    lightPosRadius_.clear();
    lightColors_.clear();
    for (const PointLight& l : lights_) {
        lightPosRadius_.emplace_back(l.position, l.radius);
        lightColors_.push_back(l.color);
    }
    stats_.lights = static_cast<int>(lights_.size());

    renderShadowPass();
    scene_.bind();
    glClear(GL_DEPTH_BUFFER_BIT);
    renderSky();
    renderOpaque();
    renderWater();
    // The scene target stays bound so particles can be drawn into it with depth testing.
}

void Renderer::present() {
    PostInputs in{.sceneColor = scene_.color(),
                  .sceneDepth = scene_.depth(),
                  .sceneSize = renderSize_,
                  .outputSize = viewport_,
                  .camera = camera_,
                  .shadowMap = shadowTexture_,
                  .lightViewProj = lightViewProj_,
                  .env = env_,
                  .lightPosRadius = lightPosRadius_,
                  .lightColors = lightColors_,
                  .settings = settings_};
    post_->run(in);
    stats_.drawCalls += post_->passCount();
    glBindVertexArray(0);
}

void Renderer::renderShadowPass() {
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, settings_.shadowMapSize, settings_.shadowMapSize);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);  // low-poly parts overlap; two-sided casting avoids light leaks
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    shadowShader_.use();
    shadowShader_.set("u_lightViewProj", lightViewProj_);
    forEachBatch([&](const Mesh& mesh, std::uint32_t flags, GLuint buffer, std::size_t first, GLsizei count) {
        if ((flags & (draw::kNoShadow | draw::kWater)) == 0) drawInstanced(mesh, buffer, first, count);
    });
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void Renderer::renderSky() {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    skyShader_.use();
    skyShader_.set("u_invViewProj", glm::inverse(camera_.viewProjection()));
    skyShader_.set("u_cameraPos", camera_.position());
    skyShader_.set("u_sunDir", glm::normalize(env_.sunDirection));
    skyShader_.set("u_sunColor", env_.sunColor);
    skyShader_.set("u_zenithColor", env_.zenithColor);
    skyShader_.set("u_horizonColor", env_.horizonColor);
    skyShader_.set("u_cloudColor", env_.cloudColor);
    skyShader_.set("u_cloudCover", env_.cloudCover);
    skyShader_.set("u_storm", env_.storm);
    skyShader_.set("u_flash", env_.flash);
    skyShader_.set("u_time", env_.time);
    skyShader_.set("u_night", env_.night);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    stats_.drawCalls++;
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::setFrameUniforms(Shader& shader) {
    shader.use();
    shader.set("u_viewProj", camera_.viewProjection());
    shader.set("u_lightViewProj", lightViewProj_);
    shader.set("u_cameraPos", camera_.position());
    shader.set("u_sunDir", glm::normalize(env_.sunDirection));
    shader.set("u_sunColor", env_.sunColor);
    shader.set("u_skyColor", env_.skyAmbient);
    shader.set("u_groundColor", env_.groundAmbient);
    shader.set("u_fogColor", env_.horizonColor);
    shader.set("u_fogDensity", env_.fogDensity);
    shader.set("u_time", env_.time);
    shader.set("u_flash", env_.flash);
    shader.set("u_emissiveScale", env_.emissive);
    shader.set("u_shadowTexel", 1.0f / static_cast<float>(settings_.shadowMapSize));
    shader.set("u_lightCount", static_cast<int>(lightPosRadius_.size()));
    shader.setArray("u_lightPosRadius", std::span<const glm::vec4>(lightPosRadius_));
    shader.setArray("u_lightColor", std::span<const glm::vec3>(lightColors_));
    shader.set("u_shadowMap", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowTexture_);
}

void Renderer::renderOpaque() {
    setFrameUniforms(litShader_);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    float currentWind = -1.0f;
    forEachBatch([&](const Mesh& mesh, std::uint32_t flags, GLuint buffer, std::size_t first, GLsizei count) {
        if (flags & draw::kWater) return;
        float wind = 0.0f;
        if (flags & draw::kGrassWind) wind = env_.wind;
        if (flags & draw::kFoliageWind) wind = env_.wind * 0.012f;
        if (wind != currentWind) {
            litShader_.set("u_wind", wind);
            currentWind = wind;
        }
        drawInstanced(mesh, buffer, first, count);
    });
    glDisable(GL_CULL_FACE);
}

void Renderer::renderWater() {
    bool any = false;
    forEachBatch([&](const Mesh&, std::uint32_t flags, GLuint, std::size_t, GLsizei) { any |= (flags & draw::kWater) != 0; });
    if (!any) return;

    // Snapshot the opaque scene so the water can ray-trace reflections and refract into it.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, scene_.fbo());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneCopy_.fbo());
    glBlitFramebuffer(0, 0, renderSize_.x, renderSize_.y, 0, 0, renderSize_.x, renderSize_.y,
                      GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    scene_.bind();

    setFrameUniforms(waterShader_);
    waterShader_.set("u_wind", 0.0f);
    waterShader_.set("u_view", camera_.view());
    waterShader_.set("u_proj", camera_.projection());
    waterShader_.set("u_invProj", glm::inverse(camera_.projection()));
    waterShader_.set("u_screenSize", glm::vec2(renderSize_));
    waterShader_.set("u_zenithColor", env_.zenithColor);
    waterShader_.set("u_horizonColor", env_.horizonColor);
    waterShader_.set("u_rayTrace", settings_.rayTracing ? 1 : 0);
    waterShader_.set("u_sceneColor", 1);
    waterShader_.set("u_sceneDepth", 2);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, sceneCopy_.color());
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, sceneCopy_.depth());
    glActiveTexture(GL_TEXTURE0);

    glDepthMask(GL_FALSE);
    forEachBatch([&](const Mesh& mesh, std::uint32_t flags, GLuint buffer, std::size_t first, GLsizei count) {
        if (flags & draw::kWater) drawInstanced(mesh, buffer, first, count);
    });
    glDepthMask(GL_TRUE);
}

}  // namespace hm
