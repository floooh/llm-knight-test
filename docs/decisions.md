# Decisions

LLM maintained

Why things are the way they are, when that isn't obvious from the code. The rules which follow from
this are in `AGENTS.md`. New entries go to the end. When a decision changes, update its entry.

## Generic modules are separate from their special usage

For example `character` and `knight`, or `cloth` and the capes. There will be more variations of
characters, helmets, weapons and scenery later.

## Layers

High-level code calls into low-level code, never the opposite. That's why `gfx` has its own type for
the view instead of using the camera from `app`, and why the renderer doesn't know about knights.

## The cloth is simulated with fragment shaders

The web version uses WebGL2, which has no compute shaders. When the GPU can't render to float
textures, the cloth is only animated on the CPU.

The targets with `USE_COMPUTE` have a second version with a compute shader. With one workgroup per piece of
cloth, all solver passes fit into one dispatch, instead of 11 render passes per cloth. This mostly saves CPU
time: with 512 characters on an M1 Mac, the main thread has about half as much to do per frame, while the GPU
time is almost the same. Both versions share the physics code, so that they look the same.

Capes and banners have separate textures. They have different sizes and numbers of capsules, and the
banners aren't simulated in the crowd. Sharing the textures would hardly save any memory.

## One coarse shadow map for everything

It covers the whole scene up to the trees. A second map with more detail around the player was tried
and removed, the shadows close to the knight were too sharp anyway.

The characters in the crowd had flat stencil shadows before, which looked different from the real ones.
They are removed. Characters outside of the shadow map have no shadow, if we want these later, we'll use
cascaded shadow maps.

## The included files of shaders are listed by hand

A dependency file would be better, but this first needs changes in fibs, see `external_todo.md`.

## The debug UI is a separate target

Like in the sokol-samples, `knight-ui` is the same program with the debug UI compiled in. The web
version must stay a small download, and the debug UI makes it more than three times as large.

`sg_setup()` is called in `main.c` instead of the renderer, because the debug UI must be initialized
between `sg_setup()` and the first sokol-gfx object.

## The cleanup callback is also set in the web version

It's never called there and costs about 5 KB, but doesn't need a special case in the code.

## Parts of the characters are built with default proportions, and then deformed

The builders contain many numbers which fit together, like the position of the eyes on a helmet. So
the parameters of the character designer don't go into these numbers, instead each part is moved and
scaled afterwards (`parts_apply_shape()`), together with its joints. Animations are also made for the
default proportions, and adapted before the skeleton is solved.

## Each part of the equipment is a separate mesh

Before, the lower levels of detail were combined meshes for each helmet. With more equipment, the
number of combinations would grow too fast. Now the instances are sorted by part, and the number of
meshes and draw calls only grows with the sum of all variants.

The meshes are built when they are first needed. The character designer rebuilds them for each change,
and all variants together would be too slow for this.

All levels of detail of a mesh share one vertex and one index buffer. With separate buffers, the third
character type didn't fit into the default buffer pool of sokol-gfx any more. This means that all levels
must be built together, but the lower ones are cheap compared to the full detail.

## A character type is data, not a separate implementation

The samurai needs the same state machine, blending, IK, instancing and cloth as the knight. What
differs is in the `character_type_t`: mostly numbers and tables, and a few callbacks for the meshes and
for what the equipment does.

## The samurai moves differently because of its numbers

The knight is clumsy on purpose. The samurai should not be, so it accelerates and turns faster, bobs
and sways less when it runs, and its attacks have a short anticipation and a long, still end pose.

## The banner of the samurai is attached along the pole

Like on a real sashimono. With only the top edge attached, it flipped over after fast cuts. The pole
has its own bone, which follows the chest only partly. Otherwise each cut would whip it around.

## The hands and weapon of the samurai are kept out of the body

The arms are short and the helmet is big, so blending between two good poses still moved the sword
through the head. Some clipping is fine as long as it isn't obvious, so `clearance.c` only uses a
cylinder and a sphere. Poses must still be made for these proportions: there is no room for raising
both hands above the helmet, and the sword is held with one hand. With two hands, the left arm always
went through the chest.

## The dust doesn't belong to the characters

Each character had 14 puffs as part of its mesh, with one bone per puff. They were always skinned and drawn, also
when there was no dust, and were more than a third of the bones. Now there is one pool of puffs for everything,
and only the visible ones are drawn.

The targets with `USE_COMPUTE` simulate this pool in compute shaders. The CPU only sends the position, speed and
size of new dust clouds, so these versions can have five times as many puffs, in more different sizes. The compute
shader also does the culling and selects the level of detail. Only the GPU knows how many puffs are visible,
that's why they are drawn with `sg_draw_indirect()`.

## Only the tails of the characters are simulated in a compute shader

In the targets with `USE_COMPUTE`. With 512 characters on an M1 Pro, the springs of the tails were the most
expensive part of `crowd_update()`. In a benchmark without rendering, it takes about 280 instead of 510
microseconds per tick without the tails. The GPU time per frame is the same as before. The CPU doesn't need the
result, so nothing must be read back.

The compute shader runs once per frame instead of once per tick, that's why it interpolates the position of the
head in between.

The vertices are still skinned in the vertex shader. In a compute shader, each visible character would need its
own copy of the skinned vertices, now they share the mesh. Computing the other bone matrices on the GPU isn't
worth it either, this is only about 2% of `crowd_update()`.

The skeleton (pose blending, IK and bone frames) stays on the CPU, although it was about 43% of `crowd_update()`
before the tails were moved. The CPU also needs the bones: for the capsules of the cloth, the weapon trail and the
tails.
