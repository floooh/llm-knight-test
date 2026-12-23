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
      "audio.c",
      "audio.h",
      "knight.c",
      "knight.h",
      "knight_mesh.c",
      "scene_mesh.c",
      "mesh.c",
      "mesh.h",
      "common.h",
      "sokol.c",
      "vecmath.h",
      "knight.glsl",
    ]);
    t.addDependencies(["sokol"]);
    t.addJob({
      job: "sokolshdc",
      args: { src: "knight.glsl", outDir: shdcOutDir },
    });
    t.addIncludeDirectories([shdcOutDir]);
    if (b.isEmscripten()) {
      t.addLinkOptions([`--shell-file=${b.projectDir()}/web/shell.html`]);
    }
  });
}
