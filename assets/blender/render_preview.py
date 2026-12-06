"""Renders a lineup of the exported models to a PNG (used for docs/preview.png).

Usage: blender -b --python assets/blender/render_preview.py -- assets/models docs/preview.png
"""
import math
import os
import sys

import bpy

argv = sys.argv[sys.argv.index("--") + 1:]
model_dir, out_path = argv[0], argv[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

lineup = [("cow", -0.4), ("sheep", 1.5), ("pig", 2.9), ("dog", 4.1), ("fox", 5.2), ("chicken", 6.2)]
for name, x in lineup:
    bpy.ops.import_scene.gltf(filepath=os.path.join(model_dir, name + ".glb"))
    for obj in bpy.context.selected_objects:
        obj.location.x += x
        obj.rotation_euler.z += math.radians(-35)

cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
cam.location = (2.9, -9.5, 2.4)
cam.rotation_euler = (math.radians(82), 0, 0)
cam_data.lens = 40
scene.camera = cam

sun_data = bpy.data.lights.new("sun", "SUN")
sun_data.energy = 4
sun = bpy.data.objects.new("sun", sun_data)
sun.rotation_euler = (math.radians(50), math.radians(10), math.radians(30))
scene.collection.objects.link(sun)

scene.render.engine = "BLENDER_WORKBENCH"
shading = scene.display.shading
shading.light = "STUDIO"
shading.color_type = "MATERIAL"
shading.show_shadows = True
shading.background_type = "VIEWPORT"
shading.background_color = (0.55, 0.72, 0.9)
shading.show_cavity = False
scene.world = bpy.data.worlds.new("w")
scene.render.resolution_x, scene.render.resolution_y = 1400, 520
scene.render.film_transparent = False
scene.render.filepath = os.path.abspath(out_path)
bpy.ops.render.render(write_still=True)
