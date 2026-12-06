"""Procedurally models every Herd Mentality asset in Blender and exports glTF binaries.

Usage:
    blender -b --python assets/blender/build_assets.py -- assets/models

Conventions shared with the engine (see src/gfx/Model.cpp, src/game/Animation.cpp):
  * Each asset is one .glb file; each Blender object becomes one glTF node ("part").
  * Animated parts are named by role: body, head, tail, leg_fl, leg_fr, leg_bl, leg_br,
    leg_l, leg_r, blades. A part's object origin is its pivot (hip, neck, hub...).
  * Creatures are built facing Blender -Y, which becomes +Z (engine forward) in glTF.
  * Colour lives in flat material base colours; the engine bakes them into vertices.
"""

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

# --------------------------------------------------------------------------------------
# Palette (sRGB hex, converted to linear for the material).
# --------------------------------------------------------------------------------------
PALETTE = {
    "corgi": "#e08a3c", "corgi_dark": "#b8652a", "white": "#f4efe6", "cream": "#efe2c4",
    "black": "#26221f", "pink": "#f3a5a9", "pink_dark": "#d97b86", "wool": "#f2efe9",
    "sheep_face": "#3a3330", "cow_white": "#f1ede6", "cow_black": "#2e2a28",
    "horn": "#e8dcc0", "hoof": "#4a3b30", "comb": "#d8342c", "beak": "#f2a62b",
    "chicken": "#fbf7ee", "wing": "#e6dfd2", "fox": "#d9622b", "fox_dark": "#3b2a22",
    "bark": "#6e4a2f", "leaf": "#5d9b3f", "leaf_light": "#79b84d", "pine": "#2f6b3c",
    "wood": "#9a6b43", "wood_light": "#c39363", "barn_red": "#b23a2e", "roof": "#5b4038",
    "trim": "#f3eee4", "hay": "#e3c25a", "hay_dark": "#c9a43f", "stone": "#9a9890",
    "stone_dark": "#7c7a73", "grass": "#5fa53c", "grass_tip": "#9bd05a", "stem": "#4f8c34",
    "petal": "#ffffff", "pumpkin": "#e8792a", "pumpkin_stem": "#5a6b2a", "eye": "#141110",
    "nose": "#1a1614", "windmill": "#e9e2d3", "sail": "#f6f1e6", "metal": "#6b6f73",
    # Theme materials.
    "mud": "#c7864f", "mud_dark": "#9c5f36", "ochre": "#e0b062", "terracotta": "#c45a32",
    "thatch": "#c9a35a", "thatch_dark": "#a7843f", "door_blue": "#2f6fb0", "marigold": "#ff9a1f",
    "zebu": "#d9d4cc", "zebu_dark": "#9a958d", "clay": "#b8603a", "palm_trunk": "#8a6a48",
    "palm_leaf": "#4f9a3a", "banyan_leaf": "#3f7f33", "bamboo": "#b9c76a", "bamboo_dark": "#6f8f3a",
    "brass": "#d8a93a", "temple_white": "#f2ece0", "saffron": "#ff8a1c",
    "limestone": "#e6dcc4", "limestone_dark": "#c9bea4", "roof_tile": "#b5532f", "shutter": "#5f8fb5",
    "cypress": "#2e5a35", "olive_leaf": "#8fa36a", "olive_bark": "#7d6a55", "lavender": "#9b7fe0",
    "iron": "#2d2f33", "barrel": "#8a5a35",
    "dark_wood": "#4a3527", "plaster": "#f1ece0", "torii_red": "#d2382c", "sakura": "#ffb7d0",
    "sakura_light": "#ffd4e2", "jp_pine": "#2f5e3a", "granite": "#a5a39b", "jp_roof": "#3f4448",
    # Emissive (lit at dusk / night by the engine).
    "window_glow": "#ffc66e", "flame_glow": "#ffae45", "shoji_glow": "#fff0c8",
}

GLOW_STRENGTH = {"window_glow": 2.0, "flame_glow": 5.0, "shoji_glow": 1.6}


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def hex_to_linear(hex_color):
    h = hex_color.lstrip("#")
    return tuple(srgb_to_linear(int(h[i:i + 2], 16) / 255.0) for i in (0, 2, 4))


# --------------------------------------------------------------------------------------
# Scene / material helpers
# --------------------------------------------------------------------------------------
_material_cache = {}


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _material_cache.clear()


def material(name):
    if name in _material_cache:
        return _material_cache[name]
    r, g, b = hex_to_linear(PALETTE[name])
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (r, g, b, 1.0)
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        try:
            mat.use_nodes = True
        except (AttributeError, TypeError):
            pass
    if mat.node_tree:
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = (r, g, b, 1.0)
            bsdf.inputs["Roughness"].default_value = 0.9
            if name in GLOW_STRENGTH:
                for key in ("Emission Color", "Emission"):
                    if key in bsdf.inputs:
                        bsdf.inputs[key].default_value = (r, g, b, 1.0)
                        break
                if "Emission Strength" in bsdf.inputs:
                    bsdf.inputs["Emission Strength"].default_value = GLOW_STRENGTH[name]
    _material_cache[name] = mat
    return mat


class Part:
    """Accumulates primitives into one mesh object whose origin is `pivot`."""

    def __init__(self, name, pivot=(0.0, 0.0, 0.0), seed=1):
        self.name = name
        self.pivot = Vector(pivot)
        self.bm = bmesh.new()
        self.materials = []
        self.rng = random.Random(seed)

    def _material_index(self, mat_name):
        if mat_name not in self.materials:
            self.materials.append(mat_name)
        return self.materials.index(mat_name)

    def _matrix(self, center, scale, rot):
        return (Matrix.Translation(Vector(center) - self.pivot)
                @ Euler(rot).to_matrix().to_4x4()
                @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1.0)))

    def _finish(self, verts, mat_name, jitter):
        index = self._material_index(mat_name)
        faces = {f for v in verts for f in v.link_faces}
        for face in faces:
            face.material_index = index
        if jitter > 0.0:
            for v in verts:
                v.co += Vector((self.rng.uniform(-jitter, jitter) for _ in range(3)))

    def box(self, center, size, mat, rot=(0, 0, 0), jitter=0.0):
        res = bmesh.ops.create_cube(self.bm, size=1.0, matrix=self._matrix(center, size, rot))
        self._finish(res["verts"], mat, jitter)
        return self

    def ico(self, center, radius, mat, subdiv=1, jitter=0.0, rot=(0, 0, 0)):
        scale = radius if isinstance(radius, (tuple, list)) else (radius, radius, radius)
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=1.0,
                                         matrix=self._matrix(center, scale, rot))
        self._finish(res["verts"], mat, jitter)
        return self

    def cone(self, center, r1, r2, depth, mat, segments=6, rot=(0, 0, 0), jitter=0.0):
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments,
                                    radius1=r1, radius2=r2, depth=depth,
                                    matrix=self._matrix(center, (1, 1, 1), rot))
        self._finish(res["verts"], mat, jitter)
        return self

    def cylinder(self, center, radius, depth, mat, segments=8, rot=(0, 0, 0)):
        return self.cone(center, radius, radius, depth, mat, segments, rot)

    def build(self):
        mesh = bpy.data.meshes.new(self.name)
        self.bm.normal_update()
        self.bm.to_mesh(mesh)
        self.bm.free()
        for poly in mesh.polygons:
            poly.use_smooth = False
        for mat_name in self.materials:
            mesh.materials.append(material(mat_name))
        obj = bpy.data.objects.new(self.name, mesh)
        obj.location = self.pivot
        bpy.context.scene.collection.objects.link(obj)
        return obj


