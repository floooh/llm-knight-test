# Sokol Knight

> **Disclaimer:** this project is LLM generated, all code and this readme were written by
> Claude Opus 5.6 via Claude Code. Exceptions: `src/vecmath.h` (third-party, see the license
> in the file) and the `fibs` / `fibs.cmd` wrapper scripts.

[![Deploy Webpage](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml/badge.svg)](https://github.com/floooh/llm-knight-test/actions/workflows/deploy.yml)

**[Run it in the browser](https://floooh.github.io/llm-knight-test/)** (WebGL2, also works on phones)

[![A cartoony knight smashing a sword into the ground](screenshots/screenshot.png)](https://floooh.github.io/llm-knight-test/)

A small 3D character animation test: a cartoony knight, entirely procedural (no asset files).

The web version is a 249 KB WASM file (100 KB gzipped) plus 30 KB of Javascript (11 KB gzipped),
and that's everything: mesh, animations and shaders are all in there.

Needs [Deno](https://deno.com), CMake and a C compiler:

```
./fibs build
./fibs run knight
```

For the web version (WebGL2), `run` needs `http-server` (`npm install -g http-server`):

```
./fibs emsdk install
./fibs config emsc-ninja-release
./fibs build
./fibs run knight
```

The app starts in demo mode, any game key takes over control, `Tab` returns to the demo.

| Input | Action |
| --- | --- |
| WASD / cursor keys | run (hold Shift to walk) |
| Space | jump |
| J | attack, press repeatedly for a three-hit combo |
| K | whirlwind |
| L | block (hold) |
| C / V | cheer / dance |
| Mouse drag / wheel | orbit / zoom |
| Touch drag / pinch | orbit / zoom (camera only, the demo keeps running) |
| H | toggle help |

## Code

- `src/knight.c`: pose clips and blending, IK, state machine, cape and plume simulation
- `src/knight_mesh.c`, `src/scene_mesh.c`: the skinned knight mesh and the scenery
- `src/mesh.c`: the mesh builder (superellipse tubes, crease-angle normals)
- `src/knight.glsl`: skinning, toon shading, outlines, shadows, ground, sword trail
- `src/main.c`: rendering, camera, input, demo script
- `web/shell.html`: the HTML page around the web version

To look at a single animation frame, pass arguments to the executable, for example
`action=smash freeze=1.3 yaw=45 dist=4`, or in the browser as URL query:
`knight.html?action=smash&freeze=1.3&yaw=45&dist=4`.

The webpage is published by manually running the 'Deploy Webpage' GitHub Actions workflow.

## License

Public domain ([Unlicense](LICENSE)). `src/vecmath.h` is by Mattias Gustavsson and dual-licensed
as MIT or public domain, see the end of that file.
