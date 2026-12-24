// LLM maintained
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "procgen/mesh.h"

#define MAX_PART_VERTS (4096)
#define MAX_PART_TRIS (MAX_PART_VERTS * 2)

float curve(const knot_t* k, int num, float x) {
    if (x <= k[0].x) {
        return k[0].y;
    }
    if (x >= k[num-1].x) {
        return k[num-1].y;
    }
    int i = 0;
    while (x > k[i+1].x) {
        i++;
    }
    #define SLOPE(j) ((k[(j)+1].y - k[j].y) / (k[(j)+1].x - k[j].x))
    const float d = SLOPE(i);
    const float dp = i > 0 ? SLOPE(i-1) : d;
    const float dn = i < num-2 ? SLOPE(i+1) : d;
    #undef SLOPE
    const float m0 = (dp*d > 0) ? 2.0f*dp*d/(dp+d) : 0;
    const float m1 = (dn*d > 0) ? 2.0f*dn*d/(dn+d) : 0;
    const float h = k[i+1].x - k[i].x;
    const float t = (x - k[i].x) / h, t2 = t*t, t3 = t2*t;
    return (2*t3-3*t2+1)*k[i].y + (t3-2*t2+t)*h*m0 + (-2*t3+3*t2)*k[i+1].y + (t3-t2)*h*m1;
}

float spow(float v, float e) {
    return copysignf(powf(fabsf(v), e), v);
}

vec3_t superellipse(vec3_t c, vec3_t u, vec3_t v, float power, float angle) {
    const float e = 2.0f / power;
    return mad3(mad3(c, u, spow(cosf(angle), e)), v, spow(sinf(angle), e));
}

// NOTE: lroundf() is slow in WASM
int8_t mesh_pack_snorm(float v) {
    return (int8_t)(vm_clamp(v, -1.0f, 1.0f) * 127.0f + copysignf(0.5f, v));
}

uint32_t mesh_pack_color(uint32_t rgb) {
    return 0xFF000000 | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF);
}

void mesh_reserve(mesh_t* m, int num_verts, int num_indices) {
    if (m->num_verts + num_verts > m->cap_verts) {
        m->cap_verts = (m->num_verts + num_verts) * 2;
        m->verts = realloc(m->verts, (size_t)m->cap_verts * sizeof(vertex_t));
    }
    if (m->num_indices + num_indices > m->cap_indices) {
        m->cap_indices = (m->num_indices + num_indices) * 2;
        m->indices = realloc(m->indices, (size_t)m->cap_indices * sizeof(uint16_t));
    }
    assert(m->verts && m->indices);
}

static int mesh_lod;
void mesh_set_lod(int lod) {
    mesh_lod = lod;
}

static bool same_pos(vec3_t a, vec3_t b) {
    return vm_length(vm_sub(a, b)) < 1e-5f;
}