def export(out_dir, asset_name):
    path = os.path.join(out_dir, asset_name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True,
                              export_apply=True, export_materials="EXPORT",
                              export_normals=True, export_texcoords=False)
    print(f"[assets] wrote {path}")


# --------------------------------------------------------------------------------------
# Shared creature building blocks
# --------------------------------------------------------------------------------------
def quad_legs(x, y_front, y_back, hip_z, width, mat, foot_mat, foot_h=0.06):
    """Four legs as separate parts pivoting at the hip. Front is -Y."""
    for name, sx, sy in (("leg_fl", -1, y_front), ("leg_fr", 1, y_front),
                         ("leg_bl", -1, y_back), ("leg_br", 1, y_back)):
        leg = Part(name, pivot=(sx * x, sy, hip_z))
        leg.box((sx * x, sy, hip_z * 0.5 + foot_h * 0.5), (width, width, hip_z - foot_h), mat)
        leg.box((sx * x, sy - 0.005, foot_h * 0.5), (width * 1.08, width * 1.15, foot_h), foot_mat)
        leg.build()


def eyes(part, x, y, z, size=0.04, mat="eye"):
    for sx in (-1, 1):
        part.box((sx * x, y, z), (size, size * 0.6, size), mat)


# --------------------------------------------------------------------------------------
# Creatures
# --------------------------------------------------------------------------------------
def build_dog():
    """Biscuit the corgi: long body, stubby legs, big ears."""
    body = Part("body", pivot=(0, 0, 0))
    body.box((0, 0, 0.33), (0.34, 0.72, 0.28), "corgi")
    body.box((0, 0.02, 0.21), (0.30, 0.62, 0.06), "white")
    body.box((0, -0.34, 0.31), (0.29, 0.10, 0.24), "white")
    body.box((0, 0.30, 0.42), (0.30, 0.16, 0.06), "corgi_dark")
    body.build()

    head = Part("head", pivot=(0, -0.34, 0.42))
    head.box((0, -0.45, 0.53), (0.28, 0.26, 0.26), "corgi")
    head.box((0, -0.62, 0.46), (0.15, 0.16, 0.12), "white")
    head.box((0, -0.53, 0.60), (0.07, 0.14, 0.12), "white")
    head.box((0, -0.705, 0.495), (0.07, 0.04, 0.05), "nose")
    eyes(head, 0.075, -0.585, 0.585)
    for sx in (-1, 1):
        head.cone((sx * 0.09, -0.42, 0.74), 0.075, 0.0, 0.20, "corgi", segments=4,
                  rot=(0.0, sx * 0.25, math.pi / 4))
        head.cone((sx * 0.09, -0.435, 0.72), 0.045, 0.0, 0.14, "pink", segments=4,
                  rot=(0.0, sx * 0.25, math.pi / 4))
    head.build()

    quad_legs(0.11, -0.25, 0.25, 0.22, 0.09, "corgi", "white", foot_h=0.05)

    tail = Part("tail", pivot=(0, 0.36, 0.40))
    tail.box((0, 0.41, 0.43), (0.09, 0.12, 0.09), "corgi")
    tail.box((0, 0.48, 0.45), (0.07, 0.05, 0.07), "white")
    tail.build()


def build_sheep():
    body = Part("body", pivot=(0, 0, 0), seed=7)
    for (x, y, z, r) in ((0, 0, 0.58, 0.34), (0.12, -0.18, 0.62, 0.27), (-0.12, -0.18, 0.62, 0.27),
                         (0.13, 0.16, 0.6, 0.28), (-0.13, 0.16, 0.6, 0.28), (0, 0.0, 0.78, 0.25),
                         (0, -0.26, 0.56, 0.24), (0, 0.27, 0.56, 0.24)):
        body.ico((x, y, z), r, "wool", subdiv=1, jitter=0.025)
    body.build()

    head = Part("head", pivot=(0, -0.36, 0.66), seed=8)
    head.box((0, -0.52, 0.62), (0.2, 0.28, 0.22), "sheep_face", rot=(0.35, 0, 0))
    head.ico((0, -0.47, 0.78), 0.13, "wool", subdiv=1, jitter=0.02)
    for sx in (-1, 1):
        head.box((sx * 0.15, -0.46, 0.68), (0.14, 0.06, 0.05), "sheep_face", rot=(0, 0, sx * 0.3))
    eyes(head, 0.07, -0.61, 0.69, size=0.045, mat="white")
    head.build()

    quad_legs(0.14, -0.2, 0.2, 0.38, 0.08, "sheep_face", "black")

    tail = Part("tail", pivot=(0, 0.36, 0.62), seed=9)
    tail.ico((0, 0.42, 0.6), 0.09, "wool", subdiv=1, jitter=0.01)
    tail.build()


def build_pig():
    body = Part("body", pivot=(0, 0, 0))
    body.box((0, 0, 0.46), (0.52, 0.95, 0.48), "pink")
    body.box((0, 0, 0.71), (0.42, 0.8, 0.06), "pink")
    body.box((0, 0.0, 0.215), (0.4, 0.75, 0.04), "pink_dark")
    body.build()

    head = Part("head", pivot=(0, -0.45, 0.52))
    head.box((0, -0.6, 0.54), (0.44, 0.3, 0.38), "pink")
    head.cylinder((0, -0.78, 0.49), 0.12, 0.08, "pink_dark", segments=8, rot=(math.pi / 2, 0, 0))
    for sx in (-1, 1):
        head.box((sx * 0.04, -0.825, 0.5), (0.03, 0.02, 0.05), "nose")
        head.cone((sx * 0.14, -0.58, 0.77), 0.09, 0.0, 0.14, "pink_dark", segments=4,
                  rot=(-0.6, sx * 0.3, math.pi / 4))
    eyes(head, 0.11, -0.755, 0.62)
    head.build()

    quad_legs(0.16, -0.3, 0.3, 0.24, 0.12, "pink", "hoof")

    tail = Part("tail", pivot=(0, 0.48, 0.6))
    for i in range(5):
        a = i * 1.4
        tail.box((0.05 * math.cos(a), 0.5 + i * 0.012, 0.62 + 0.05 * math.sin(a)),
                 (0.04, 0.04, 0.04), "pink_dark")
    tail.build()


def build_cow():
    body = Part("body", pivot=(0, 0, 0))
    body.box((0, 0, 1.05), (0.78, 1.6, 0.74), "cow_white")
    for (x, y, z, sx, sy, sz) in ((0.395, -0.3, 1.1, 0.02, 0.5, 0.4), (-0.395, 0.25, 1.0, 0.02, 0.6, 0.35),
                                  (0.395, 0.45, 0.95, 0.02, 0.3, 0.3), (0.1, 0.1, 1.425, 0.4, 0.5, 0.02),
                                  (-0.15, -0.5, 1.425, 0.3, 0.3, 0.02), (-0.395, -0.45, 1.2, 0.02, 0.3, 0.25)):
        body.box((x, y, z), (sx, sy, sz), "cow_black")
    body.box((0, 0.42, 0.63), (0.3, 0.3, 0.14), "pink")
    for sx in (-1, 1):
        for sy in (-1, 1):
            body.box((sx * 0.07, 0.42 + sy * 0.07, 0.53), (0.04, 0.04, 0.08), "pink_dark")
    body.build()

    head = Part("head", pivot=(0, -0.8, 1.25))
    head.box((0, -1.0, 1.32), (0.46, 0.5, 0.46), "cow_white")
    head.box((0, -1.27, 1.2), (0.48, 0.18, 0.28), "pink")
    head.box((0.1, -1.0, 1.555), (0.2, 0.25, 0.02), "cow_black")
    for sx in (-1, 1):
        head.box((sx * 0.08, -1.365, 1.22), (0.05, 0.02, 0.06), "nose")
        head.cone((sx * 0.2, -0.95, 1.6), 0.05, 0.015, 0.22, "horn", segments=5, rot=(0, sx * 0.6, 0))
        head.box((sx * 0.3, -0.92, 1.4), (0.18, 0.08, 0.1), "cow_white", rot=(0, 0, sx * 0.2))
    eyes(head, 0.14, -1.255, 1.42, size=0.05)
    head.build()

    quad_legs(0.26, -0.58, 0.58, 0.7, 0.17, "cow_white", "hoof", foot_h=0.09)

    tail = Part("tail", pivot=(0, 0.8, 1.32))
    tail.box((0, 0.82, 1.0), (0.05, 0.05, 0.62), "cow_white")
    tail.box((0, 0.82, 0.65), (0.09, 0.09, 0.14), "cow_black")
    tail.build()


