// LLM maintained
//------------------------------------------------------------------------------
//  The physics of a single point, shared by the fragment and compute shader versions
//  of the cloth simulation. The shader must define these functions before this block:
//
//  - vec3 cloth_pos(ivec2 cr):     current position of a point (column and row)
//  - vec3 rest_pos(ivec2 cr):      its position in the rest shape
//  - vec4 piece_data(int x):       data of the current piece, see cloth_pack_pieces()
//------------------------------------------------------------------------------
@block cloth_physics
// the first row doesn't move freely, and optionally the first column
bool is_attached(ivec2 cr, float attach_side) { return cr.y == 0 || (cr.x == 0 && attach_side > 0.5); }

// rest position in world space
vec3 attached_pos(ivec2 cr) {
    vec4 v = vec4(rest_pos(cr), 1.0);
    return vec3(dot(piece_data(0), v), dot(piece_data(1), v), dot(piece_data(2), v));
}

vec3 integrate_point(ivec2 cr, vec3 p, vec3 vel, float dt, float wind) {
    vec4 accel_time = piece_data(3);
    float time = accel_time.w;
    // gentle gusts plus air drag
    float gust = sin(time * 1.7 + p.x * 1.3) + 0.6 * sin(time * 4.1 + float(cr.x) * 0.6 + float(cr.y) * 0.35);
    vec3 acc = (vec3(0.25, 0.05, 0.12) * gust * wind - vel) * 2.6;
    acc += vec3(0.0, -7.5, 0.0) + accel_time.xyz;
    return p + vel * dt + acc * dt * dt;
}

vec3 push_capsule(vec3 p, vec3 a, vec3 b, float r) {
    vec3 ab = b - a;
    vec3 c = a + ab * clamp(dot(p - a, ab) / max(dot(ab, ab), 0.000001), 0.0, 1.0);
    vec3 d = p - c;
    float l = length(d);
    return (l < r && l > 0.00001) ? c + d * (r / l) : p;
}

// pulls a point back to the distance from its neighbours, not for attached points
vec3 solve_point(ivec2 cr, ivec2 size, float attach_side) {
    // Keep the distance to 12 neighbours. All points move at the same time, so each one only moves
    // by the weighted average of its corrections.
    vec3 p = cloth_pos(cr);
    vec3 rest = rest_pos(cr);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int i = 0; i < 12; i++) {
        // neighbours, diagonal neighbours, and against bending the second next neighbours
        ivec2 d;
        float weight;
        if (i < 4) { d = ivec2(i < 2 ? 1 : 0, i < 2 ? 0 : 1); weight = 1.0; }
        else if (i < 8) { d = ivec2(1, i < 6 ? 1 : -1); weight = 0.5; }
        else { d = ivec2(i < 10 ? 2 : 0, i < 10 ? 0 : 2); weight = i < 10 ? 0.35 : 0.12; }
        if ((i & 1) == 1) { d = -d; }
        ivec2 n = cr + d;
        if (n.x < 0 || n.y < 0 || n.x >= size.x || n.y >= size.y) { continue; }
        vec3 to = cloth_pos(n) - p;
        float dist = max(length(to), 0.00001);
        // attached points don't move, their neighbours need to go the entire way
        float share = is_attached(n, attach_side) ? 1.0 : 0.5;
        sum += to * (weight * share * (dist - distance(rest_pos(n), rest)) / dist);
        weights += weight;
    }
    p += sum * (2.4 / weights);
    // the distance to the first row is limited too, this prevents stretching with few passes
    vec3 top = cloth_pos(ivec2(cr.x, 0));
    vec3 to_top = p - top;
    float max_dist = distance(rest, rest_pos(ivec2(cr.x, 0)));
    return top + to_top * min(max_dist / max(length(to_top), 0.00001), 1.0);
}

// pushes a point out of the capsules
vec3 collide_point(vec3 p, int num_capsules) {
    for (int i = 0; i < num_capsules; i++) {
        vec4 a = piece_data(4 + i * 2);  // w: radius
        p = push_capsule(p, a.xyz, piece_data(5 + i * 2).xyz, a.w);
    }
    p.y = max(p.y, 0.02);  // the floor
    return p;
}
@end
