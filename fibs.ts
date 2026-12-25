// LLM maintained
import { Builder, Config, Configurer, Project, Target } from "jsr:@floooh/fibs@^1";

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
  // Dear ImGui with C bindings, only used by the debug UI
  c.addImport({
    name: "dcimgui",
    url: "https://github.com/floooh/dcimgui",
    files: ["fibs-docking.ts"],
  });
  c.addJob({ name: "shader", help: () => {}, validate: () => ({ valid: true, hints: [] }), build: buildShaderJob });
}

// The sokolshdc job doesn't know about @include, this also recompiles a shader when an included file has changed.
type ShaderArgs = { src: string; outDir: string; includes: string[] };
function buildShaderJob(p: Project, c: Config, t: Target, args: unknown) {
  const { src, outDir, includes } = args as ShaderArgs;
  const job = p.jobs().find((j) => j.name === "sokolshdc")!.build(p, c, t, { src, outDir });
  return { ...job, inputs: [...job.inputs, ...includes.map((path) => `${t.dir}/${path}`)] };
}

export function build(b: Builder) {
  // headers from other projects
  b.addTarget("ext", "interface", (t) => {
    t.setDir("ext");
    t.addIncludeDirectories(["."]);
  });
  addKnight(b, "knight", { dbgui: false });
  addKnight(b, "knight-ui", { dbgui: true });
}

// 'dbgui' adds a debug UI, everything else is the same
function addKnight(b: Builder, name: string, { dbgui }: { dbgui: boolean }) {
  b.addTarget(name, "windowed-exe", (t) => {
    const shdcOutDir = t.buildDir();
    t.setDir("src");
    t.addSources([
      "base/common.h",
      "base/params.c",
      "base/params.h",
      "base/rng.h",
      "base/sokol.c",
      "procgen/mesh.c",
      "procgen/mesh.h",
      "procgen/shapes.c",
      "procgen/shapes.h",
      "procgen/logo.h",
      "dbgui/dbgui.h",
      "render/render.c",
      "render/render.h",
      "render/render.glsl",
      "render/common.glsl",
      "render/toon.glsl",
      "cloth/cloth.c",
      "cloth/cloth.h",
      "cloth/cloth.glsl",
      "cloth/cloth_mesh.c",
      "cloth/cloth_mesh.h",
      "cloth/cloth_vertex.glsl",
      "character/character.c",
      "character/character.h",
      "character/character.glsl",
      "character/character_cloth.c",
      "character/character_cloth.h",
      "character/character_render.c",
      "character/character_render.h",
      "character/clearance.c",
      "character/clearance.h",
      "character/gait.c",
      "character/gait.h",
      "character/parts.c",
      "character/parts.h",
      "character/pose.c",
      "character/pose.h",
      "character/shape.c",
      "character/shape.h",
      "character/skeleton.c",
      "character/skeleton.h",
      "knight/helmets.c",
      "knight/knight.c",
      "knight/knight.h",
      "knight/knight_mesh.c",
      "knight/knight_mesh.h",
      "knight/knight_moves.c",
      "knight/knight_moves.h",
      "knight/knight_parts.h",
      "knight/shields.c",
      "knight/weapons.c",
      "samurai/armoury.c",
      "samurai/headgear.c",
      "samurai/samurai.c",
      "samurai/samurai.h",
      "samurai/samurai_mesh.c",
      "samurai/samurai_mesh.h",
      "samurai/samurai_moves.c",
      "samurai/samurai_moves.h",
      "samurai/samurai_parts.h",
      "zombie/gear.c",
      "zombie/heads.c",
      "zombie/zombie.c",
      "zombie/zombie.h",
      "zombie/zombie_mesh.c",
      "zombie/zombie_mesh.h",
      "zombie/zombie_moves.c",
      "zombie/zombie_moves.h",
      "zombie/zombie_parts.h",
      "scenery/scene_mesh.c",
      "scenery/scene_mesh.h",
      "scenery/scene_render.c",
      "scenery/scene_render.h",
      "scenery/ground.glsl",
      "scenery/banner.c",
      "scenery/banner.h",
      "scenery/banner.glsl",
      "game/cast.c",
      "game/cast.h",
      "game/crowd.c",
      "game/crowd.h",
      "game/ai.c",
      "game/ai.h",
      "game/demo.c",
      "game/demo.h",
      "gfx/gfx.c",
      "gfx/gfx.h",
      "gfx/culling.c",
      "gfx/culling.h",
      "app/main.c",
      "app/args.c",
      "app/args.h",
      "app/camera.c",
      "app/camera.h",
      "app/debug_windows.c",
      "app/debug_windows.h",
      "app/input.c",
      "app/input.h",
    ]);
    t.addDependencies(["ext", "sokol"]);
    if (dbgui) {
      t.addSource("dbgui/dbgui.c");
      t.addDependencies(["imgui-docking"]);
      t.addCompileDefinitions({ USE_DBG_UI: "1" });
    }
    const common = "render/common.glsl", toon = "render/toon.glsl", clothVertex = "cloth/cloth_vertex.glsl";
    const shaders = [
      { src: "render/render.glsl", includes: [common, toon] },
      { src: "cloth/cloth.glsl", includes: [] },
      { src: "character/character.glsl", includes: [common, toon, clothVertex] },
      { src: "scenery/ground.glsl", includes: [common] },
      { src: "scenery/banner.glsl", includes: [common, toon, clothVertex] },
    ];
    for (const { src, includes } of shaders) {
      t.addJob({ job: "shader", args: { src, includes, outDir: shdcOutDir } });
    }
    // includes are relative to src/
    t.addIncludeDirectories([".", shdcOutDir]);
    if (b.isMsvc()) {
      // structure was padded due to alignment specifier: this is expected, the uniform block structs from
      // sokol-shdc are aligned to 16 bytes
      t.addCompileOptions(["/wd4324"]);
    }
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