def build_chicken():
    body = Part("body", pivot=(0, 0, 0))
    body.box((0, 0, 0.27), (0.24, 0.32, 0.22), "chicken")
    body.box((0, 0.02, 0.18), (0.2, 0.24, 0.06), "chicken")
    for sx in (-1, 1):
        body.box((sx * 0.13, 0.03, 0.28), (0.04, 0.22, 0.14), "wing", rot=(0.15, 0, 0))
    body.build()

    head = Part("head", pivot=(0, -0.12, 0.34))
    head.box((0, -0.16, 0.46), (0.14, 0.14, 0.16), "chicken")
    head.box((0, -0.15, 0.565), (0.04, 0.12, 0.06), "comb")
    head.box((0, -0.19, 0.59), (0.04, 0.05, 0.04), "comb")
    head.cone((0, -0.26, 0.45), 0.04, 0.0, 0.08, "beak", segments=4, rot=(math.pi / 2, 0, 0))
    head.box((0, -0.235, 0.39), (0.03, 0.03, 0.06), "comb")
    eyes(head, 0.071, -0.19, 0.49, size=0.03)
    head.build()

    for name, sx in (("leg_l", -1), ("leg_r", 1)):
        leg = Part(name, pivot=(sx * 0.06, 0.0, 0.16))
        leg.box((sx * 0.06, 0.0, 0.09), (0.03, 0.03, 0.14), "beak")
        leg.box((sx * 0.06, -0.03, 0.01), (0.07, 0.1, 0.02), "beak")
        leg.build()

    tail = Part("tail", pivot=(0, 0.15, 0.3))
    tail.box((0, 0.2, 0.38), (0.12, 0.08, 0.18), "chicken", rot=(-0.5, 0, 0))
    tail.box((0, 0.23, 0.44), (0.08, 0.05, 0.1), "wing", rot=(-0.7, 0, 0))
    tail.build()


def build_fox():
    body = Part("body", pivot=(0, 0, 0))
    body.box((0, 0, 0.42), (0.26, 0.72, 0.26), "fox")
    body.box((0, -0.3, 0.38), (0.22, 0.14, 0.22), "white")
    body.build()

    head = Part("head", pivot=(0, -0.34, 0.5))
    head.box((0, -0.46, 0.58), (0.26, 0.24, 0.22), "fox")
    head.cone((0, -0.66, 0.54), 0.08, 0.02, 0.2, "white", segments=4, rot=(math.pi / 2, 0, math.pi / 4))
    head.box((0, -0.765, 0.545), (0.05, 0.03, 0.04), "nose")
    eyes(head, 0.07, -0.585, 0.63, size=0.035)
    for sx in (-1, 1):
        head.cone((sx * 0.08, -0.44, 0.77), 0.07, 0.0, 0.2, "fox", segments=4, rot=(0, sx * 0.15, math.pi / 4))
        head.cone((sx * 0.08 * 1.04, -0.44, 0.86), 0.03, 0.0, 0.05, "fox_dark", segments=4,
                  rot=(0, sx * 0.15, math.pi / 4))
    head.build()

    quad_legs(0.09, -0.26, 0.26, 0.32, 0.07, "fox_dark", "fox_dark")

    tail = Part("tail", pivot=(0, 0.36, 0.46), seed=3)
    tail.ico((0, 0.6, 0.42), (0.13, 0.26, 0.13), "fox", subdiv=1, jitter=0.015, rot=(-0.3, 0, 0))
    tail.ico((0, 0.83, 0.34), (0.09, 0.09, 0.09), "white", subdiv=1, jitter=0.01)
    tail.build()


# --------------------------------------------------------------------------------------
# Props and buildings
# --------------------------------------------------------------------------------------
def build_tree_oak():
    trunk = Part("body", seed=11)
    trunk.cone((0, 0, 1.2), 0.32, 0.22, 2.4, "bark", segments=6)
    trunk.cone((0.35, 0, 1.9), 0.09, 0.06, 0.8, "bark", segments=5, rot=(0, 0.8, 0))
    for (x, y, z, r, m) in ((0, 0, 3.2, 1.55, "leaf"), (0.9, 0.3, 2.7, 1.05, "leaf_light"),
                            (-0.8, -0.4, 2.8, 1.1, "leaf"), (0.2, -0.8, 3.6, 1.0, "leaf_light"),
                            (-0.3, 0.7, 3.8, 0.95, "leaf")):
        trunk.ico((x, y, z), r, m, subdiv=1, jitter=0.12)
    trunk.build()


def build_tree_pine():
    tree = Part("body", seed=12)
    tree.cone((0, 0, 0.7), 0.24, 0.18, 1.4, "bark", segments=6)
    for i, (z, r, h) in enumerate(((1.6, 1.5, 1.8), (2.6, 1.15, 1.6), (3.5, 0.8, 1.4), (4.3, 0.45, 1.0))):
        tree.cone((0, 0, z), r, 0.05, h, "pine", segments=7, jitter=0.05, rot=(0, 0, i * 0.4))
    tree.build()


def build_fence():
    """A 2 m fence section along +X, centred on the origin."""
    fence = Part("body")
    for x in (-1.0, 1.0):
        fence.box((x, 0, 0.55), (0.13, 0.13, 1.1), "wood")
        fence.cone((x, 0, 1.14), 0.092, 0.0, 0.1, "wood", segments=4, rot=(0, 0, math.pi / 4))
    fence.box((0, 0, 0.45), (2.0, 0.06, 0.13), "wood_light")
    fence.box((0, 0, 0.85), (2.0, 0.06, 0.13), "wood_light")
    fence.box((0, 0.0, 0.65), (2.1, 0.05, 0.1), "wood_light", rot=(0, math.atan2(0.4, 2.0), 0))
    fence.build()


def build_post():
    post = Part("body")
    post.box((0, 0, 0.8), (0.14, 0.14, 1.6), "wood")
    post.box((0, 0, 1.62), (0.4, 0.4, 0.06), "wood_light")
    post.build()


