#include "gfx/Renderer.h"

#include <cmath>
#include <cstring>
#include <stdexcept>

#include <glm/gtc/matrix_transform.hpp>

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

Renderer::Renderer()
    : litShader_(Shader::load("lit")), shadowShader_(Shader::load("shadow")), skyShader_(Shader::load("sky")) {
    glGenBuffers(1, &dynamicBuffer_);
    glGenVertexArrays(1, &emptyVao_);

    glGenTextures(1, &shadowTexture_);
    glBindTexture(GL_TEXTURE_2D, shadowTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glGenFramebuffers(1, &shadowFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTexture_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("shadow framebuffer incomplete");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

Renderer::~Renderer() {
    clearStatic();
    glDeleteBuffers(1, &dynamicBuffer_);
    glDeleteVertexArrays(1, &emptyVao_);
    glDeleteFramebuffers(1, &shadowFbo_);
    glDeleteTextures(1, &shadowTexture_);
}

void Renderer::beginFrame(const Camera& camera, const Environment& env, glm::ivec2 viewport, glm::vec3 shadowFocus) {
    camera_ = camera;
    env_ = env;
    viewport_ = glm::max(viewport, glm::ivec2(1));
    for (Batch& b : batches_) b.instances.clear();
    stats_ = {};

    // Orthographic sun frustum around the focus point, snapped to shadow texels to avoid shimmering.
    const glm::vec3 sun = glm::normalize(env.sunDirection);
    const glm::vec3 up = std::abs(sun.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    glm::mat4 lightView = glm::lookAt(glm::vec3(0.0f), -sun, up);
    glm::vec4 focusLS = lightView * glm::vec4(shadowFocus, 1.0f);
    const float texel = 2.0f * shadowRadius_ / static_cast<float>(shadowSize_);
    focusLS.x = std::floor(focusLS.x / texel) * texel;
    focusLS.y = std::floor(focusLS.y / texel) * texel;
    const glm::mat4 lightProj = glm::ortho(focusLS.x - shadowRadius_, focusLS.x + shadowRadius_,
                                           focusLS.y - shadowRadius_, focusLS.y + shadowRadius_,
                                           -focusLS.z - 120.0f, -focusLS.z + 120.0f);
    lightViewProj_ = lightProj * lightView;
}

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
    if (bytes > dynamicCapacity_) {
        dynamicCapacity_ = bytes * 2;
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dynamicCapacity_), nullptr, GL_STREAM_DRAW);
    } else {
        // Orphan the old storage so the driver need not stall on last frame's draws.
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dynamicCapacity_), nullptr, GL_STREAM_DRAW);
    }
    if (bytes > 0) glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), uploadScratch_.data());
}

void Renderer::drawInstanced(const Mesh& mesh, GLuint buffer, std::size_t firstInstance, GLsizei count) {
    mesh.bind();
    bindInstanceAttributes(buffer, firstInstance);
    glDrawElementsInstanced(GL_TRIANGLES, mesh.indexCount(), GL_UNSIGNED_INT, nullptr, count);
    stats_.drawCalls++;
    stats_.instances += count;
}

void Renderer::render() {
    uploadDynamic();
    renderShadowPass();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, viewport_.x, viewport_.y);
    glClear(GL_DEPTH_BUFFER_BIT);
    renderSky();
    renderLit(false);
    renderLit(true);
    glBindVertexArray(0);
}

void Renderer::renderShadowPass() {
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowSize_, shadowSize_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);  // low-poly parts overlap; two-sided casting avoids light leaks
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);

    shadowShader_.use();
    shadowShader_.set("u_lightViewProj", lightViewProj_);
    const auto casts = [](std::uint32_t flags) { return (flags & (draw::kNoShadow | draw::kWater)) == 0; };
    for (const Batch& b : batches_) {
        if (!b.instances.empty() && casts(b.flags)) {
            drawInstanced(*b.mesh, dynamicBuffer_, b.firstInstance, static_cast<GLsizei>(b.instances.size()));
        }
    }
    for (const StaticBatch& b : staticBatches_) {
        if (casts(b.flags)) drawInstanced(*b.mesh, b.buffer, 0, b.count);
    }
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
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    stats_.drawCalls++;
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::setLitUniforms(std::uint32_t flags) {
    float wind = 0.0f;
    if (flags & draw::kGrassWind) wind = env_.wind;
    if (flags & draw::kFoliageWind) wind = env_.wind * 0.012f;
    litShader_.set("u_wind", wind);
    litShader_.set("u_water", (flags & draw::kWater) ? 1.0f : 0.0f);
}

void Renderer::renderLit(bool transparent) {
    litShader_.use();
    litShader_.set("u_viewProj", camera_.viewProjection());
    litShader_.set("u_lightViewProj", lightViewProj_);
    litShader_.set("u_cameraPos", camera_.position());
    litShader_.set("u_sunDir", glm::normalize(env_.sunDirection));
    litShader_.set("u_sunColor", env_.sunColor);
    litShader_.set("u_skyColor", env_.skyAmbient);
    litShader_.set("u_groundColor", env_.groundAmbient);
    litShader_.set("u_fogColor", env_.horizonColor);
    litShader_.set("u_fogDensity", env_.fogDensity);
    litShader_.set("u_time", env_.time);
    litShader_.set("u_flash", env_.flash);
    litShader_.set("u_shadowTexel", 1.0f / static_cast<float>(shadowSize_));
    litShader_.set("u_shadowMap", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowTexture_);

    if (transparent) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
    } else {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
    }

    const auto wanted = [transparent](std::uint32_t flags) { return ((flags & draw::kWater) != 0) == transparent; };
    for (const StaticBatch& b : staticBatches_) {
        if (!wanted(b.flags)) continue;
        setLitUniforms(b.flags);
        drawInstanced(*b.mesh, b.buffer, 0, b.count);
    }
    for (const Batch& b : batches_) {
        if (b.instances.empty() || !wanted(b.flags)) continue;
        setLitUniforms(b.flags);
        drawInstanced(*b.mesh, dynamicBuffer_, b.firstInstance, static_cast<GLsizei>(b.instances.size()));
    }

    if (transparent) {
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    } else {
        glDisable(GL_CULL_FACE);
    }
}

}  // namespace hm
