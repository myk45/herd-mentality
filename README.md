# Herd Mentality

**A corgi's race against the storm.** Biscuit the corgi has until dusk to herd every sheep,
pig, cow and chicken into its matching pen, before the storm rolls in and a hungry fox
raids the flock.

A native C++20 game for **Linux/desktop (OpenGL 3.3)** and **Android (OpenGL ES 3.0, NDK)**,
on a small custom engine. Every 3D asset is modelled procedurally in Blender by a Python
script, and every sound and the music are synthesized at startup. The game ships no image
or audio files.

**Features:**

* **Ray-traced lighting.** Screen-space ray-traced water reflections, ray-marched ambient
  occlusion, and ray-marched volumetric light shafts through the shadow map. All of it runs
  on an HDR pipeline with bloom, ACES tone mapping and FXAA.
* **Night mode.** Moonlight, stars, lanterns that light the farm with real point lights,
  a collar lamp on the dog, fireflies and crickets.
* **Jumping.** Space makes Biscuit leap. Pen fences can be hopped (a shortcut into a pen),
  but the outer farm fence cannot.
* **Four villages** to choose from at the start: Classic farm, **Indian village** (mud houses,
  palms, banyans, a step well, zebu cattle, sitar and tabla music), **French countryside**
  (stone farmhouse and windmill, cypress, lavender, an accordion waltz) and **Japanese
  village** (minka, pagoda, torii, cherry blossoms, stone lanterns, koto and shakuhachi).
* **Android version.** Native C++ with touch controls and an on-screen FPS counter. See
  *Android* below.

![Japanese village at night](docs/night_japanese.png)

| French countryside at night | Indian village |
|---|---|
| ![French night](docs/night_french.png) | ![Indian village](docs/day_indian.png) |

| Start menu | Classic farm |
|---|---|
| ![Menu](docs/menu.png) | ![Classic](docs/gameplay.png) |

| Storm at dusk | The fox comes for the chickens |
|---|---|
| ![Storm](docs/storm.png) | ![Fox](docs/fox.png) |

![Cast, modelled in Blender](docs/animals.png)

## How to play

Each day you have a few minutes of daylight. Steer the animals through the gate of their
own pen (the spinning miniature on the sign post shows which pen is whose). Pen enough of
them before the storm to survive the day. Each new day brings more animals and a bolder fox.

* **Sheep** flock tightly. Move the whole group at once.
* **Pigs** wander off on their own.
* **Cows** are slow and stubborn. They barely react unless you bark.
* **Chickens** panic and scatter. The **fox** sneaks in from the woods to snatch them.
  Bark at it or chase it down to make it drop its prize.

Penning animals in quick succession builds a **combo multiplier**. Bringing everyone home
early earns a time bonus, and a perfect day earns a bonus too.

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Run | WASD / arrows | Left stick |
| Sprint (uses stamina) | Shift | RB |
| Sneak (animals stay calmer) | Ctrl / C | LB |
| Jump (hop pen fences) | Space | A |
| Bark (scatters animals, scares the fox) | F / left click | X |
| Breathe fire (burns animals in front; recharges in 10 s) | G / right click | Y |
| Orbit camera / zoom | Mouse, Q / E / wheel | Right stick |
| Pause | Esc | Back |
| Toggle ray-traced effects | F4 | |
| Fullscreen, detailed stats (FPS is always shown), screenshot | F11, F3, F12 | |

On the start menu, pick the village, day or night, and graphics quality (Ray-traced or
Fast) with the arrow keys or the mouse.

**Touch (Android):** drag anywhere on the left half to move with a floating joystick, drag
on the right half to turn the camera, and use the JUMP, BARK, RUN and FIRE buttons. Tap II to
pause.

## Building

Requirements: a C++20 compiler (GCC 13+, Clang 16+, MSVC 2022), CMake 3.20+, SDL2 and GLM.

```bash
# Ubuntu / Debian
sudo apt install build-essential cmake libsdl2-dev libglm-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/herd_mentality
```

The binary finds `assets/` through `$HM_ASSET_DIR`, then next to the executable, then in
the source tree. `cmake --install build --prefix dist` produces a self-contained folder.

Useful flags (`--help` lists them all):

```bash
./build/herd_mentality --benchmark 15 --progress 0.8   # uncapped FPS during the storm
./build/herd_mentality --autopilot --skip-title        # watch the herding AI play
./build/herd_mentality --day 3 --no-vsync
./build/herd_mentality --theme indian --night        # also: classic, french, japanese
./build/herd_mentality --fast                         # skip the ray-marched effects
```

## Android

