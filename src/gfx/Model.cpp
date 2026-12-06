#include "gfx/Model.h"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

#include <cgltf/cgltf.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core/Log.h"
#include "core/Paths.h"

namespace hm {
namespace {

struct CgltfDeleter {
    void operator()(cgltf_data* d) const { cgltf_free(d); }
};

const cgltf_accessor* findAttribute(const cgltf_primitive& prim, cgltf_attribute_type type) {
    for (cgltf_size i = 0; i < prim.attributes_count; ++i) {
        if (prim.attributes[i].type == type && prim.attributes[i].index == 0) return prim.attributes[i].data;
    }
    return nullptr;
}

/// Appends one triangle primitive's positions, baked colours and indices.
void appendPrimitive(const cgltf_primitive& prim, std::vector<glm::vec3>& positions, std::vector<glm::vec3>& colors,
                     std::vector<float>& emissive, std::vector<std::uint32_t>& indices) {
    if (prim.type != cgltf_primitive_type_triangles) return;
    const cgltf_accessor* pos = findAttribute(prim, cgltf_attribute_type_position);
    if (!pos) return;
    const cgltf_accessor* col = findAttribute(prim, cgltf_attribute_type_color);

    glm::vec3 base{1.0f};
    if (prim.material && prim.material->has_pbr_metallic_roughness) {
        const float* f = prim.material->pbr_metallic_roughness.base_color_factor;
        base = {f[0], f[1], f[2]};
    }
    float glow = 0.0f;
    if (prim.material) {
        const float* e = prim.material->emissive_factor;
        glow = std::max({e[0], e[1], e[2]});
        if (prim.material->has_emissive_strength) glow *= prim.material->emissive_strength.emissive_strength;
        if (glow > 0.0f) base = glm::vec3(e[0], e[1], e[2]) / std::max({e[0], e[1], e[2]});
    }

    const auto first = static_cast<std::uint32_t>(positions.size());
    for (cgltf_size i = 0; i < pos->count; ++i) {
        glm::vec3 p;
        cgltf_accessor_read_float(pos, i, glm::value_ptr(p), 3);
        glm::vec4 c{1.0f};
        if (col) cgltf_accessor_read_float(col, i, glm::value_ptr(c), cgltf_num_components(col->type));
        positions.push_back(p);
        colors.push_back(base * glm::vec3(c));
        emissive.push_back(glow);
    }
    if (prim.indices) {
        for (cgltf_size i = 0; i < prim.indices->count; ++i) {
            indices.push_back(first + static_cast<std::uint32_t>(cgltf_accessor_read_index(prim.indices, i)));
        }
    } else {
        for (cgltf_size i = 0; i < pos->count; ++i) indices.push_back(first + static_cast<std::uint32_t>(i));
    }
}

}  // namespace

std::unique_ptr<Model> Model::loadGlb(const std::vector<std::uint8_t>& bytes, const std::string& file) {
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse(&options, bytes.data(), bytes.size(), &raw) != cgltf_result_success) {
        throw std::runtime_error("cannot parse glTF " + file);
    }
    std::unique_ptr<cgltf_data, CgltfDeleter> data(raw);
    // A .glb embeds its buffer in the BIN chunk, so no file access happens here.
    if (cgltf_load_buffers(&options, data.get(), nullptr) != cgltf_result_success) {
        throw std::runtime_error("cannot load glTF buffers " + file);
    }

    auto model = std::make_unique<Model>();
    glm::vec3 bmin(std::numeric_limits<float>::max());
    glm::vec3 bmax(-std::numeric_limits<float>::max());

    for (cgltf_size n = 0; n < data->nodes_count; ++n) {
        const cgltf_node& node = data->nodes[n];
        if (!node.mesh) continue;

        std::vector<glm::vec3> positions, colors;
        std::vector<float> emissive;
        std::vector<std::uint32_t> indices;
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            appendPrimitive(node.mesh->primitives[p], positions, colors, emissive, indices);
        }
        if (indices.empty()) continue;

        glm::mat4 bind;
        cgltf_node_transform_world(&node, glm::value_ptr(bind));
        Mesh mesh = Mesh::flatShaded(positions, colors, indices, emissive);

        const Bounds& b = mesh.bounds();
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local{(corner & 1) ? b.max.x : b.min.x, (corner & 2) ? b.max.y : b.min.y,
                                  (corner & 4) ? b.max.z : b.min.z};
            const glm::vec3 world = glm::vec3(bind * glm::vec4(local, 1.0f));
            bmin = glm::min(bmin, world);
            bmax = glm::max(bmax, world);
        }
        model->parts_.push_back({node.name ? node.name : "", std::move(mesh), bind});
    }
    if (model->parts_.empty()) throw std::runtime_error("glTF has no meshes: " + file);
    model->bounds_ = {bmin, bmax};
    return model;
}

int Model::findPart(std::string_view name) const {
    for (size_t i = 0; i < parts_.size(); ++i) {
        if (parts_[i].name == name) return static_cast<int>(i);
    }
    return -1;
}

const Model& ModelLibrary::get(const std::string& name) {
    auto it = models_.find(name);
    if (it != models_.end()) return *it->second;
    const std::string path = "models/" + name + ".glb";
    auto model = Model::loadGlb(Assets::readBytes(path), path);
    log::info("model '{}': {} parts", name, model->parts().size());
    return *models_.emplace(name, std::move(model)).first->second;
}

}  // namespace hm
