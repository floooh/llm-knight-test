// DISCLAIMER: this file is LLM generated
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
      "main.c",
      "camera.c",
      "camera.h",
      "input.c",
      "input.h",
      "gfx.c",
      "gfx.h",
      "knight.c",
      "knight.h",
      "knight_mesh.c",
      "ai.c",
      "ai.h",
      "crowd.c",
      "crowd.h",
      "demo.c",
      "demo.h",
      "scene_mesh.c",
      "mesh.c",
      "mesh.h",
      "common.h",
      "rng.h",
      "sokol.c",
      "vecmath.h",
      "knight.glsl",
      "cape.glsl",
      "cape.c",
      "cape.h",
    ]);
    t.addDependencies(["sokol"]);
    for (const src of ["knight.glsl", "cape.glsl"]) {
      t.addJob({ job: "sokolshdc", args: { src, outDir: shdcOutDir } });
    }
    t.addIncludeDirectories([shdcOutDir]);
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
