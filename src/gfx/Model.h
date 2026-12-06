#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <glm/mat4x4.hpp>

#include "gfx/Mesh.h"

namespace hm {

/// One node of an asset: a mesh in its own pivot space plus the pivot's bind transform.
struct ModelPart {
    std::string name;
    Mesh mesh;
    glm::mat4 bind{1.0f};
};

/// A multi-part asset loaded from a glTF binary exported by assets/blender/build_assets.py.
class Model {
public:
    /// Parses a binary glTF (.glb) held in memory; `label` is used in error messages.
    static std::unique_ptr<Model> loadGlb(const std::vector<std::uint8_t>& bytes, const std::string& label);

    const std::vector<ModelPart>& parts() const { return parts_; }
    /// Index of the part with this exact name, or -1.
    int findPart(std::string_view name) const;
    /// Axis-aligned bounds of all parts in model space.
    const Bounds& bounds() const { return bounds_; }

private:
    std::vector<ModelPart> parts_;
    Bounds bounds_;
};

/// Loads each model once and hands out stable references.
class ModelLibrary {
public:
    const Model& get(const std::string& name);

private:
    std::unordered_map<std::string, std::unique_ptr<Model>> models_;
};

}  // namespace hm