static void build_grid(
    mesh_t* m, style_t st, const pvert_t* v, int rows, int segs, const uint32_t* row_colors,
    bool closed
) {
    static pvert_t verts[MAX_PART_VERTS];
    static int weld[MAX_PART_VERTS];
    static int head[MAX_PART_VERTS];
    static struct { int i[3]; uint32_t color; vec3_t n; } tris[MAX_PART_TRIS];
    static int next[MAX_PART_TRIS * 3];
    static int first_out[MAX_PART_VERTS], next_out[MAX_PART_TRIS * 3];
    const int num_grid = rows * segs;
    int num_verts = num_grid;
    assert(num_grid + 2 <= MAX_PART_VERTS);
    memcpy(verts, v, (size_t)num_grid * sizeof(pvert_t));

    // collapse degenerated rows (poles) into a single vertex
    for (int r = 0; r < rows; r++) {
        const int base = r * segs;
        bool pole = true;
        for (int s = 1; s < segs; s++) {
            pole = pole && same_pos(v[base].p, v[base + s].p);
        }
        for (int s = 0; s < segs; s++) {
            weld[base + s] = pole ? base : base + s;
        }
    }
    int num_tris = 0;
    #define TRI(a, b, c, col) { \
        const int ia = weld[a], ib = weld[b], ic = weld[c]; \
        if (ia != ib && ib != ic && ia != ic) { \
            tris[num_tris].i[0] = ia; tris[num_tris].i[1] = ib; tris[num_tris].i[2] = ic; tris[num_tris].color = col; \
            num_tris++; \
        } }
    for (int r = 0; r < (closed ? rows : rows - 1); r++) {
        const uint32_t col = row_colors ? row_colors[r] : st.color;
        const int r0 = r * segs, r1 = ((r + 1) % rows) * segs;
        for (int s = 0; s < segs; s++) {
            const int s1 = (s + 1) % segs;
            TRI(r0 + s, r0 + s1, r1 + s1, col);
            TRI(r0 + s, r1 + s1, r1 + s, col);
        }
    }
    if (!closed) {
        for (int cap = 0; cap < 2; cap++) {
            const int row = cap ? rows - 1 : 0, base = row * segs, center = num_verts++;
            const uint32_t col = row_colors ? row_colors[cap ? rows - 2 : 0] : st.color;
            verts[center] = verts[base];
            weld[center] = (weld[base + 1] == base) ? base : center;
            vec3_t sum = { 0, 0, 0 };
            for (int s = 0; s < segs; s++) {
                sum = vm_add(sum, v[base + s].p);
            }
            if (weld[center] == center) {
                verts[center].p = vm_mul(sum, 1.0f / (float)segs);
            }
            for (int s = 0; s < segs; s++) {
                const int s1 = (s + 1) % segs;
                if (cap) {
                    TRI(base + s, base + s1, center, col);
                } else {
                    TRI(base + s1, base + s, center, col);
                }
            }
        }
    }
    #undef TRI

    // orient outwards via the signed volume, compute area-weighted face normals and adjacency
    float volume = 0;
    for (int i = 0; i < num_tris; i++) {
        const vec3_t a = verts[tris[i].i[0]].p, b = verts[tris[i].i[1]].p, c = verts[tris[i].i[2]].p;
        const vec3_t o = verts[0].p;
        const vec3_t normal = vm_cross(vm_sub(b, o), vm_sub(c, o));
        volume += vm_dot(vm_sub(a, o), normal);
    }
    for (int i = 0; i < num_verts; i++) {
        head[i] = -1;
    }
    for (int i = 0; i < num_tris; i++) {
        if (volume < 0) {
            const int t = tris[i].i[1];
            tris[i].i[1] = tris[i].i[2];
            tris[i].i[2] = t;
        }
        const vec3_t a = verts[tris[i].i[0]].p, b = verts[tris[i].i[1]].p, c = verts[tris[i].i[2]].p;
        tris[i].n = vm_cross(vm_sub(b, a), vm_sub(c, a));
        for (int j = 0; j < 3; j++) {
            next[i*3 + j] = head[tris[i].i[j]];
            head[tris[i].i[j]] = i*3 + j;
        }
    }

    // Triangles only share a vertex when everything is identical, the normal and color may differ.
    // All output vertices created from the same grid vertex are in a linked list.
    mesh_reserve(m, num_tris * 3, num_tris * 3);
    const int base = m->num_verts;
    for (int i = 0; i < num_verts; i++) {
        first_out[i] = -1;
    }
    for (int i = 0; i < num_tris; i++) {
        const vec3_t fn = vm_normalize(tris[i].n);
        for (int j = 0; j < 3; j++) {
            const pvert_t* pv = &verts[tris[i].i[j]];
            vec3_t n = { 0, 0, 0 }, on = { 0, 0, 0 };
            for (int e = head[tris[i].i[j]]; e >= 0; e = next[e]) {
                const vec3_t tn = tris[e / 3].n;
                on = vm_add(on, tn);
                if (vm_dot(vm_normalize(tn), fn) >= st.crease) {
                    n = vm_add(n, tn);
                }
            }
            n = vm_normalize(n);
            on = vm_normalize(on);
            const uint8_t b1 = (pv->b1 == 0 && pv->w == 0) ? pv->b0 : pv->b1;
            const vertex_t vtx = {
                .pos = { pv->p.x, pv->p.y, pv->p.z },
                .normal = { mesh_pack_snorm(n.x), mesh_pack_snorm(n.y), mesh_pack_snorm(n.z), 0 },
                .outline = {
                    mesh_pack_snorm(on.x), mesh_pack_snorm(on.y), mesh_pack_snorm(on.z),
                    mesh_pack_snorm(st.outline),
                },
                .color = mesh_pack_color(tris[i].color),
                .skin = { pv->b0, b1, (uint8_t)lroundf(vm_clamp(pv->w, 0.0f, 1.0f) * 255.0f), (uint8_t)st.mat },
            };
            int* first = &first_out[tris[i].i[j]];
            int index = *first;
            while (index >= 0 && memcmp(&m->verts[base + index], &vtx, sizeof(vtx)) != 0) {
                index = next_out[index];
            }
            if (index < 0) {
                index = m->num_verts++ - base;
                m->verts[base + index] = vtx;
                next_out[index] = *first;
                *first = index;
            }
            m->indices[m->num_indices++] = (uint16_t)(base + index);
        }
    }
    assert(m->num_verts < 0xFFFF);      // 0xFFFF is the primitive restart index in WebGL2
}

