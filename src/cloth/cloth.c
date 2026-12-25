// LLM maintained
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "cloth/cloth_impl.h"

cloth_label_t cloth_make_label(const cloth_t* cloth, const char* suffix) {
    cloth_label_t res = { 0 };
    const size_t len = strlen(cloth->desc.label), suffix_len = strlen(suffix);
    assert(len + suffix_len < sizeof(res.str));
    memcpy(res.str, cloth->desc.label, len);
    memcpy(res.str + len, suffix, suffix_len);
    return res;
}

cloth_desc_t cloth_desc_defaults(const cloth_desc_t* desc) {
    assert(desc->num_capsules <= CLOTH_MAX_CAPSULES);
    cloth_desc_t res = *desc;
    if (res.wind == 0) {
        res.wind = 1.0f;
    }
    if (res.label == 0) {
        res.label = "cloth";
    }
    return res;
}

vec4_t* cloth_alloc(int num) {
    vec4_t* res = calloc((size_t)num, sizeof(vec4_t));
    assert(res);
    return res;
}

vec4_t* cloth_pack_rest(const cloth_t* cloth, const vec3_t* rest) {
    const int num = cloth->desc.cols * cloth->desc.rows;
    vec4_t* res = cloth_alloc(num);
    for (int i = 0; i < num; i++) {
        const vec3_t p = rest[i];
        res[i] = vec4(p.x, p.y, p.z, 1);
    }
    return res;
}

void cloth_pack_pieces(const cloth_t* cloth, const cloth_piece_t* pieces, int num) {
    vec4_t* t = cloth->upload;
    for (int i = 0; i < num; i++) {
        const cloth_piece_t* piece = &pieces[i];
        const mat44_t* m = &piece->xf;
        *t++ = vec4(m->x.x, m->y.x, m->z.x, m->w.x);
        *t++ = vec4(m->x.y, m->y.y, m->z.y, m->w.y);
        *t++ = vec4(m->x.z, m->y.z, m->z.z, m->w.z);
        *t++ = vec4(piece->accel.x, piece->accel.y, piece->accel.z, piece->time);
        for (int c = 0; c < cloth->desc.num_capsules; c++) {
            const cloth_capsule_t* capsule = &piece->capsules[c];
            *t++ = vec4(capsule->a.x, capsule->a.y, capsule->a.z, capsule->radius);
            *t++ = vec4(capsule->b.x, capsule->b.y, capsule->b.z, 0);
        }
    }
}

void cloth_reset(cloth_t* cloth, int first, int num) {
    // more than one reset per update only happens for neighbours, so a single range is enough
    cloth_range_t* r = &cloth->reset;
    const bool empty = r->first >= r->end;
    r->first = (empty || first < r->first) ? first : r->first;
    r->end = (empty || first + num > r->end) ? first + num : r->end;
}
