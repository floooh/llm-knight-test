# llm-knight-test

LLM disclaimer: this is semi-vibe-coded via Opus 5.6 and Claude Code, with a lot of human nudging
and tweaking on the structural and architectural level.

[![Deploy Webpage](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml/badge.svg)](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml)

Web version: https://floooh.github.io/llm-knight-test/

[![screenshot](screenshots/screenshot.png)](https://floooh.github.io/llm-knight-test/)

A 3D character animation test using the [Sokol headers](https://github.com/floooh/sokol).
There are no asset files, the meshes and animations are created in code.

WASM size: 240 KB (92 KB gzipped), plus 25 KB of Javascript (10 KB gzipped). The version with the debug
UI is larger: 936 KB (382 KB gzipped).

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

For the web version, also install http-server (`npm install -g http-server`), then:

```
./fibs emsdk install
./fibs config emsc-ninja-release
./fibs build
./fibs run knight
```

The target `knight-ui` is the same program with a debug UI (Dear ImGui) for looking at the sokol-gfx
objects and calls, and the sokol-app state and events. The help text is a floating panel there:

```
./fibs run knight-ui
```

On the webpage, use the button in the lower right corner to switch between the two versions.

To update the webpage, manually run the `Deploy Webpage` workflow on GitHub.

## Controls

Starts in demo mode, which switches between a single knight and many knights from time to time.
Press any of the movement or action keys to take over, and Tab to go back to demo mode.
The other knights are controlled by a simple AI. They wander around, play random animations and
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
| X, tap | switch helmet |
| M, two-finger tap | many knights |
| H | toggle help |
| mouse drag, touch drag | rotate camera |
| mouse wheel, pinch | zoom |

## Command line args

For looking at a specific animation frame:

```
knight action=smash freeze=1.3 yaw=45 dist=4
```

...or as URL args: https://floooh.github.io/llm-knight-test/?action=smash&freeze=1.3&yaw=45&dist=4

Start with many knights (up to 512):

```
knight crowd=400
```

See the comment at the top of `src/app/args.h` for all args.

## Source files

- `src/base/`: used everywhere
  - `common.h`: small additions to `vecmath.h`
  - `rng.h`: random numbers
  - `sokol.c`: implementation of the sokol headers
- `src/procgen/`: building blocks for procedural meshes
  - `mesh.c`: mesh builder
  - `shapes.c`: blobs, rings, lathes, and patches on curved surfaces
  - `logo.h`: pixels of the sokol logo
- `src/dbgui/`: debug UI, only in the target `knight-ui`
  - `dbgui.c`: glue code between the sokol headers and Dear ImGui
- `src/render/`: generic renderer
  - `render.c`, `render.glsl`: render passes, shadow map, static meshes and sky
  - `common.glsl`, `toon.glsl`: shared shader code, also for the knights and the ground
- `src/cloth/`: cloth simulation on the GPU
  - `cloth.c`, `cloth.glsl`: the simulation, for many pieces of cloth at once
  - `cloth_mesh.c`, `cloth_vertex.glsl`: drawing the cloth
- `src/character/`: animation of two-legged characters
  - `skeleton.c`: bones and IK
  - `pose.c`: poses, blending and keyframe animations
  - `gait.c`: walking and running
- `src/knight/`
  - `knight.c`: actions, movement, armour and plume physics
  - `knight_moves.c`: poses and animations of the knight
  - `knight_mesh.c`: knight and helmet meshes
  - `knight_render.c`, `knight.glsl`: instanced rendering and sword trail
  - `cape.c`: shape of the cape, and how it collides with the body
- `src/scenery/`
  - `scene_mesh.c`: trees, rocks and grass
  - `scene_render.c`, `ground.glsl`: draws the scenery and the ground
  - `banner.c`, `banner.glsl`: heraldic banners around the arena
- `src/game/`
  - `crowd.c`: many knights
  - `ai.c`: controls the other knights
  - `demo.c`: demo mode
- `src/gfx/`
  - `gfx.c`: draws a frame of the game
  - `culling.c`: finds the visible knights and their level of detail
- `src/app/`
  - `main.c`: app state and main loop
  - `args.c`: command line args
  - `camera.c`: orbit camera
  - `input.c`: keyboard, mouse and touch input
- `ext/`: code from other projects, not LLM generated
  - `vecmath.h`: vector and matrix math
- `web/shell.html`: HTML shell file for the web version
- `docs/`
  - `decisions.md`: why things are the way they are
  - `external_todo.md`: what should be fixed in other projects

## License

Public domain, see [LICENSE](LICENSE).

`ext/vecmath.h` is by Mattias Gustavsson (MIT or public domain, see end of file).