def build_barn():
    barn = Part("body")
    w, d, h = 6.0, 8.0, 3.6
    barn.box((0, 0, h / 2), (w, d, h), "barn_red")
    # Gable ends.
    for sy in (-1, 1):
        for i in range(6):
            frac = (i + 0.5) / 6
            barn.box((0, sy * (d / 2 - 0.05), h + frac * 1.8), (w * (1 - frac) + 0.05, 0.1, 1.8 / 6), "barn_red")
    # Roof slabs.
    pitch = math.atan2(1.9, w / 2)
    slab = math.hypot(w / 2, 1.9) + 0.35
    for sx in (-1, 1):
        barn.box((sx * w / 4 * 1.02, 0, h + 0.95 + 0.08), (slab, d + 0.6, 0.16), "roof", rot=(0, sx * pitch, 0))
    barn.box((0, 0, h + 1.95), (0.3, d + 0.62, 0.2), "roof")
    # Trim, door and loft.
    for sx in (-1, 1):
        barn.box((sx * w / 2, -d / 2, h / 2), (0.2, 0.2, h), "trim")
        barn.box((sx * w / 2, d / 2, h / 2), (0.2, 0.2, h), "trim")
    barn.box((0, -d / 2 - 0.06, 1.3), (2.6, 0.1, 2.6), "trim")
    barn.box((0, -d / 2 - 0.1, 1.25), (2.2, 0.1, 2.4), "barn_red")
    for sign in (-1, 1):
        barn.box((0, -d / 2 - 0.16, 1.25), (0.16, 0.06, 3.2), "trim", rot=(0, sign * 0.74, 0))
    barn.box((0, -d / 2 - 0.06, h + 0.55), (1.1, 0.1, 0.9), "trim")
    barn.box((0, -d / 2 - 0.1, h + 0.55), (0.85, 0.1, 0.68), "window_glow")
    for sx in (-1, 1):
        barn.box((sx * (w / 2 + 0.04), -1.5, 2.2), (0.08, 0.9, 0.7), "window_glow")
    barn.build()


def build_coop():
    coop = Part("body")
    for sx in (-1, 1):
        for sy in (-1, 1):
            coop.box((sx * 0.9, sy * 0.7, 0.3), (0.12, 0.12, 0.6), "wood")
    coop.box((0, 0, 1.05), (2.0, 1.6, 0.9), "wood_light")
    coop.box((0, -0.81, 0.95), (0.4, 0.04, 0.5), "black")
    for sx in (-1, 1):
        coop.box((sx * 0.55, 0, 1.75), (1.25, 1.9, 0.1), "barn_red", rot=(0, sx * 0.6, 0))
    coop.box((0, -1.3, 0.38), (0.36, 1.2, 0.04), "wood", rot=(-0.55, 0, 0))
    coop.build()


def build_windmill():
    tower = Part("body", seed=21)
    tower.cone((0, 0, 3.2), 1.5, 0.9, 6.4, "windmill", segments=8)
    tower.cone((0, 0, 7.0), 1.15, 0.2, 1.4, "roof", segments=8)
    tower.box((0, -1.25, 0.8), (0.8, 0.3, 1.6), "wood")
    tower.box((0, -1.1, 4.0), (0.5, 0.2, 0.6), "window_glow")
    tower.cylinder((0, -0.9, 6.3), 0.18, 0.8, "metal", segments=6, rot=(math.pi / 2, 0, 0))
    tower.build()

    blades = Part("blades", pivot=(0, -1.35, 6.3))
    blades.cylinder((0, -1.35, 6.3), 0.28, 0.3, "wood", segments=6, rot=(math.pi / 2, 0, 0))
    for i in range(4):
        a = i * math.pi / 2
        c, s = math.cos(a), math.sin(a)
        blades.box((c * 1.9, -1.42, 6.3 + s * 1.9), (3.6, 0.06, 0.12), "wood", rot=(0, -a, 0))
        blades.box((c * 2.2 - s * 0.32, -1.46, 6.3 + s * 2.2 + c * 0.32), (2.8, 0.03, 0.55), "sail", rot=(0, -a, 0))
    blades.build()


def build_haybale():
    hay = Part("body")
    hay.cylinder((0, 0, 0.55), 0.55, 1.2, "hay", segments=10, rot=(0, math.pi / 2, 0))
    for x in (-0.3, 0.3):
        hay.cylinder((x, 0, 0.55), 0.56, 0.05, "hay_dark", segments=10, rot=(0, math.pi / 2, 0))
    hay.build()


def build_rock():
    rock = Part("body", seed=31)
    rock.ico((0, 0, 0.25), (0.7, 0.55, 0.45), "stone", subdiv=1, jitter=0.12)
    rock.ico((0.45, 0.2, 0.15), (0.35, 0.3, 0.25), "stone_dark", subdiv=1, jitter=0.06)
    rock.build()


def build_grass():
    """A small tuft of blades; the vertex shader sways it by model-space height."""
    tuft = Part("body", seed=41)
    rng = random.Random(41)
    for i in range(5):
        a = i / 5 * math.tau + rng.uniform(-0.3, 0.3)
        r = rng.uniform(0.03, 0.09)
        h = rng.uniform(0.28, 0.45)
        tilt = rng.uniform(0.15, 0.4)
        tuft.cone((math.cos(a) * r, math.sin(a) * r, h / 2), 0.035, 0.0, h, "grass" if i % 2 else "grass_tip",
                  segments=3, rot=(math.sin(a) * tilt, -math.cos(a) * tilt, a))
    tuft.build()


def build_flower():
    flower = Part("body", seed=51)
    flower.cone((0, 0, 0.17), 0.012, 0.012, 0.34, "stem", segments=3)
    for i in range(5):
        a = i / 5 * math.tau
        flower.box((math.cos(a) * 0.05, math.sin(a) * 0.05, 0.35), (0.06, 0.06, 0.02), "petal", rot=(0, 0, a))
    flower.box((0, 0, 0.36), (0.04, 0.04, 0.03), "hay")
    flower.build()


def build_pumpkin():
    pumpkin = Part("body", seed=61)
    pumpkin.ico((0, 0, 0.22), (0.32, 0.32, 0.22), "pumpkin", subdiv=1, jitter=0.015)
    pumpkin.cone((0, 0, 0.47), 0.03, 0.02, 0.1, "pumpkin_stem", segments=4)
    pumpkin.build()


def build_trough():
    trough = Part("body")
    trough.box((0, 0, 0.35), (1.6, 0.6, 0.1), "wood")
    for sx in (-1, 1):
        trough.box((sx * 0.75, 0, 0.45), (0.1, 0.6, 0.3), "wood")
        trough.box((sx * 0.6, 0, 0.15), (0.1, 0.5, 0.3), "wood")
    for sy in (-1, 1):
        trough.box((0, sy * 0.28, 0.45), (1.6, 0.06, 0.3), "wood_light")
    trough.box((0, 0, 0.5), (1.4, 0.46, 0.04), "hay")
    trough.build()


# --------------------------------------------------------------------------------------
# Shared prop helpers
# --------------------------------------------------------------------------------------
def gable_roof(part, w, d, wall_h, rise, mat, overhang=0.35, thickness=0.16, ridge_mat=None):
    """Two roof slabs over a w (X) by d (Y) footprint, ridge along Y."""
    pitch = math.atan2(rise, w / 2)
    slab = math.hypot(w / 2, rise) + overhang
    for sx in (-1, 1):
        part.box((sx * w / 4 * 1.02, 0, wall_h + rise / 2 + 0.08), (slab, d + 2 * overhang, thickness), mat,
                 rot=(0, sx * pitch, 0))
    part.box((0, 0, wall_h + rise + 0.03), (0.26, d + 2 * overhang + 0.02, 0.18), ridge_mat or mat)


def gable_ends(part, w, d, wall_h, rise, mat, steps=6):
    for sy in (-1, 1):
        for i in range(steps):
            frac = (i + 0.5) / steps
            part.box((0, sy * (d / 2 - 0.05), wall_h + frac * rise), (w * (1 - frac) + 0.05, 0.1, rise / steps), mat)