void mesh_grid(mesh_t* m, style_t st, const pvert_t* v, int rows, int segs, const uint32_t* row_colors, bool closed) {
    if (mesh_lod == 0) {
        build_grid(m, st, v, rows, segs, row_colors, closed);
        return;
    }
    // skip small details
    vec3_t lo = v[0].p, hi = v[0].p;
    for (int i = 1; i < rows * segs; i++) {
        const vec3_t p = v[i].p;
        lo = vec3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
        hi = vec3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
    }
    if (vm_length(vm_sub(hi, lo)) < (mesh_lod == 1 ? 0.06f : 0.10f)) {
        return;
    }
    // only use some of the rows and segments, the first and last row always remain
    static pvert_t lod_verts[MAX_PART_VERTS];
    static uint32_t lod_colors[MAX_PART_VERTS];
    const int div = mesh_lod == 1 ? 2 : 4;
    const int min_rows = (closed ? 8 : 5) - (mesh_lod - 1);
    const int min_segs = mesh_lod == 1 ? 6 : 5;
    const int num_rows = rows <= min_rows ? rows : (rows / div > min_rows ? rows / div : min_rows);
    const int num_segs = segs <= min_segs ? segs : (segs / div > min_segs ? segs / div : min_segs);
    for (int r = 0; r < num_rows; r++) {
        const int row = closed ? r * rows / num_rows : (r * (rows - 1) + (num_rows - 1) / 2) / (num_rows - 1);
        lod_colors[r] = row_colors ? row_colors[row] : st.color;
        for (int s = 0; s < num_segs; s++) {
            lod_verts[r * num_segs + s] = v[row * segs + s * segs / num_segs];
        }
    }
    // fewer hard edges, because these need more vertices
    if (mesh_lod > 1) {
        st.crease = fminf(st.crease, 0.3f);
    }
    build_grid(m, st, lod_verts, num_rows, num_segs, lod_colors, closed);
}

void mesh_tube(mesh_t* m, style_t st, const ring_t* rings, int num, int segs, const uint32_t* row_colors, bool closed) {
    static pvert_t v[MAX_PART_VERTS];
    assert(num * segs <= MAX_PART_VERTS);
    for (int r = 0; r < num; r++) {
        const ring_t* ring = &rings[r];
        const float power = ring->power == 0 ? 2.0f : ring->power;
        for (int s = 0; s < segs; s++) {
            v[r*segs + s] = (pvert_t){
                .p = superellipse(ring->c, ring->u, ring->v, power, step_angle(s, segs)),
                .b0 = ring->b0,
                .b1 = ring->b1,
                .w = ring->w,
            };
        }
    }
    mesh_grid(m, st, v, num, segs, row_colors, closed);
}

//=== deformation =============================================================
static float taper_at(const deform_t* d, float y) {
    return d->taper * fmaxf(y - d->from.y, 0.0f);
}

vec3_t deform_point(const deform_t* d, vec3_t p) {
    // only adds the difference, so that the result is exactly the same point with the scale 1
    const vec3_t rel = vm_sub(p, d->from), move = vm_sub(d->to, d->from);
    const float taper = taper_at(d, p.y);
    return vec3(
        p.x + (rel.x * (d->scale.x + taper - 1.0f) + move.x),
        p.y + (rel.y * (d->scale.y - 1.0f) + move.y),
        p.z + (rel.z * (d->scale.z + taper - 1.0f) + move.z)
    );
}

// multiplies with the inverse transpose of the derivative of deform_point()
static void deform_normal(const deform_t* d, vec3_t p, int8_t* normal) {
    const float taper = taper_at(d, p.y), slope = p.y > d->from.y ? d->taper : 0.0f;
    const float x = (float)normal[0] / (d->scale.x + taper);
    const float z = (float)normal[2] / (d->scale.z + taper);
    const float y = ((float)normal[1] - slope * ((p.x - d->from.x) * x + (p.z - d->from.z) * z)) / d->scale.y;
    const vec3_t n = vm_normalize(vec3(x, y, z));
    normal[0] = mesh_pack_snorm(n.x);
    normal[1] = mesh_pack_snorm(n.y);
    normal[2] = mesh_pack_snorm(n.z);
}

void mesh_deform(mesh_t* m, int first_vert, const deform_t* d) {
    const bool is_uniform = d->taper == 0 && d->scale.x == d->scale.y && d->scale.x == d->scale.z;
    for (int i = first_vert; i < m->num_verts; i++) {
        vertex_t* v = &m->verts[i];
        const vec3_t p = vec3(v->pos[0], v->pos[1], v->pos[2]), res = deform_point(d, p);
        v->pos[0] = res.x;
        v->pos[1] = res.y;
        v->pos[2] = res.z;
        if (!is_uniform) {
            deform_normal(d, p, v->normal);
            deform_normal(d, p, v->outline);
        }
    }
}
