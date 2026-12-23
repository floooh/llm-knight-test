// DISCLAIMER: this file is LLM generated
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "crowd.h"
#include "demo.h"

#define TICKS_PER_FRAME (4)
#define FRAME_RATE (30.0f)          // the shader interpolates between frames
#define WARMUP_FRAMES (60)
#define HOME_FRAMES (105)           // walk back to the start after the last demo step
#define FADE_FRAMES (15)            // blend from the end of the loop into the start
#define MAX_FRAMES (1300)
#define LOOP_RADIUS (0.65f)
#define SPACING (4.1f)
#define FREE_RADIUS (3.9f)          // the middle belongs to the regular knight
#define KNIGHT_RADIUS (3.0f)        // bounding sphere, around the start position of the loop

//=== animation ===============================================================
typedef struct { float x, y, z, w; } texel_t;

static struct {
    knight_t knight;
    demo_t demo;
    int tick, end_tick, num_frames;     // end_tick is 0 as long as the demo steps are running
    texel_t* texels;
    struct { float x, z; } pos[MAX_FRAMES];
} bake;

static texel_t* texel(int frame, int x) { return &bake.texels[frame * CROWD_TEX_WIDTH + x]; }

// octahedral encoding, two 11 bit values in a float
static float pack_normal(vec3_t n) {
    const float s = 1.0f / fmaxf(fabsf(n.x) + fabsf(n.y) + fabsf(n.z), 1e-6f);
    float u = n.x * s, v = n.y * s;
    if (n.z < 0) {
        const float t = u;
        u = copysignf(1.0f - fabsf(v), t);
        v = copysignf(1.0f - fabsf(t), v);
    }
    return floorf((u * 0.5f + 0.5f) * 2047.0f + 0.5f) * 2048.0f + floorf((v * 0.5f + 0.5f) * 2047.0f + 0.5f);
}

static void compute_cape_normals(int frame) {
    #define P(r, c) texel(frame, CROWD_CAPE_X + (int)clampf((float)(r), 0, CAPE_ROWS-1) * CAPE_COLS + (int)clampf((float)(c), 0, CAPE_COLS-1))
    #define DIFF(a, b) v3((a)->x - (b)->x, (a)->y - (b)->y, (a)->z - (b)->z)
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            P(r, c)->w = pack_normal(norm3(cross3(DIFF(P(r+1, c), P(r-1, c)), DIFF(P(r, c+1), P(r, c-1)))));
        }
    }
    #undef DIFF
    #undef P
}

static void record_frame(int frame) {
    const knight_t* k = &bake.knight;
    texel_t* t = texel(frame, 0);
    bake.pos[frame].x = k->pos.x; bake.pos[frame].z = k->pos.z;
    for (int i = 0; i < NUM_BONES; i++) {
        const mat44_t m = k->skin[i];
        *t++ = (texel_t){ m.x.x, m.y.x, m.z.x, m.w.x };
        *t++ = (texel_t){ m.x.y, m.y.y, m.z.y, m.w.y };
        *t++ = (texel_t){ m.x.z, m.y.z, m.z.z, m.w.z };
    }
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            const vec3_t p = k->cape.p[r][c];
            *t++ = (texel_t){ p.x, p.y, p.z, 0 };
        }
    }
    compute_cape_normals(frame);
}

static void finish_animation(void) {
    // the knight stands around both at the start and the end, but not in exactly the same pose
    for (int i = 0; i < FADE_FRAMES; i++) {
        const float w = ((float)i + 0.5f) / FADE_FRAMES;
        float* start = &texel(i, 0)->x;
        const float* end = &texel(bake.num_frames + i, 0)->x;
        for (int j = 0; j < CROWD_TEX_WIDTH * 4; j++) { start[j] = mixf(end[j], start[j], w); }
        compute_cape_normals(i);
    }
}