def hip_roof(part, w, d, base_z, layers, mat, overhang=0.5):
    """Stepped hipped roof: shrinking slabs (thatch / tiles)."""
    for i in range(layers):
        f = i / layers
        part.box((0, 0, base_z + i * 0.32), ((w + 2 * overhang) * (1 - f * 0.85), (d + 2 * overhang) * (1 - f * 0.55), 0.34),
                 mat, jitter=0.0)


def windmill_blades(pivot, sail_mat, arm_mat="wood", span=1.9):
    blades = Part("blades", pivot=pivot)
    x0, y0, z0 = pivot
    blades.cylinder((x0, y0, z0), 0.28, 0.3, arm_mat, segments=6, rot=(math.pi / 2, 0, 0))
    for i in range(4):
        a = i * math.pi / 2
        c, s = math.cos(a), math.sin(a)
        blades.box((c * span, y0 - 0.07, z0 + s * span), (span * 1.9, 0.06, 0.12), arm_mat, rot=(0, -a, 0))
        blades.box((c * (span + 0.3) - s * 0.32, y0 - 0.11, z0 + s * (span + 0.3) + c * 0.32),
                   (span * 1.45, 0.03, 0.55), sail_mat, rot=(0, -a, 0))
    blades.build()


def lantern_light(part, z, glow="flame_glow", cage="iron", size=0.22):
    part.box((0, 0, z), (size, size, size * 1.3), glow)
    part.box((0, 0, z + size * 0.75), (size * 1.4, size * 1.4, 0.05), cage)
    part.cone((0, 0, z + size * 0.95), size * 0.8, 0.02, size * 0.5, cage, segments=4, rot=(0, 0, math.pi / 4))
    part.box((0, 0, z - size * 0.7), (size * 1.2, size * 1.2, 0.05), cage)


# --------------------------------------------------------------------------------------
# Lanterns (light sources; the engine places a point light at the flame height)
# --------------------------------------------------------------------------------------
def build_lantern_classic():
    lamp = Part("body")
    lamp.box((0, 0, 1.1), (0.12, 0.12, 2.2), "wood")
    lamp.box((0, -0.25, 2.25), (0.08, 0.6, 0.08), "wood")
    lamp.box((0, -0.5, 2.18), (0.02, 0.02, 0.12), "iron")
    lamp.box((0, -0.5, 2.0), (0.2, 0.2, 0.26), "flame_glow")
    lamp.box((0, -0.5, 2.14), (0.26, 0.26, 0.04), "iron")
    lamp.box((0, -0.5, 1.86), (0.26, 0.26, 0.04), "iron")
    lamp.build()


def build_lamp_indian():
    lamp = Part("body", seed=5)
    lamp.box((0, 0, 0.12), (0.5, 0.5, 0.24), "stone")
    lamp.cone((0, 0, 1.0), 0.14, 0.1, 1.6, "temple_white", segments=8)
    lamp.cylinder((0, 0, 1.85), 0.26, 0.1, "brass", segments=10)
    lamp.cone((0, 0, 1.97), 0.2, 0.08, 0.14, "brass", segments=10)
    lamp.box((0, 0, 2.1), (0.12, 0.12, 0.18), "flame_glow")
    lamp.box((0, 0, 1.55), (0.3, 0.3, 0.05), "marigold")
    lamp.build()


def build_lamp_french():
    lamp = Part("body")
    lamp.cylinder((0, 0, 0.15), 0.2, 0.3, "iron", segments=8)
    lamp.cylinder((0, 0, 1.3), 0.06, 2.3, "iron", segments=6)
    lamp.box((0, 0, 2.25), (0.3, 0.3, 0.04), "iron")
    lantern_light(lamp, 2.42, size=0.24)
    lamp.build()


def build_toro():
    """Japanese stone lantern (ishi-doro)."""
    toro = Part("body", seed=8)
    toro.box((0, 0, 0.08), (0.6, 0.6, 0.16), "granite")
    toro.cylinder((0, 0, 0.5), 0.12, 0.7, "granite", segments=6)
    toro.box((0, 0, 0.9), (0.52, 0.52, 0.12), "granite")
    toro.box((0, 0, 1.12), (0.36, 0.36, 0.32), "granite")
    for a in range(4):
        ang = a * math.pi / 2
        toro.box((math.cos(ang) * 0.17, math.sin(ang) * 0.17, 1.12), (0.12, 0.12, 0.18), "shoji_glow",
                 rot=(0, 0, ang))
    toro.box((0, 0, 1.12), (0.2, 0.2, 0.2), "flame_glow")
    toro.cone((0, 0, 1.42), 0.48, 0.08, 0.28, "granite", segments=6)
    toro.ico((0, 0, 1.6), 0.08, "granite")
    toro.build()


# --------------------------------------------------------------------------------------
# Indian village
# --------------------------------------------------------------------------------------
def build_cow_zebu():
    """Humped zebu with long drooping ears and painted horns (same rig as the cow)."""
    body = Part("body")
    body.box((0, 0, 1.02), (0.7, 1.6, 0.7), "zebu")
    body.box((0, -0.5, 1.48), (0.42, 0.42, 0.32), "zebu_dark")   # hump
    body.box((0, -0.75, 0.72), (0.18, 0.3, 0.32), "zebu")        # dewlap
    body.box((0, 0.1, 1.38), (0.62, 0.7, 0.04), "marigold")      # festive cloth
    body.build()

    head = Part("head", pivot=(0, -0.8, 1.2))
    head.box((0, -1.0, 1.25), (0.38, 0.52, 0.4), "zebu")
    head.box((0, -1.27, 1.13), (0.36, 0.16, 0.24), "zebu_dark")
    for sx in (-1, 1):
        head.box((sx * 0.07, -1.355, 1.14), (0.05, 0.02, 0.06), "nose")
        head.cone((sx * 0.14, -0.92, 1.58), 0.05, 0.02, 0.36, "saffron", segments=5, rot=(0, sx * 0.35, 0))
        head.box((sx * 0.26, -0.98, 1.2), (0.08, 0.12, 0.3), "zebu", rot=(0, sx * 0.3, 0))
    head.box((0, -0.82, 1.08), (0.44, 0.06, 0.06), "marigold")   # garland
    eyes(head, 0.12, -1.25, 1.33, size=0.05)
    head.build()

    quad_legs(0.23, -0.58, 0.58, 0.68, 0.15, "zebu", "hoof", foot_h=0.09)

    tail = Part("tail", pivot=(0, 0.8, 1.3))
    tail.box((0, 0.82, 0.98), (0.05, 0.05, 0.62), "zebu")
    tail.box((0, 0.82, 0.63), (0.09, 0.09, 0.14), "black")
    tail.build()


def build_house_indian():
    """Mud-walled village house with a clay tile roof, veranda and a blue door."""
    house = Part("body", seed=13)
    w, d, h = 6.0, 7.0, 3.0
    house.box((0, 0.4, h / 2), (w, d, h), "mud")
    house.box((0, 0.4, 0.25), (w + 0.1, d + 0.1, 0.5), "mud_dark")
    gable_ends(house, w, d - 0.8, h, 1.4, "mud")
    gable_roof(house, w, 8.0, h, 1.4, "terracotta", overhang=0.4, ridge_mat="clay")
    # Veranda on the door side (-Y) under the roof overhang.
    house.box((0, -3.55, 0.12), (w, 1.1, 0.24), "mud_dark")
    for x in (-2.6, -0.9, 0.9, 2.6):
        house.cylinder((x, -3.8, 1.5), 0.1, 3.0, "wood", segments=6)
    house.box((0, -3.1, 1.2), (1.2, 0.1, 2.2), "door_blue")
    house.box((0, -3.12, 2.35), (1.5, 0.1, 0.12), "ochre")
    for x in (-2.0, 2.0):
        house.box((x, -3.12, 1.7), (0.8, 0.1, 0.7), "window_glow")
        house.box((x, -3.14, 1.7), (0.06, 0.1, 0.7), "wood")
    for sx in (-1, 1):
        house.box((sx * (w / 2 + 0.04), 0.8, 1.7), (0.08, 0.8, 0.7), "window_glow")
    # Painted border and a marigold garland over the door.
    house.box((0, -3.07, 2.75), (w - 0.2, 0.06, 0.12), "temple_white")
    for i in range(7):
        house.ico((-0.6 + i * 0.2, -3.2, 2.48 - 0.12 * math.sin(i / 6 * math.pi)), 0.06, "marigold")
    house.build()


