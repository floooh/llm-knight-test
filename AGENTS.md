# AGENTS.md

LLM maintained

## Project goals

- Explore procedural 3D characters and animation. Prefer work that moves this forward over
  general engine or game features.
- Everything is created in code: meshes, animations, shading. No asset files.
- Runs natively (macOS, Windows, Linux) and in the browser. The web version must stay a small
  download.

## Art theme

Cartoony medieval era: knights, samurai and zombies, helmets, capes, banners, swords and shields.

- Chunky proportions, big heads, simple readable shapes. Not realistic.
- Toon shading, dark outlines, bright and saturated colors.
- Exaggerated animation: anticipation, squash and stretch, overshoot, secondary motion.
- No faces: they are always hidden behind a helmet, a mask or a piece of cloth. Only the eyes are
  visible, in the style of the knight: bright and simple shapes in the dark. The dark part is a narrow
  opening in the helmet, mask or cloth, never the whole head: this would look like skin.
- New characters, props and scenery must fit this theme.

## Code structure

- Keep generic building blocks separate from their special usage, for example 'character' (pose
  blending, IK, clips) vs 'knight' (its proportions, moves and armour). There will be more
  variations of characters, helmets, weapons and scenery later.
- Dependencies only go from special to generic: generic modules don't know about knights.
- A character type is described by a `character_type_t`: proportions, parameters, clips, meshes. New
  types are added to the list in `src/game/cast.c`, the rest of the game works with all of them.
- The source is grouped by topic in one level of directories under `src/`. These belong to layers,
  from high to low:

  | Layer | Directories | |
  |---|---|---|
  | app | `app` | main loop, input, camera |
  | drawing | `gfx` | what is visible, and in which order it's drawn |
  | game | `game` | list of all characters, crowd, AI, demo mode |
  | content | `knight`, `samurai`, `zombie`, `scenery` | everything special about one kind of thing |
  | characters | `character` | simulation, animation and drawing of all characters |
  | effects | `cloth`, `dust` | cloth simulation, dust clouds |
  | renderer | `render` | render passes, pipelines and shared shader code |
  | building blocks | `procgen`, `dbgui` | |
  | base | `base` | |

- High-level layers call into low-level layers, never the opposite. This also applies to includes,
  types and shader includes. Results go up as return values or output parameters.
- Directories in the content layer don't know about each other. A new character type gets its own
  directory there.
- Includes are relative to `src/`: `#include "procgen/mesh.h"`.
- Code from other projects goes into the toplevel directory `ext/`, never edit it. Its headers are
  included without a path: `#include "vecmath.h"`.
- Move code into a generic module when a second user exists or is planned, not just in case.

## Sokol headers

- Use the sokol headers for everything platform specific: window, input, rendering, logging,
  args, debug text, debug UI. The only other dependency is dcimgui (Dear ImGui with C bindings,
  docking version), for the debug UI. Ask before you add another one.
- The headers are imported into `.fibs/imports/sokol/`. Never edit files in `.fibs/`.
- The sokol APIs change. Read the documentation in the imported headers, don't rely on memory.
- `src/base/sokol.c` is the only file with `SOKOL_IMPL`. New sokol headers are also added there.
- Shaders are GLSL with sokol-shdc annotations (`src/*/*.glsl`), compiled in the build. Use the
  generated constants (`ATTR_*`, `UB_*`, `VIEW_*`, `SMP_*`), not numbers.
- Each shader has a list of its included files in `fibs.ts`, keep it in sync with the `@include`
  lines. Otherwise the shader isn't recompiled when an included file changes.
- `common.glsl` uses the uniform block slots 0 and 1, and slot 0 for textures and samplers. All
  shaders which include it must use other slots. `cloth_vertex.glsl` uses view slot 2 and
  sampler slot 1.
- The web version uses WebGL2: no compute shaders, no storage buffers (except in the targets with
  `USE_COMPUTE`, see below). If a feature needs an optional GPU capability, check for it and add a
  fallback (example: `cloth_init()` in `cloth_fragment.c`).
- No sokol validation errors or warnings in the log.

## C style

