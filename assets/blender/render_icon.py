"""Renders the launcher icon (Biscuit the corgi) at every Android mipmap density.

Usage: blender -b --python assets/blender/render_icon.py -- assets/models android/app/src/main/res
"""
import math
import os
import sys

import bpy

argv = sys.argv[sys.argv.index("--") + 1:]
model_dir, res_dir = argv[0], argv[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

bpy.ops.import_scene.gltf(filepath=os.path.join(model_dir, "dog.glb"))
for obj in bpy.context.selected_objects:
    obj.rotation_euler.z += math.radians(-30)

cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
cam.location = (0.12, -1.75, 0.82)
cam.rotation_euler = (math.radians(76), 0, math.radians(4))
cam_data.lens = 72
scene.camera = cam

scene.render.engine = "BLENDER_WORKBENCH"
shading = scene.display.shading
shading.light = "STUDIO"
shading.color_type = "MATERIAL"
shading.show_shadows = False
shading.background_type = "VIEWPORT"
shading.background_color = (0.45, 0.75, 0.32)
scene.world = bpy.data.worlds.new("w")
scene.render.film_transparent = False
scene.view_settings.view_transform = "Standard"

sizes = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
for density, size in sizes.items():
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.filepath = os.path.abspath(os.path.join(res_dir, f"mipmap-{density}", "ic_launcher.png"))
    bpy.ops.render.render(write_still=True)