def build_well_indian():
    """Stone step well with a rope pulley (the pulley spins)."""
    well = Part("body", seed=17)
    well.cylinder((0, 0, 0.45), 1.25, 0.9, "stone", segments=12)
    well.cylinder((0, 0, 0.92), 1.32, 0.12, "stone_dark", segments=12)
    well.cylinder((0, 0, 0.93), 1.0, 0.13, "black", segments=12)
    for sy in (-1, 1):
        well.box((0, sy * 1.15, 1.8), (0.18, 0.18, 1.9), "wood")
    well.cylinder((0, 0, 2.65), 0.06, 2.5, "wood", segments=6, rot=(math.pi / 2, 0, 0))
    well.box((0.4, 0, 1.7), (0.02, 0.02, 1.6), "hay_dark")
    well.cylinder((0.4, 0, 1.0), 0.16, 0.3, "brass", segments=8)
    well.build()

    pulley = Part("blades", pivot=(0, 0, 2.65))
    pulley.cylinder((0, 0, 2.65), 0.42, 0.12, "wood_light", segments=10, rot=(math.pi / 2, 0, 0))
    for i in range(3):
        pulley.box((0, 0, 2.65), (0.8, 0.13, 0.06), "wood", rot=(0, i * math.pi / 3, 0))
    pulley.build()


def build_coop_indian():
    coop = Part("body", seed=19)
    for sx in (-1, 1):
        for sy in (-1, 1):
            coop.box((sx * 0.85, sy * 0.65, 0.35), (0.1, 0.1, 0.7), "bamboo_dark")
    coop.box((0, 0, 1.0), (1.8, 1.4, 0.7), "mud")
    coop.box((0, -0.71, 0.95), (0.4, 0.04, 0.45), "black")
    coop.cone((0, 0, 1.75), 1.45, 0.05, 0.9, "thatch", segments=8, jitter=0.03)
    coop.box((0, -1.25, 0.38), (0.36, 1.1, 0.04), "bamboo", rot=(-0.55, 0, 0))
    coop.build()


def build_fence_bamboo():
    fence = Part("body")
    for x in (-1.0, 1.0):
        fence.cylinder((x, 0, 0.55), 0.07, 1.1, "bamboo_dark", segments=6)
    for z in (0.35, 0.65, 0.95):
        fence.cylinder((0, 0, z), 0.04, 2.05, "bamboo", segments=6, rot=(0, math.pi / 2, 0))
    for x in (-0.5, 0.0, 0.5):
        fence.box((x, 0.03, 0.65), (0.03, 0.03, 0.7), "hay_dark", rot=(0, 0.6, 0))
    fence.build()


def build_palm():
    palm = Part("body", seed=23)
    rng = random.Random(23)
    x = y = 0.0
    z = 0.0
    lean = 0.12
    for i in range(7):
        palm.cone((x, y, z + 0.45), 0.2 - i * 0.012, 0.18 - i * 0.012, 0.9, "palm_trunk", segments=6,
                  rot=(0, lean * i * 0.5, 0))
        x += math.sin(lean * i * 0.5) * 0.9
        z += math.cos(lean * i * 0.5) * 0.88
    for k in range(9):
        a = k / 9 * math.tau + rng.uniform(-0.2, 0.2)
        ca, sa = math.cos(a), math.sin(a)
        for j in range(4):
            r = 0.45 + j * 0.55
            droop = 0.1 + j * j * 0.12
            palm.box((x + ca * r, y + sa * r, z - droop), (0.62, 0.36 - j * 0.06, 0.04), "palm_leaf",
                     rot=(0, 0.25 + j * 0.25, a))
    palm.ico((x, y, z - 0.1), 0.22, "palm_trunk")
    for k in range(3):
        palm.ico((x + 0.2 * math.cos(k * 2.1), y + 0.2 * math.sin(k * 2.1), z - 0.3), 0.11, "bark")
    palm.build()


def build_banyan():
    tree = Part("body", seed=29)
    rng = random.Random(29)
    tree.cone((0, 0, 1.4), 0.55, 0.4, 2.8, "bark", segments=7)
    for (x, y, z, r) in ((0, 0, 3.6, 2.2), (1.7, 0.6, 3.2, 1.6), (-1.6, -0.6, 3.3, 1.7), (0.5, -1.7, 3.4, 1.5),
                         (-0.6, 1.7, 3.5, 1.5), (0, 0, 4.6, 1.5)):
        tree.ico((x, y, z), (r, r, r * 0.6), "banyan_leaf", subdiv=1, jitter=0.15)
    for k in range(9):  # aerial roots
        a = rng.uniform(0, math.tau)
        r = rng.uniform(1.0, 2.4)
        tree.box((math.cos(a) * r, math.sin(a) * r, 1.4), (0.07, 0.07, 2.8), "bark")
    tree.build()


def build_haystack():
    stack = Part("body", seed=31)
    stack.cone((0, 0, 0.9), 1.1, 0.25, 1.8, "hay", segments=9, jitter=0.04)
    stack.cone((0, 0, 2.0), 0.35, 0.0, 0.5, "hay_dark", segments=9)
    stack.cylinder((0, 0, 2.3), 0.04, 0.4, "wood", segments=4)
    stack.build()


def build_cart():
    """Bullock cart: plank bed, big spoked wheels, shaft."""
    cart = Part("body")
    cart.box((0, 0, 0.95), (1.4, 2.2, 0.1), "wood")
    for sx in (-1, 1):
        cart.box((sx * 0.68, 0, 1.15), (0.06, 2.2, 0.35), "wood_light")
        cart.cylinder((sx * 0.85, 0.2, 0.75), 0.75, 0.1, "wood", segments=12, rot=(0, math.pi / 2, 0))
        cart.cylinder((sx * 0.87, 0.2, 0.75), 0.6, 0.11, "dark_wood", segments=12, rot=(0, math.pi / 2, 0))
        for i in range(4):
            cart.box((sx * 0.9, 0.2, 0.75), (0.06, 1.2, 0.07), "wood_light", rot=(i * math.pi / 4, 0, 0))
    cart.box((0, -1.8, 0.75), (0.12, 1.6, 0.1), "wood", rot=(0.3, 0, 0))
    cart.box((0, 0.3, 1.25), (1.1, 1.2, 0.5), "hay")
    cart.build()


def build_shrine():
    shrine = Part("body", seed=37)
    shrine.box((0, 0, 0.3), (1.8, 1.8, 0.6), "temple_white")
    shrine.box((0, 0, 1.25), (1.2, 1.2, 1.3), "temple_white")
    shrine.box((0, -0.61, 1.15), (0.5, 0.04, 0.8), "black")
    shrine.box((0, -0.62, 1.0), (0.14, 0.04, 0.14), "flame_glow")
    for i, (wd, h) in enumerate(((1.1, 0.5), (0.8, 0.45), (0.5, 0.4))):
        shrine.cone((0, 0, 2.1 + i * 0.42), wd * 0.72, wd * 0.5, h, "temple_white", segments=8)
    shrine.ico((0, 0, 3.25), 0.14, "brass")
    shrine.cylinder((0, 0, 3.7), 0.025, 0.9, "wood", segments=4)
    shrine.box((0.22, 0, 3.95), (0.42, 0.02, 0.28), "saffron")
    shrine.build()