Modern C (C11, no compiler extensions), in the coding style of the
[sokol-samples](https://github.com/floooh/sokol-samples) (`sapp/*.c`). When in doubt, look at
how the samples do it.

- Designated init and struct literals instead of assigning struct members one by one:

  ```c
  state.pip = sg_make_pipeline(&(sg_pipeline_desc){
      .shader = sg_make_shader(toon_shader_desc(sg_query_backend())),
      .layout.attrs = {
          [ATTR_toon_pos].format = SG_VERTEXFORMAT_FLOAT3,
          [ATTR_toon_normal].format = SG_VERTEXFORMAT_BYTE4N,
      },
      .index_type = SG_INDEXTYPE_UINT16,
      .cull_mode = SG_CULLMODE_BACK,
      .label = "toon-pipeline",
  });
  ```

- Don't write out values which are the zero-init default.
- Functions with many parameters take a pointer to a desc struct, called with a struct literal.
- Module state lives in one `static struct { ... } state;`, with nested structs for grouping.
- Everything that isn't in a header is `static`. Functions without parameters take `(void)`.
- `const` for locals which don't change, declared where they are first used.
- `snake_case` for functions and variables, `_t` suffix for types, `UPPER_CASE` for macros and
  enum items, parentheses around macro values: `#define NUM_LODS (3)`.
- 4 spaces, opening brace on the same line, always braces, no lines over 120 characters.
- One statement per line, also in `if`, `for` and functions with a single statement. Exception:
  `case X: do_something(); break;`.
- Struct literals which don't fit on a line have one field per line. Data tables can be packed.
- All sokol-gfx objects have a `.label`.
- Math types and functions come from `ext/vecmath.h` (vendored, don't edit), included via
  `src/base/common.h`. Use the generic `vm_*()` functions, nested no deeper than two levels. Only
  add helpers to `common.h` which are missing in vecmath. Row-vector convention: `vm_mul(a, b)`
  means 'first a, then b'.
- Comments are short, in simple English, and explain why, not what.

Don't mix style cleanups with functional changes.

## Build and run

```
./fibs build
./fibs run knight
./fibs run knight-ui
./fibs list configs
./fibs config [config-name]
```

- Add new source files and shaders to `fibs.ts`, then run `./fibs config [config-name]` again.
  `CMakeLists.txt` is generated.
- `knight-ui` is `knight` with the debug UI, both are made by the same function in `fibs.ts`. The
  debug UI is compiled in with `USE_DBG_UI`. Only `src/base/sokol.c` and `src/dbgui/` check this
  define, all other code calls the `dbgui_*()` functions, which do nothing in `knight`.
- Values which are interesting to play with go into a params struct with a `params_desc_t` (see
  `base/params.h`, `knight.c`). `dbgui_params()` shows all of them in a window.
- `knight-compute` and `knight-compute-ui` are the same programs, built with `USE_COMPUTE`. Only these can use
  compute shaders. They don't exist in configs without compute shaders (WebGL2, GL on macOS). The cloth, the
  dust and the tails have one source file per version, selected in `fibs.ts`. Only `cloth.h`,
  `cloth_vertex.glsl`, `tail.h` and `character.glsl` check the define (and `main.c` for the window title).
  Changes to the physics of the cloth go into `cloth_physics.glsl`, which is used by both. The dust looks
  different on purpose, see `docs/decisions.md`. Changes to the physics of the tails must be made in both
  `tail_cpu.c` and `tail_compute.glsl`.
- The build must be free of warnings, in all targets.
- After changes to shaders or rendering, also build the web version (`emsc-ninja-release`), then
  switch back to the previous config (`./fibs config --get` before the switch).
- When measuring performance, the window must stay in front, macOS stops rendering covered windows. In some runs,
  the main thread waits most of the time for the next drawable, which also changes the other numbers. Only
  compare runs which are in the same state.
- To look at an animation, freeze it at a specific time:
  `./fibs run knight action=smash freeze=1.3 yaw=45 dist=4`. All args are listed at the top of
  `src/app/args.h`.

## Files

- The source files are described in `README.md`. Keep this list, the controls and the command
  line args there up to date.
- New files start with a `// LLM maintained` comment, like the existing files.
- Add decisions to `docs/decisions.md` when the reason isn't obvious from the code. Only write down
  reasons which are known, don't make them up.
- Problems which need a fix in another project (fibs, sokol, ...) go into `docs/external_todo.md`.