float crowd_bake(int num_ticks, float dt) {
    if (!bake.texels) {
        bake.texels = malloc((size_t)(MAX_FRAMES * CROWD_TEX_WIDTH) * sizeof(texel_t));
        assert(bake.texels);
        knight_init(&bake.knight);
        bake.tick = -WARMUP_FRAMES * TICKS_PER_FRAME;
    }
    for (int i = 0; i < num_ticks; i++) {
        knight_input_t in = { .face = true };
        if (bake.tick >= 0 && bake.end_tick == 0) {
            demo_input(&bake.demo, &bake.knight, &in, 0, LOOP_RADIUS, dt);
            if (bake.demo.step == 0 && bake.demo.time == 0) {
                const int frame = bake.tick / TICKS_PER_FRAME + 1;
                bake.num_frames = frame + HOME_FRAMES;
                bake.end_tick = (bake.num_frames + FADE_FRAMES) * TICKS_PER_FRAME;
                assert(bake.num_frames + FADE_FRAMES <= MAX_FRAMES);
            }
        } else if (bake.end_tick > 0) {
            const vec3_t home = v3(-bake.knight.pos.x, 0, -bake.knight.pos.z);
            const float dist = len3(home);
            if (dist > 0.03f) { in.move = mul3(norm3(home), clampf(dist * 3.0f, 0.1f, 1.0f)); }
        }
        knight_update(&bake.knight, &in, dt);
        if (bake.tick >= 0 && bake.tick % TICKS_PER_FRAME == 0) { record_frame(bake.tick / TICKS_PER_FRAME); }
        bake.tick++;
        if (bake.end_tick > 0 && bake.tick >= bake.end_tick) {
            finish_animation();
            return 1.0f;
        }
    }
    return clampf((float)bake.tick / (34.0f * FRAME_RATE * TICKS_PER_FRAME), 0.0f, 0.99f);
}

crowd_anim_t crowd_animation(void) {
    return (crowd_anim_t){ .width = CROWD_TEX_WIDTH, .height = bake.num_frames, .pixels = &bake.texels->x };
}

void crowd_free_animation(void) {
    free(bake.texels);
    bake.texels = 0;
}

//=== instances ===============================================================
typedef struct {
    crowd_instance_t inst;
    int helmet;
} member_t;

static struct {
    int num;
    member_t members[CROWD_MAX_INSTANCES];
    int ring, ring_num;         // current ring, and number of knights which are already in this ring
    float ring_offset;
    uint32_t rnd;
} crowd;

// position in the animation loop, 'offset' is 0..1
static float loop_frame(float time, float offset) {
    const float t = time * FRAME_RATE / (float)bake.num_frames + offset;
    return fminf((t - floorf(t)) * (float)bake.num_frames, (float)bake.num_frames - 0.001f);
}

static vec3_t position(const crowd_instance_t* inst, float time) {
    const int frame = (int)loop_frame(time, inst->frame);
    const float x = bake.pos[frame].x, z = bake.pos[frame].z;
    return v3(inst->x + inst->cos_yaw * x + inst->sin_yaw * z, 0, inst->z + inst->cos_yaw * z - inst->sin_yaw * x);
}

vec3_t crowd_push(vec3_t pos, float time) {
    const float min_dist = 0.95f;
    for (int i = 0; i < crowd.num; i++) {
        const crowd_instance_t* inst = &crowd.members[i].inst;
        if (fabsf(inst->x - pos.x) > KNIGHT_RADIUS || fabsf(inst->z - pos.z) > KNIGHT_RADIUS) { continue; }
        const vec3_t p = position(inst, time), d = v3(pos.x - p.x, 0, pos.z - p.z);
        const float dist = len3(d);
        if (dist < min_dist) { pos = mad3(pos, norm3(d), min_dist - dist); }
    }
    return pos;
}

static float rnd(uint32_t* s) {
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return (float)(*s & 0xFFFF) / 65536.0f;
}