def build_pot():
    pot = Part("body", seed=41)
    pot.ico((0, 0, 0.28), (0.3, 0.3, 0.26), "clay", subdiv=1)
    pot.cylinder((0, 0, 0.55), 0.14, 0.1, "clay", segments=8)
    pot.box((0, 0, 0.3), (0.62, 0.62, 0.04), "temple_white", rot=(0, 0, math.pi / 4))
    pot.build()


# --------------------------------------------------------------------------------------
# French countryside
# --------------------------------------------------------------------------------------
def build_farmhouse_french():
    house = Part("body", seed=43)
    w, d, h = 6.0, 8.0, 3.8
    house.box((0, 0, h / 2), (w, d, h), "limestone")
    for i in range(14):  # exposed stones
        house.box((house.rng.uniform(-w / 2, w / 2), -d / 2 - 0.02, house.rng.uniform(0.3, h - 0.3)),
                  (0.35, 0.05, 0.2), "limestone_dark")
    gable_ends(house, w, d, h, 1.6, "limestone")
    gable_roof(house, w, d, h, 1.6, "roof_tile", overhang=0.3, ridge_mat="clay")
    house.box((1.8, 2.2, h + 1.4), (0.6, 0.6, 1.6), "limestone_dark")  # chimney
    house.box((0, -d / 2 - 0.06, 1.1), (1.2, 0.1, 2.2), "dark_wood")
    house.box((0, -d / 2 - 0.08, 2.3), (1.4, 0.12, 0.15), "limestone_dark")
    for x, z in ((-1.9, 1.5), (1.9, 1.5), (-1.9, 3.0), (1.9, 3.0), (0.0, 3.0)):
        house.box((x, -d / 2 - 0.05, z), (0.7, 0.1, 0.8), "window_glow")
        for sx in (-1, 1):
            house.box((x + sx * 0.55, -d / 2 - 0.09, z), (0.36, 0.06, 0.86), "shutter")
    for sx in (-1, 1):
        house.box((sx * (w / 2 + 0.04), 1.0, 1.6), (0.08, 0.7, 0.8), "window_glow")
    for i in range(6):  # lavender at the door
        house.cone((-1.2 + (i % 3) * 0.3 - (0 if i < 3 else 1.9) + 2.4 * (i >= 3), -d / 2 - 0.5, 0.25), 0.16, 0.05,
                   0.5, "lavender", segments=5)
    house.build()


def build_windmill_stone():
    tower = Part("body", seed=47)
    tower.cone((0, 0, 3.0), 1.55, 1.25, 6.0, "limestone", segments=10, jitter=0.02)
    tower.cone((0, 0, 6.6), 1.4, 0.1, 1.5, "thatch", segments=10)
    tower.box((0, -1.4, 0.9), (0.8, 0.25, 1.8), "dark_wood")
    tower.box((0, -1.3, 3.6), (0.45, 0.2, 0.55), "window_glow")
    tower.cylinder((0, -1.0, 6.0), 0.18, 0.8, "dark_wood", segments=6, rot=(math.pi / 2, 0, 0))
    tower.build()
    windmill_blades((0, -1.45, 6.0), "sail", arm_mat="dark_wood", span=2.0)


def build_fence_stone():
    """Low dry-stone wall section."""
    wall = Part("body", seed=53)
    rng = random.Random(53)
    for row, z in enumerate((0.15, 0.42, 0.68)):
        x = -1.05 + (0.15 if row % 2 else 0.0)
        while x < 1.0:
            length = rng.uniform(0.3, 0.5)
            wall.box((min(x + length / 2, 1.0 - length / 2), 0, z), (length, 0.42 - row * 0.05, 0.28),
                     "limestone" if rng.random() < 0.6 else "limestone_dark", jitter=0.02)
            x += length + 0.02
    wall.box((0, 0, 0.88), (2.05, 0.3, 0.1), "limestone_dark")
    wall.build()


def build_cypress():
    tree = Part("body", seed=59)
    tree.cone((0, 0, 0.4), 0.18, 0.14, 0.8, "bark", segments=6)
    tree.ico((0, 0, 3.0), (0.75, 0.75, 2.6), "cypress", subdiv=1, jitter=0.06)
    tree.ico((0, 0, 5.3), (0.38, 0.38, 0.9), "cypress", subdiv=1, jitter=0.04)
    tree.build()


def build_olive():
    tree = Part("body", seed=61)
    tree.cone((0, 0, 0.7), 0.32, 0.18, 1.4, "olive_bark", segments=6, rot=(0.15, 0, 0), jitter=0.04)
    tree.cone((0.3, 0.1, 1.6), 0.14, 0.08, 1.0, "olive_bark", segments=5, rot=(0, 0.6, 0))
    tree.cone((-0.3, -0.1, 1.6), 0.14, 0.08, 1.0, "olive_bark", segments=5, rot=(0, -0.6, 0))
    for (x, y, z, r) in ((0.7, 0.2, 2.3, 0.9), (-0.7, -0.2, 2.3, 0.95), (0, 0.4, 2.7, 0.9), (0.1, -0.5, 2.5, 0.8)):
        tree.ico((x, y, z), (r, r, r * 0.7), "olive_leaf", subdiv=1, jitter=0.1)
    tree.build()


def build_lavender():
    bush = Part("body", seed=67)
    rng = random.Random(67)
    bush.ico((0, 0, 0.18), (0.4, 0.4, 0.2), "olive_leaf", subdiv=1, jitter=0.03)
    for i in range(14):
        a = rng.uniform(0, math.tau)
        r = rng.uniform(0, 0.32)
        bush.cone((math.cos(a) * r, math.sin(a) * r, 0.45), 0.04, 0.015, 0.28, "lavender", segments=4)
    bush.build()


def build_barrel():
    barrel = Part("body")
    barrel.cone((0, 0, 0.25), 0.3, 0.36, 0.5, "barrel", segments=10)
    barrel.cone((0, 0, 0.75), 0.36, 0.3, 0.5, "barrel", segments=10)
    for z in (0.12, 0.5, 0.88):
        barrel.cylinder((0, 0, z), 0.37 if z == 0.5 else 0.33, 0.05, "iron", segments=10)
    barrel.build()


# --------------------------------------------------------------------------------------
# Japanese village
# --------------------------------------------------------------------------------------
def build_minka():
    house = Part("body", seed=71)
    w, d, h = 6.0, 7.6, 2.8
    house.box((0, 0, 0.3), (w + 0.6, d + 0.6, 0.6), "granite")
    house.box((0, 0, 0.3 + h / 2), (w, d, h), "plaster")
    for x in (-3.0, -1.5, 0.0, 1.5, 3.0):  # timber frame
        for sy in (-1, 1):
            house.box((x, sy * (d / 2 + 0.02), 0.3 + h / 2), (0.16, 0.06, h), "dark_wood")
    for y in (-3.8, -1.9, 0.0, 1.9, 3.8):
        for sx in (-1, 1):
            house.box((sx * (w / 2 + 0.02), y, 0.3 + h / 2), (0.06, 0.16, h), "dark_wood")
    house.box((0, -d / 2 - 0.03, 0.3 + h - 0.2), (w + 0.05, 0.06, 0.16), "dark_wood")
    # Shoji panels glow at night.
    for x in (-2.25, -0.75, 0.75, 2.25):
        house.box((x, -d / 2 - 0.04, 1.3), (1.2, 0.05, 1.6), "shoji_glow")
    for sx in (-1, 1):
        house.box((sx * (w / 2 + 0.04), 1.0, 1.5), (0.05, 1.5, 1.2), "shoji_glow")
    # Engawa veranda.
    house.box((0, -d / 2 - 0.5, 0.55), (w, 0.9, 0.1), "wood")
    # Massive thatched hip roof.
    hip_roof(house, w, d, 0.3 + h + 0.15, 6, "thatch_dark", overhang=0.7)
    house.box((0, 0, 0.3 + h + 2.15), (0.5, d * 0.5, 0.3), "jp_roof")
    house.build()


