# llm-knight-test

LLM disclaimer: this is semi-vibe-coded via Opus 5.6 and Claude Code, with a lot of human nudging
and tweaking on the structural and architectural level.

[![Deploy Webpage](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml/badge.svg)](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml)

Web version: https://floooh.github.io/llm-knight-test/

With debug UI and character designer: https://floooh.github.io/llm-knight-test/knight-ui.html

With compute shaders, needs a browser with WebGPU: https://floooh.github.io/llm-knight-test/knight-compute.html

[![screenshot](screenshots/screenshot.png)](https://floooh.github.io/llm-knight-test/)

A 3D character animation test using the [Sokol headers](https://github.com/floooh/sokol).
There are no asset files, the meshes and animations are created in code.

WASM size: 351 KB (138 KB gzipped), plus 25 KB of Javascript (10 KB gzipped). The version with the debug
UI is larger: 1130 KB (469 KB gzipped).

## Build and run

Install Deno (https://docs.deno.com/runtime/getting_started/installation/) and cmake, then:

```
git clone https://github.com/floooh/llm-knight-test
cd llm-knight-test
./fibs build
./fibs run knight
```

Tested on macOS, Windows, Linux and in Chrome, Firefox and Safari.

On Linux, the X11, OpenGL and PulseAudio development packages are also needed.

The default is D3D11 on Windows, Metal on macOS, OpenGL on Linux and WebGL2 in the browser. There are also
build configs for the other backends: `win-gl-*`, `win-vk-*`, `linux-vk-*`, `macos-gl-*` and
`emsc-wgpu-*`, all of them are listed by `./fibs list configs`. Vulkan needs the Vulkan SDK, on Windows also
with the environment variable `VULKAN_SDK`.

```
./fibs config win-vk-vstudio-debug
./fibs build
```

For the web version, also install http-server (`npm install -g http-server`), then:

```
./fibs emsdk install
./fibs config emsc-ninja-release
./fibs build
./fibs run knight
```

The target `knight-ui` is the same program with a debug UI (Dear ImGui):

```
./fibs run knight-ui
```

- `Sokol` menu: sokol-gfx objects and calls, sokol-app state and events
- `Windows > Renderer`: switch the render passes on and off, change light, toon shading, outlines and fog
- `Windows > Character Designer`: change the equipment, proportions and colors of the characters. The
  character stays in the middle of the arena while this window is open, drag with the mouse to look at it
  from all sides. The action keys still work, and it runs on the spot.
  `Random Shuffle` switches to another random look every half second, until you stop it.

On the webpage, use the buttons in the lower right corner to show the debug UI, and to switch between WebGL2 and
WebGPU. The WebGPU version is `knight-compute` (see below), its button is hidden when the browser doesn't support
WebGPU.

`knight-compute` and `knight-compute-ui` are the same programs, but with compute shaders for the cloth
simulation, the dust and the springy tails on the heads (plumes, hair, ...), and with more dust. They only
exist in configs which support these: not with WebGL2, and not with GL on macOS.

To update the webpage, manually run the `Deploy Webpage` workflow on GitHub.

## Controls

Starts in demo mode, which shows each character (knight, samurai, zombie) first alone and then in a
crowd. After all of them had their turn, it starts again with other, random equipment.
Press any of the movement or action keys to take over, and Tab to go back to demo mode.
The other characters are controlled by a simple AI. They wander around, play random animations and
sometimes start a fight.

| Input | Action |
| --- | --- |
| WASD, cursor keys | run (with Right Shift: walk) |
| Space | jump |
| Left Shift, J | attack (press again for combo) |
| K | whirlwind |
| L | block |
| C | cheer |
| V | dance |
| N, three-finger tap | next character (knight, samurai, zombie) |
| X, tap | switch helmet |
| G | switch weapon |
| B | switch shield, or what the samurai and the zombie have on the back |
| M, two-finger tap | crowd |
| H | toggle help |
| mouse drag, touch drag | rotate camera |
| mouse wheel, pinch | zoom |

## Command line args

For looking at a specific animation frame:

```
knight action=smash freeze=1.3 yaw=45 dist=4
```

...or as URL args: https://floooh.github.io/llm-knight-test/?action=smash&freeze=1.3&yaw=45&dist=4

Start with another character, and with other equipment:

```
knight character=samurai helmet=fox weapon=kanabo back=quiver
knight character=zombie helmet=bucket weapon=shovel back=grave
```

Start with a crowd (up to 512):

```
knight crowd=400
```

See the comment at the top of `src/app/args.h` for all args.

## Source files

- `src/base/`: used everywhere
  - `common.h`: small additions to `vecmath.h`
  - `params.c`: describes the values in a struct which can be changed in the debug UI
  - `rng.h`: random numbers
  - `sokol.c`: implementation of the sokol headers
- `src/procgen/`: building blocks for procedural meshes
  - `mesh.c`: mesh builder
  - `shapes.c`: blobs, rings, rods, lathes, bent plates, and patches on curved surfaces
  - `logo.h`: pixels of the sokol logo
- `src/dbgui/`: debug UI, only in the target `knight-ui`
  - `dbgui.c`: glue code between the sokol headers and Dear ImGui
- `src/render/`: generic renderer
  - `render.c`, `render.glsl`: render passes, shadow map, static meshes and sky
  - `common.glsl`, `toon.glsl`: shared shader code, also for the characters and the ground
- `src/cloth/`: cloth simulation on the GPU
  - `cloth.c`, `cloth_physics.glsl`: what both versions of the simulation have in common
  - `cloth_fragment.c`, `cloth_fragment.glsl`: simulation with fragment shaders
  - `cloth_compute.c`, `cloth_compute.glsl`: simulation with a compute shader, only in `knight-compute`
  - `cloth_mesh.c`, `cloth_vertex.glsl`: drawing the cloth
- `src/dust/`: dust clouds made of small puffs
  - `dust.c`, `dust.glsl`: collects new dust and draws the puffs
  - `dust_cpu.c`: simulation on the CPU
  - `dust_compute.c`, `dust_compute.glsl`: simulation with compute shaders, only in `knight-compute`
- `src/character/`: everything which is the same for all characters
  - `character.c`: actions and movement, and the description of a character type
  - `tail_cpu.c`: springy tail on the head (a plume, hair, ...), simulated on the CPU
  - `tail_compute.c`, `tail_compute.glsl`: the same with a compute shader, only in `knight-compute`
  - `shape.c`: proportions, and how they change the skeleton
  - `clearance.c`: keeps the hands and the weapon out of the body
  - `parts.c`: helpers for building the meshes
  - `character_render.c`, `character.glsl`: instanced rendering and weapon trail
  - `character_cloth.c`: capes and flags, and how they collide with the body
  - `skeleton.c`: bones and IK
  - `pose.c`: poses, blending and keyframe animations
  - `gait.c`: walking and running
- `src/knight/`
  - `knight.c`: describes the knight: proportions, colors, movement, shield and cape
  - `knight_moves.c`: poses and animations
  - `knight_mesh.c`: mesh of the body
  - `helmets.c`, `weapons.c`, `shields.c`: meshes of the equipment
- `src/samurai/`
  - `samurai.c`: describes the samurai: proportions, colors, movement and the banner on the back
  - `samurai_moves.c`: poses and animations
  - `samurai_mesh.c`: mesh of the body
  - `headgear.c`, `armoury.c`: meshes of the equipment
- `src/zombie/`
  - `zombie.c`: describes the zombie: proportions, colors, movement and the torn cape
  - `zombie_moves.c`: poses and animations
  - `zombie_mesh.c`: mesh of the body and its rags
  - `heads.c`, `gear.c`: meshes of the equipment
- `src/scenery/`
  - `scene_mesh.c`: trees, rocks and grass
  - `scene_render.c`, `ground.glsl`: draws the scenery and the ground
  - `banner.c`, `banner.glsl`: heraldic banners around the arena
- `src/game/`
  - `cast.c`: list of all character types
  - `crowd.c`: many characters
  - `ai.c`: controls the other characters
  - `demo.c`: demo mode
- `src/gfx/`
  - `gfx.c`: draws a frame of the game
  - `culling.c`: finds the visible characters and their level of detail
- `src/app/`
  - `main.c`: app state and main loop
  - `args.c`: command line args
  - `camera.c`: orbit camera
  - `input.c`: keyboard, mouse and touch input
  - `debug_windows.c`: renderer and character designer windows, only visible in `knight-ui`
- `ext/`: code from other projects, not LLM generated
  - `vecmath.h`: vector and matrix math
- `web/shell.html`: HTML shell file for the web version
- `docs/`
  - `decisions.md`: why things are the way they are
  - `todo.md`: ideas for the next steps
  - `external_todo.md`: what should be fixed in other projects
  - `known-issues.md`: problems which aren't fixed yet

## License

Public domain, see [LICENSE](LICENSE).

`ext/vecmath.h` is by Mattias Gustavsson (MIT or public domain, see end of file).