// how close two knights get to each other, stops when they are closer than 'limit'
static float min_distance(const crowd_instance_t* a, const crowd_instance_t* b, float limit) {
    float res = 100.0f;
    for (int i = 0; i < bake.num_frames && res > limit; i += 5) {
        const float time = (float)i / FRAME_RATE;
        res = fminf(res, len3(sub3(position(a, time), position(b, time))));
    }
    return res;
}

// Finds an orientation and time offset where the knight doesn't run into its neighbours.
static void place(member_t* m, uint32_t* s) {
    float best = -1.0f;
    for (int i = 0; i < 24 && best < 1.7f; i++) {
        crowd_instance_t inst = m->inst;
        const float yaw = 2.0f * PI * rnd(s);
        inst.sin_yaw = sinf(yaw); inst.cos_yaw = cosf(yaw); inst.frame = rnd(s);
        float dist = 100.0f;
        for (const member_t* n = m - 1; n >= crowd.members && dist > best; n--) {
            if (fabsf(n->inst.x - inst.x) < 2.0f * KNIGHT_RADIUS && fabsf(n->inst.z - inst.z) < 2.0f * KNIGHT_RADIUS) {
                dist = fminf(dist, min_distance(&inst, &n->inst, best));
            }
        }
        if (dist > best) { best = dist; m->inst = inst; }
    }
}

void crowd_add_knight(void) {
    static const uint32_t tints[] = { 0x2B62C9, 0xC93A2B, 0x2E9A4B, 0x7A3FC0, 0xE08A1E, 0x1E9FA8, 0x3A3F55 };
    assert(crowd.num < CROWD_MAX_INSTANCES);
    uint32_t* s = &crowd.rnd;
    if (crowd.num == 0) { *s = 0x2F6E2B1; crowd.ring_offset = rnd(s); }
    // rings around the center, with the same distance between knights everywhere
    const float r = FREE_RADIUS + (float)crowd.ring * SPACING * 0.88f;
    const int max_num = (int)(2.0f * PI * r / SPACING);
    const float a = 2.0f * PI * ((float)crowd.ring_num + crowd.ring_offset) / (float)max_num;
    const uint32_t tint = tints[(int)(rnd(s) * COUNTOF(tints))];
    member_t* m = &crowd.members[crowd.num];
    m->helmet = rnd(s) < 0.5f ? 0 : 1;
    m->inst = (crowd_instance_t){ .x = sinf(a) * r, .z = cosf(a) * r };
    for (int c = 0; c < 3; c++) { m->inst.tint[c] = powf((float)((tint >> (16 - c * 8)) & 0xFF) / 255.0f, 2.2f); }
    place(m, s);
    crowd.num++;
    if (++crowd.ring_num == max_num) { crowd.ring++; crowd.ring_num = 0; crowd.ring_offset = rnd(s); }
}

int crowd_size(void) { return crowd.num; }

int crowd_visible(float time, bool swap_helmets, const crowd_view_t* view, crowd_instance_t out[CROWD_MAX_INSTANCES],
    crowd_batch_t batches[CROWD_NUM_HELMETS][CROWD_NUM_LODS])
{
    static int8_t bucket[CROWD_MAX_INSTANCES];
    static const float lod_dist[CROWD_NUM_LODS - 1] = { 10.0f, 22.0f };
    const float pad_x = KNIGHT_RADIUS * sqrtf(1.0f + view->tan_x * view->tan_x), pad_y = KNIGHT_RADIUS * sqrtf(1.0f + view->tan_y * view->tan_y);
    for (int i = 0; i < crowd.num; i++) {
        const member_t* m = &crowd.members[i];
        const vec3_t d = sub3(v3(m->inst.x, 0.9f, m->inst.z), view->eye);
        const float z = dot3(d, view->fwd);
        const bool visible = z > -KNIGHT_RADIUS && fabsf(dot3(d, view->right)) < z * view->tan_x + pad_x && fabsf(dot3(d, view->up)) < z * view->tan_y + pad_y;
        const float dist = len3(d);
        const int lod = dist < lod_dist[0] ? 0 : (dist < lod_dist[1] ? 1 : 2);
        const int helmet = swap_helmets ? 1 - m->helmet : m->helmet;
        bucket[i] = (int8_t)(visible ? helmet * CROWD_NUM_LODS + lod : -1);
    }
    int num = 0;
    for (int b = 0; b < CROWD_NUM_HELMETS * CROWD_NUM_LODS; b++) {
        crowd_batch_t* batch = &batches[b / CROWD_NUM_LODS][b % CROWD_NUM_LODS];
        batch->first = num;
        for (int i = 0; i < crowd.num; i++) {
            if (bucket[i] != b) { continue; }
            out[num] = crowd.members[i].inst;
            out[num].frame = loop_frame(time, out[num].frame);
            num++;
        }
        batch->num = num - batch->first;
    }
    return num;
}