def build_pagoda():
    pagoda = Part("body", seed=73)
    pagoda.box((0, 0, 0.25), (3.0, 3.0, 0.5), "granite")
    z = 0.5
    size = 2.2
    for tier in range(3):
        pagoda.box((0, 0, z + 0.6), (size, size, 1.2), "torii_red" if tier == 0 else "plaster")
        pagoda.box((0, -size / 2 - 0.02, z + 0.6), (size * 0.5, 0.05, 0.7), "shoji_glow")
        roof_w = size + 1.2
        pagoda.box((0, 0, z + 1.3), (roof_w, roof_w, 0.18), "jp_roof")
        pagoda.cone((0, 0, z + 1.55), roof_w * 0.62, size * 0.35, 0.4, "jp_roof", segments=4,
                    rot=(0, 0, math.pi / 4))
        z += 1.75
        size *= 0.78
    pagoda.cylinder((0, 0, z + 0.6), 0.06, 1.4, "brass", segments=6)
    for i in range(5):
        pagoda.cylinder((0, 0, z + 0.1 + i * 0.22), 0.16, 0.05, "brass", segments=8)
    pagoda.build()


def build_fence_bamboo_jp():
    """Yotsume-gaki lattice fence: dark posts with tied bamboo grid."""
    fence = Part("body")
    for x in (-1.0, 1.0):
        fence.box((x, 0, 0.6), (0.12, 0.12, 1.2), "dark_wood")
    for z in (0.3, 0.65, 1.0):
        fence.cylinder((0, 0, z), 0.03, 2.05, "bamboo", segments=6, rot=(0, math.pi / 2, 0))
    for x in (-0.66, -0.33, 0.0, 0.33, 0.66):
        fence.cylinder((x, 0.04, 0.6), 0.025, 1.1, "bamboo_dark", segments=6)
    fence.build()


def build_torii():
    gate = Part("body")
    for sx in (-1, 1):
        gate.cylinder((sx * 2.2, 0, 2.1), 0.2, 4.2, "torii_red", segments=8)
        gate.cylinder((sx * 2.2, 0, 0.15), 0.26, 0.3, "iron", segments=8)
    gate.box((0, 0, 3.4), (5.0, 0.24, 0.24), "torii_red")
    gate.box((0, 0, 4.25), (6.0, 0.36, 0.26), "torii_red")
    gate.box((0, 0, 4.45), (6.4, 0.42, 0.16), "iron")
    gate.box((0, 0, 3.85), (0.3, 0.16, 0.7), "torii_red")
    gate.build()


def build_bamboo():
    grove = Part("body", seed=79)
    rng = random.Random(79)
    for i in range(7):
        a = rng.uniform(0, math.tau)
        r = rng.uniform(0.0, 0.45)
        h = rng.uniform(3.0, 4.8)
        x, y = math.cos(a) * r, math.sin(a) * r
        grove.cylinder((x, y, h / 2), 0.05, h, "bamboo_dark" if i % 2 else "bamboo", segments=5)
        for k in range(3):
            grove.box((x + 0.15, y, h * (0.6 + k * 0.13)), (0.45, 0.08, 0.02), "leaf_light",
                      rot=(0, -0.4, rng.uniform(0, math.tau)))
    grove.build()


def build_sakura():
    tree = Part("body", seed=83)
    tree.cone((0, 0, 1.0), 0.26, 0.16, 2.0, "dark_wood", segments=6, rot=(0.1, 0, 0))
    tree.cone((0.45, 0, 2.1), 0.1, 0.06, 1.2, "dark_wood", segments=5, rot=(0, 0.8, 0))
    tree.cone((-0.45, 0.1, 2.1), 0.1, 0.06, 1.2, "dark_wood", segments=5, rot=(0, -0.8, 0))
    for (x, y, z, r, m) in ((0, 0, 2.9, 1.35, "sakura"), (1.1, 0.2, 2.6, 0.95, "sakura_light"),
                            (-1.1, -0.2, 2.6, 1.0, "sakura"), (0.2, 0.9, 3.2, 0.85, "sakura_light"),
                            (-0.2, -0.9, 3.1, 0.85, "sakura")):
        tree.ico((x, y, z), (r, r, r * 0.75), m, subdiv=1, jitter=0.1)
    tree.build()


def build_pine_japanese():
    tree = Part("body", seed=89)
    tree.cone((0, 0, 0.8), 0.24, 0.18, 1.6, "dark_wood", segments=6, rot=(0.25, 0, 0))
    tree.cone((0.2, 0.5, 2.0), 0.16, 0.1, 1.4, "dark_wood", segments=5, rot=(-0.35, 0.3, 0))
    for (x, y, z, r) in ((0.5, 0.9, 2.8, 1.2), (-0.8, 0.2, 2.2, 1.0), (0.9, -0.3, 1.9, 0.9), (0.1, 0.6, 3.5, 0.8)):
        tree.ico((x, y, z), (r, r, r * 0.35), "jp_pine", subdiv=1, jitter=0.06)
    tree.build()


ASSETS = {
    "dog": build_dog, "sheep": build_sheep, "pig": build_pig, "cow": build_cow,
    "chicken": build_chicken, "fox": build_fox, "tree_oak": build_tree_oak,
    "tree_pine": build_tree_pine, "fence": build_fence, "post": build_post,
    "barn": build_barn, "coop": build_coop, "windmill": build_windmill,
    "haybale": build_haybale, "rock": build_rock, "grass": build_grass,
    "flower": build_flower, "pumpkin": build_pumpkin, "trough": build_trough,
    # Lanterns.
    "lantern_classic": build_lantern_classic, "lamp_indian": build_lamp_indian,
    "lamp_french": build_lamp_french, "toro": build_toro,
    # Indian village.
    "cow_zebu": build_cow_zebu, "house_indian": build_house_indian, "well_indian": build_well_indian,
    "coop_indian": build_coop_indian, "fence_bamboo": build_fence_bamboo, "palm": build_palm,
    "banyan": build_banyan, "haystack": build_haystack, "cart": build_cart, "shrine": build_shrine,
    "pot": build_pot,
    # French countryside.
    "farmhouse_french": build_farmhouse_french, "windmill_stone": build_windmill_stone,
    "fence_stone": build_fence_stone, "cypress": build_cypress, "olive": build_olive,
    "lavender": build_lavender, "barrel": build_barrel,
    # Japanese village.
    "minka": build_minka, "pagoda": build_pagoda, "fence_bamboo_jp": build_fence_bamboo_jp,
    "torii": build_torii, "bamboo": build_bamboo, "sakura": build_sakura,
    "pine_japanese": build_pine_japanese,
}


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out_dir = os.path.abspath(argv[0] if argv else "assets/models")
    only = set(argv[1:])
    os.makedirs(out_dir, exist_ok=True)
    for name, builder in ASSETS.items():
        if only and name not in only:
            continue
        reset_scene()
        builder()
        export(out_dir, name)


if __name__ == "__main__":
    main()
