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