//=== mesh ====================================================================
// The cape vertices only have an index into the animation texture and a distance from the center of the cloth.
static void build_cape(mesh_t* m, int lod) {
    // the last row is the hem
    static const uint8_t lod_rows[CROWD_NUM_LODS][CAPE_ROWS] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 }, { 0, 3, 6, 9, 12, 13 }, { 0, 6, 12, 13 } };
    static const int num_rows[CROWD_NUM_LODS] = { CAPE_ROWS, 6, 4 }, num_cols[CROWD_NUM_LODS] = { CAPE_COLS, 8, 5 };
    const int rows = num_rows[lod], cols = num_cols[lod];
    const uint32_t outer = mesh_pack_color(0xD8302F), lining = mesh_pack_color(0x8E1F35), hem = mesh_pack_color(0xF2B632);
    mesh_reserve(m, (2 * rows + 1) * cols, 2 * 6 * (rows - 1) * (cols - 1));
    const int base = m->num_verts;
    for (int layer = 0; layer < 2; layer++) {
        // the second last row of the outer layer exists twice, because the hem has a different color
        for (int i = 0; i < rows + layer; i++) {
            const bool is_hem = layer == 1 && i >= rows - 1;
            const int r = is_hem ? i - 1 : i;
            for (int c = 0; c < cols; c++) {
                const bool border = r == 0 || r == rows - 1 || c == 0 || c == cols - 1;
                const int col = (c * (CAPE_COLS - 1) + (cols - 1) / 2) / (cols - 1);
                const float side = layer ? -1.0f : 1.0f;
                m->verts[m->num_verts++] = (vertex_t){
                    .pos = { border ? 0.0f : 0.009f * side, side, 0 },
                    .outline = { 0, 0, 0, 127 },
                    .color = layer ? (is_hem ? hem : outer) : lining,
                    .skin = { 255, (uint8_t)(lod_rows[lod][r] * CAPE_COLS + col), 0, MAT_CLOTH },
                };
            }
        }
    }
    for (int layer = 0; layer < 2; layer++) {
        for (int r = 0; r < rows - 1; r++) {
            const int row = layer ? rows + r + (r == rows - 2 ? 1 : 0) : r;
            for (int c = 0; c < cols - 1; c++) {
                const int i0 = base + row * cols + c, i1 = i0 + 1, i2 = i1 + cols, i3 = i0 + cols;
                const int quad[2][6] = { { i0, i3, i2, i0, i2, i1 }, { i0, i1, i2, i0, i2, i3 } };
                for (int q = 0; q < 6; q++) { m->indices[m->num_indices++] = (uint16_t)quad[layer][q]; }
            }
        }
    }
}

void crowd_mesh_build(mesh_t* m, int helmet, int lod) {
    if (lod > 0) {
        mesh_set_lod(lod);
        knight_mesh_build(m);
        if (helmet == 0) { knight_bucket_helmet_build(m); } else { knight_round_helmet_build(m); }
        mesh_set_lod(0);
    }
    build_cape(m, lod);
}