Download `herd-mentality.apk` from the
[latest release](https://github.com/myk45/herd-mentality/releases/latest) and open it on the
phone (allow installing from your browser or file manager), or run
`adb install herd-mentality.apk`. Android 7.0 or newer with OpenGL ES 3.0 is required. The APK
contains native arm64-v8a and x86_64 code.

To build it yourself you need JDK 17 and the Android SDK with NDK 26.3.11579264:

```bash
cd android
keytool -genkeypair -keystore herd-release.keystore -storepass herdmentality \
        -keypass herdmentality -alias herd -keyalg RSA -validity 10000 -dname "CN=you"
./gradlew assembleRelease        # -> app/build/outputs/apk/release/app-release.apk
```

The Gradle project builds SDL2 from source and compiles the same `src/` tree into
`libmain.so`. `HM_KEYSTORE` and `HM_KEYSTORE_PASSWORD` select a different signing key. On
phones the renderer keeps the ray-marched effects on but runs them at a lower internal
resolution, with a smaller shadow map and less grass.

### Performance

Measured on the development laptop, using the **integrated** Intel Raptor Lake UHD GPU
(Mesa) at 1600×900 with 4× MSAA, vsync off, during the day-1 storm (18 animals, the dog and
the fox, rain and lightning, about 10k swaying grass instances):

```
benchmark: 1365 frames over 15.0s | avg 90.9 FPS | 1% low 72.4 FPS
```

That is about three times the 30 FPS target. A frame is about 100 instanced draw calls
(shadow and main passes combined) covering about 11k instances.

## Regenerating the 3D assets

The `.glb` files in `assets/models/` (48 models: animals, buildings and props for the
four villages) are generated from code and committed, so Blender is only needed if you
change them:

```bash
blender -b --python assets/blender/build_assets.py -- assets/models          # all assets
blender -b --python assets/blender/build_assets.py -- assets/models sheep    # just one
blender -b --python assets/blender/render_preview.py -- assets/models docs/animals.png
blender -b --python assets/blender/render_icon.py -- assets/models android/app/src/main/res
```

Materials whose names end in `_glow` (windows, lantern flames, shoji screens) are exported
with a glTF emissive strength. The engine bakes it into a per-vertex emissive term that
lights up at dusk and at night.

`build_assets.py` builds each creature from primitives with bmesh. Each animatable part is
a separate object (`head`, `tail`, `leg_fl`, …) whose origin is its joint pivot. The engine
finds parts by name and animates them procedurally, so no skeletal rig is needed.

## Architecture

```
src/
├── core/    Platform layer: SDL window + GL context, input actions, paths, logging,
│            RNG, noise, math helpers. No game knowledge.
├── gfx/     Rendering: GL / GLES loader, shaders (one source, both dialects), meshes,
│            glTF model loading (cgltf), instanced HDR forward renderer with sun
│            shadow map and point lights, post-processing (ray-marched AO and
│            volumetrics, bloom, ACES, FXAA), ray-traced water, procedural sky,
│            particles, immediate-mode UI with a vector font.
├── audio/   SDL audio mixer (pooled voices, stereo panning, loops) and a
│            procedural synthesizer for all sound effects and the music.
└── game/
    ├── Simulation (pure logic, fixed 60 Hz step, no rendering/audio):
    │     Farm, Terrain, Collision      static world and obstacles
    │     Theme                         per-village models, palette, music
    │     Species, Animal, Herd         data-driven steering/flocking AI
    │     Dog, Fox, GameSession         player, antagonist, rules and scoring
    │     Events                        what happened this step
    ├── Presentation (reads simulation state and events):
    │     WorldView, Animation          posing and submitting models
    │     Atmosphere                    time of day + storm → lighting
    │     Feedback                      events → sounds and particles
    │     Hud, CameraRig                overlay screens, follow camera
    └── Game, Autopilot                 app loop, screen flow, herding AI
```

Key design points:

* **Simulation and presentation are separate.** `GameSession` advances at a fixed
  timestep and only emits `GameEvent`s. Audio, particles and the HUD react to those events,
  so the rules never call into rendering or sound.
* **Data-driven species.** Speed, fear radius, flocking weights, points and voice live in
  one `SpeciesTraits` table, so a new animal mostly needs a new row and a model.
* **Themes are data.** A village is one `Theme` record: models for the house, landmark,
  coop, fence, lanterns and trees, a ground palette, and a music style. The farm layout and
  collision footprints are shared, so every village plays the same.
* **Rendering in stages.** `Renderer::renderScene()` draws the shadow map, sky, opaque
  geometry and ray-traced water into an HDR target. Particles are added on top, then
  `present()` runs the post-processing chain. The ray-marched passes run at half or quarter
  resolution and can be switched off at runtime (F4).
* **Batched rendering.** Scenery is uploaded once as static instance buffers. Creatures
  are re-submitted each frame and batched by (mesh, flags) into one instanced draw per
  mesh. The shadow pass and the main pass share the same batches.
* **One source of truth for the world.** The analytic `Terrain::height` positions both
  gameplay and rendering. `Farm` builds the collision world from the same fences and props
  it hands to the renderer.

Third-party code is vendored in `third_party/`: [cgltf](https://github.com/jkuhlmann/cgltf)
(MIT), [stb_easy_font and stb_image_write](https://github.com/nothings/stb) (public domain)
and the Khronos OpenGL headers (MIT).

## License

MIT. See [LICENSE](LICENSE).
