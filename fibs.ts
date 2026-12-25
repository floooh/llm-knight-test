// LLM maintained
import { Builder, Config, ConfigDesc, Configurer, Project, Target } from "jsr:@floooh/fibs@^1";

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
  addBackendConfigs(c);
  // configs can select a sokol-gfx backend, otherwise it's the default of the platform
  c.addImportOptions((p) => ({ sokol: { backend: p.activeConfig().options.backend } }));
  c.addJob({ name: "shader", help: () => {}, validate: () => ({ valid: true, hints: [] }), build: buildShaderJob });
}

// The other configs use the default backend of the platform (D3D11 on Windows, Metal on macOS, GL on Linux, WebGL2 in
// the browser), these are for the other ones, for instance 'win-gl-vstudio-debug'.
function addBackendConfigs(c: Configurer) {
  const win: Partial<ConfigDesc> = { platform: "windows", compiler: "msvc" };
  const mac: Partial<ConfigDesc> = { platform: "macos", compiler: "appleclang" };
  const linux: Partial<ConfigDesc> = { platform: "linux" };
  // same as in emscripten.ts in fibs-extras
  const emsc: Partial<ConfigDesc> = {
    platform: "emscripten",
    compiler: "clang",
    runner: "emscripten",
    toolchainFile: `${c.sdkDir()}/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake`,
    cmakeVariables: { CMAKE_EXECUTABLE_SUFFIX: ".html" },
  };
  const vstudio: Partial<ConfigDesc> = { opener: "vstudio" };
  const vscode: Partial<ConfigDesc> = { opener: "vscode", generator: "ninja" };
  const ninja: Partial<ConfigDesc> = { generator: "ninja" };
  const gl: Partial<ConfigDesc> = { options: { backend: "glcore" } };
  const vk: Partial<ConfigDesc> = { options: { backend: "vulkan" } };
  const wgpu: Partial<ConfigDesc> = { options: { backend: "wgpu" } };
  const configs: Record<string, Partial<ConfigDesc>> = {
    "win-gl-vstudio": { ...win, ...gl, ...vstudio },
    "win-gl-vscode": { ...win, ...gl, ...vscode },
    "win-vk-vstudio": { ...win, ...vk, ...vstudio },
    "win-vk-vscode": { ...win, ...vk, ...vscode },
    "linux-vk-ninja": { ...linux, ...vk, ...ninja },
    "linux-vk-vscode": { ...linux, ...vk, ...vscode },
    "macos-gl-ninja": { ...mac, ...gl, ...ninja },
    "macos-gl-vscode": { ...mac, ...gl, ...vscode },
    "emsc-wgpu-ninja": { ...emsc, ...wgpu, ...ninja },
    "emsc-wgpu-vscode": { ...emsc, ...wgpu, ...vscode },
  };
  for (const [name, config] of Object.entries(configs)) {
    c.addConfig({ ...config, name: `${name}-debug`, buildMode: "debug" } as ConfigDesc);
    c.addConfig({ ...config, name: `${name}-release`, buildMode: "release" } as ConfigDesc);
  }
}

// The sokolshdc job doesn't know about @include, this also recompiles a shader when an included file has changed.
type ShaderArgs = { src: string; outDir: string; includes: string[]; defines?: string[] };
function buildShaderJob(p: Project, c: Config, t: Target, args: unknown) {
  const { src, outDir, includes, defines } = args as ShaderArgs;
  const job = p.jobs().find((j) => j.name === "sokolshdc")!.build(p, c, t, { src, outDir, defines });
  return { ...job, inputs: [...job.inputs, ...includes.map((path) => `${t.dir}/${path}`)] };
}

export function build(b: Builder) {
  // headers from other projects
  b.addTarget("ext", "interface", (t) => {
    t.setDir("ext");
    t.addIncludeDirectories(["."]);
  });
  addKnight(b, "knight", { dbgui: false, compute: false });
  addKnight(b, "knight-ui", { dbgui: true, compute: false });
  if (hasCompute(b)) {
    addKnight(b, "knight-compute", { dbgui: false, compute: true });
    addKnight(b, "knight-compute-ui", { dbgui: true, compute: true });
  }
}

// Compute shaders don't exist in WebGL2 and in GL on macOS, sokol-shdc can't compile them for these.
function hasCompute(b: Builder): boolean {
  const backend = b.activeConfig().options.backend;
  if (b.isEmscripten()) {
    return backend === "wgpu";
  }
  return !(b.isMacOS() && backend === "glcore");
}

// 'dbgui' adds a debug UI, 'compute' allows compute shaders, everything else is the same
type KnightOptions = { dbgui: boolean; compute: boolean };
function addKnight(b: Builder, name: string, { dbgui, compute }: KnightOptions) {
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
      "cloth/cloth_impl.h",
      "cloth/cloth_physics.glsl",
      "cloth/cloth_mesh.c",
      "cloth/cloth_mesh.h",
      "cloth/cloth_vertex.glsl",
      "dust/dust.c",
      "dust/dust.h",
      "dust/dust_impl.h",
      "dust/dust.glsl",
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
      "character/tail.h",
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
    if (compute) {
      t.addCompileDefinitions({ USE_COMPUTE: "1" });
    }
    const clothSim = compute ? "cloth/cloth_compute" : "cloth/cloth_fragment";
    t.addSources([`${clothSim}.c`, `${clothSim}.glsl`]);
    t.addSources(compute ? ["dust/dust_compute.c", "dust/dust_compute.glsl"] : ["dust/dust_cpu.c"]);
    t.addSources(compute ? ["character/tail_compute.c", "character/tail_compute.glsl"] : ["character/tail_cpu.c"]);
    const common = "render/common.glsl", toon = "render/toon.glsl", clothVertex = "cloth/cloth_vertex.glsl";
    const shaders = [
      { src: "render/render.glsl", includes: [common, toon] },
      { src: `${clothSim}.glsl`, includes: ["cloth/cloth_physics.glsl"] },
      { src: "dust/dust.glsl", includes: [common, toon] },
      ...(compute ? [{ src: "dust/dust_compute.glsl", includes: [] }] : []),
      ...(compute ? [{ src: "character/tail_compute.glsl", includes: [] }] : []),
      { src: "character/character.glsl", includes: [common, toon, clothVertex] },
      { src: "scenery/ground.glsl", includes: [common] },
      { src: "scenery/banner.glsl", includes: [common, toon, clothVertex] },
    ];
    const defines = compute ? ["USE_COMPUTE"] : undefined;
    for (const { src, includes } of shaders) {
      t.addJob({ job: "shader", args: { src, includes, outDir: shdcOutDir, defines } });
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
        // smaller Javascript file
        "-sENVIRONMENT=web",
        "-sINCOMING_MODULE_JS_API=canvas",
      ]);
      if (b.activeConfig().options.backend !== "wgpu") {
        // also smaller: only support browsers with WebGL2
        t.addLinkOptions(["-sMIN_WEBGL_VERSION=2", "-sMAX_WEBGL_VERSION=2"]);
      }
      // optimize for size, this overrides the default -O3
      t.addCompileOptions({ opts: ["-Os"], buildMode: "release" });
      t.addLinkOptions({ opts: ["-Os"], buildMode: "release" });
    }
  });
}
