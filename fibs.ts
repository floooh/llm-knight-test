// LLM maintained
import { Builder, Configurer } from "jsr:@floooh/fibs@^1";

export function configure(c: Configurer) {
  // the web version uses its own shell.html, see below
  c.addImportOptions({ emscripten: { useMinimalShellFile: false } });
  c.addImport({
    name: "extras",
    url: "https://github.com/floooh/fibs-extras",
    files: ["emscripten.ts", "macos.ts", "windows.ts", "sokolshdc.ts", "stdoptions.ts", "vscode.ts"],
  });
  c.addImport({
    name: "libs",
    url: "https://github.com/floooh/fibs-libs",
    files: ["sokol.ts"],
  });
}

export function build(b: Builder) {
  b.addTarget("knight", "windowed-exe", (t) => {
    const shdcOutDir = t.buildDir();
    t.setDir("src");
    t.addSources([
      "base/common.h",
      "base/rng.h",
      "base/sokol.c",
      "base/vecmath.h",
      "procgen/mesh.c",
      "procgen/mesh.h",
      "procgen/shapes.c",
      "procgen/shapes.h",
      "knight/knight.c",
      "knight/knight.h",
      "knight/knight_mesh.c",
      "knight/knight_mesh.h",
      "knight/cape.c",
      "knight/cape.h",
      "knight/cape.glsl",
      "scenery/scene_mesh.c",
      "scenery/scene_mesh.h",
      "game/crowd.c",
      "game/crowd.h",
      "game/ai.c",
      "game/ai.h",
      "game/demo.c",
      "game/demo.h",
      "gfx/gfx.c",
      "gfx/gfx.h",
      "gfx/knight.glsl",
      "app/main.c",
      "app/camera.c",
      "app/camera.h",
      "app/input.c",
      "app/input.h",
    ]);
    t.addDependencies(["sokol"]);
    for (const src of ["gfx/knight.glsl", "knight/cape.glsl"]) {
      t.addJob({ job: "sokolshdc", args: { src, outDir: shdcOutDir } });
    }
    // includes are relative to src/
    t.addIncludeDirectories([".", shdcOutDir]);
    if (b.isEmscripten()) {
      t.addLinkOptions([
        `--shell-file=${b.projectDir()}/web/shell.html`,
        // smaller Javascript file: only support browsers with WebGL2
        "-sENVIRONMENT=web",
        "-sMIN_WEBGL_VERSION=2",
        "-sMAX_WEBGL_VERSION=2",
        "-sINCOMING_MODULE_JS_API=canvas",
      ]);
      // optimize for size, this overrides the default -O3
      t.addCompileOptions({ opts: ["-Os"], buildMode: "release" });
      t.addLinkOptions({ opts: ["-Os"], buildMode: "release" });
    }
  });
}
