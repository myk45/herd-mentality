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
}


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
    barn.box((0, -d / 2 - 0.1, h + 0.55), (0.85, 0.1, 0.68), "black")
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
    tower.box((0, -1.1, 4.0), (0.5, 0.2, 0.6), "black")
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


ASSETS = {
    "dog": build_dog, "sheep": build_sheep, "pig": build_pig, "cow": build_cow,
    "chicken": build_chicken, "fox": build_fox, "tree_oak": build_tree_oak,
    "tree_pine": build_tree_pine, "fence": build_fence, "post": build_post,
    "barn": build_barn, "coop": build_coop, "windmill": build_windmill,
    "haybale": build_haybale, "rock": build_rock, "grass": build_grass,
    "flower": build_flower, "pumpkin": build_pumpkin, "trough": build_trough,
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
