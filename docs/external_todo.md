# Todo in other projects

LLM maintained

Problems which should be fixed in other projects. Remove an entry, and the workaround here, once the
fix has arrived in the imports.

## fibs, fibs-extras: recompile shaders when an included file changes

- **Problem:** the `sokolshdc` job doesn't know which files are pulled in with `@include`, so changes
  in an included file don't recompile the shader.
- **Workaround here:** the `shader` job in `fibs.ts` has a list of included files per shader. The list
  must be kept in sync by hand.
- **Fix:** sokol-shdc can already write a dependency file (`--dependency-file`), and CMake can read it
  with the `DEPFILE` option of `add_custom_command()`.
  - fibs, `types.ts`: an optional `depfile?: string` in the `Job` type
  - fibs, `generate.ts`: `genJobRule()` writes a `DEPFILE` line if it's set
  - fibs-extras, `sokolshdc.ts`: pass `--dependency-file` with `${output}.d`, and return the same path
    as `depfile`
- **Status:** `DEPFILE` was tested in a scratch CMake project with Ninja and Makefiles: changing an
  included file recompiles the shader, a second build does nothing. Not tested with Xcode and Visual
  Studio. CMake supports it there since 3.21, which fibs already requires.

## sokol: the debug UI panics when it shows an image which wasn't written in this frame

- **Problem:** the Images and Views windows of `sokol_gfx_imgui.h` also show `write_transient` images.
  When such an image wasn't written in the current frame, drawing the UI fails with
  `VALIDATE_DRAW_WRITE_IMAGE_TRANSIENT_MISSING`, which ends the program in debug builds.
- **To reproduce:** `./fibs run knight-ui crowd=100`, then select `banner-data` in the Images window.
  The banners aren't simulated in the crowd.
- **Workaround here:** none, don't select `cape-data` and `banner-data`.
- **Fix, recommended:** check when the UI is drawn.
  - `sokol_gfx.h`: a new item `bool write_transient_missing` in `sg_image_info`, set by
    `sg_query_image_info()` when the image has `.usage.write_transient` and its
    `write_transient_frame_index` isn't the current frame index
  - `sokol_imgui.h`: `simgui_draw()` skips draw commands with such an image
- **Alternative, only in `sokol_gfx_imgui.h`:** remember in the `write_image_transient` trace hook that
  an image was written, forget it in the `commit` hook, and show a text instead of the image in
  `_sgimgui_draw_image()`. This also hides images which are written after the UI was built, for
  instance `knight-poses` in this project.
- **Status:** both were tested with patched copies of the headers on macOS with Metal, and don't panic
  anymore. Not tested with other backends.

## sokol: no validation error when an image is sampled before it was written

- **Problem:** the content of attachment images is undefined until the first pass has rendered into them,
  but the validation layer doesn't notice when such an image is bound as a texture. Only the Vulkan backend
  stops, with an assert in `_sg_vk_barrier_on_apply_bindings()` which doesn't tell what is wrong. A comment
  there already says that this check should be in the validation layer. Metal and GL silently use the undefined
  content.
- **To reproduce:** `./fibs run knight` with commit `626ba73` and the config `linux-vk-ninja-debug`. The
  cloth simulation sampled its position textures before the first pass had written them.
- **Workaround here:** none needed, the bug in `cloth.c` is fixed.
- **Fix, only a suggestion:** in `sokol_gfx.h`
  - a flag in the `validate` struct of `_sg_image_common_t`, set when the image gets its first content:
    initial data, `sg_write_image_*()`, a copy into the image, the end of a render pass with the image as
    color, resolve or depth-stencil attachment, or a compute pass which has it bound as storage image.
    Injected native textures always count as written.
  - `_sg_validate_apply_bindings()` checks the flag for all texture views, with a new item like
    `VALIDATE_ABND_TEXVIEW_IMAGE_NOT_WRITTEN`. `write_transient` images can be skipped, they already have
    their own check in the draw and dispatch functions.
- **Status:** not implemented or tested.
