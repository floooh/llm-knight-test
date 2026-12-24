// LLM maintained
#include "knight/knight_params.h"

#define WAIST (0.555f)      // height of the belt

const joints_t knight_default_joints = {
    .hips = { 0, 0.48f, 0 },
    .chest = { 0, 0.62f, 0 },
    .head = { 0, 0.97f, 0 },
    .arm = { 0.27f, 0.87f, 0 },
    .elbow = { 0.27f, 0.68f, 0 },
    .wrist = { 0.27f, 0.50f, 0 },
    .leg = { 0.125f, 0.47f, 0 },
    .knee = { 0.125f, 0.29f, 0 },
    .ankle = { 0.125f, 0.10f, 0 },
    .eye = { 0.125f, 1.255f, 0.385f },
};
const vec3_t knight_default_plume[NUM_PLUME + 1] = {
    { 0, 1.67f, -0.03f }, { 0, 1.83f, -0.08f }, { 0, 1.92f, -0.21f }, { 0, 1.88f, -0.37f }, { 0, 1.74f, -0.49f },
};

static const knight_params_t defaults = {
    .torso_width = 1, .torso_height = 1, .chest_width = 1,
    .arm_length = 1, .arm_width = 1, .hand_size = 1,
    .leg_length = 1, .leg_width = 1, .foot_size = 1,
    .head_size = 1, .head_width = 1, .head_height = 1,
    .eye_size = 1, .eye_distance = 1,
    .plume_size = 1, .pauldron_size = 1,
    .weapon_length = 1, .weapon_width = 1,
    .shield_width = 1, .shield_height = 1,
    .cape_length = 1, .cape_width = 1,
    .steel = 0xB9C4D6, .dark_steel = 0x7F8BA3, .gold = 0xF2B632,
    .tabard = 0x2B62C9, .mail = 0x4A5068, .leather = 0x7A4526,
    .blade = 0xDCE8F5, .plume = 0xD8302F, .eyes = 0xFFF6D8,
    .cape = 0xD8302F, .cape_lining = 0x8E1F35,
};

#define SIZE(member, lo, hi) .type = PARAM_FLOAT, .offset = offsetof(knight_params_t, member), .min = lo, .max = hi
#define COLOR(member) .type = PARAM_COLOR, .offset = offsetof(knight_params_t, member)

static const param_t items[] = {
    { "Body", "Torso Width", SIZE(torso_width, 0.7f, 1.8f) },
    { 0, "Torso Height", SIZE(torso_height, 0.7f, 1.6f) },
    { 0, "Chest Width", SIZE(chest_width, 0.6f, 1.6f) },
    { 0, "Arm Length", SIZE(arm_length, 0.7f, 1.5f) },
    { 0, "Arm Width", SIZE(arm_width, 0.6f, 1.6f) },
    { 0, "Hand Size", SIZE(hand_size, 0.6f, 1.8f) },
    { 0, "Leg Length", SIZE(leg_length, 0.6f, 1.8f) },
    { 0, "Leg Width", SIZE(leg_width, 0.6f, 1.6f) },
    { 0, "Foot Size", SIZE(foot_size, 0.7f, 1.6f) },
    { "Head", "Head Size", SIZE(head_size, 0.6f, 1.6f) },
    { 0, "Head Width", SIZE(head_width, 0.7f, 1.4f) },
    { 0, "Head Height", SIZE(head_height, 0.7f, 1.4f) },
    { 0, "Eye Size", SIZE(eye_size, 0.5f, 1.4f) },
    { 0, "Eye Distance", SIZE(eye_distance, 0.7f, 1.3f) },
    { "Equipment", "Plume Size", SIZE(plume_size, 0.4f, 1.8f) },
    { 0, "Pauldron Size", SIZE(pauldron_size, 0.6f, 1.6f) },
    { 0, "Weapon Length", SIZE(weapon_length, 0.5f, 1.8f) },
    { 0, "Weapon Width", SIZE(weapon_width, 0.5f, 2.0f) },
    { 0, "Shield Width", SIZE(shield_width, 0.6f, 1.5f) },
    { 0, "Shield Height", SIZE(shield_height, 0.6f, 1.5f) },
    { 0, "Cape Length", SIZE(cape_length, 0.4f, 1.2f) },
    { 0, "Cape Width", SIZE(cape_width, 0.6f, 1.4f) },
    { "Colors", "Tabard", COLOR(tabard) },
    { 0, "Cape", COLOR(cape) },
    { 0, "Cape Lining", COLOR(cape_lining) },
    { 0, "Plume", COLOR(plume) },
    { 0, "Steel", COLOR(steel) },
    { 0, "Dark Steel", COLOR(dark_steel) },
    { 0, "Gold", COLOR(gold) },
    { 0, "Blade", COLOR(blade) },
    { 0, "Mail", COLOR(mail) },
    { 0, "Leather", COLOR(leather) },
    { 0, "Eyes", COLOR(eyes) },
};

const params_desc_t knight_params_desc = {
    .items = items,
    .num = COUNTOF(items),
    .defaults = &defaults,
    .size = sizeof(knight_params_t),
};

static struct {
    bool valid;
    knight_params_t params;
    knight_shape_t shape;
} state;

// NOTE: with the default parameters, the result must be exactly the default joints
static knight_shape_t compute_shape(const knight_params_t* p) {
    const joints_t* def = &knight_default_joints;
    knight_shape_t s = { 0 };
    joints_t* j = &s.joints;

    // from the ground upwards: foot, leg, torso
    s.foot = (deform_t){ .scale = vec3f(p->foot_size) };
    s.leg = (deform_t){
        .from = def->ankle,
        .to = deform_point(&s.foot, def->ankle),
        .scale = { p->leg_width, p->leg_length, p->leg_width },
    };
    const float lift = deform_point(&s.leg, def->leg).y - def->leg.y;
    const float hips = def->hips.y - WAIST;
    s.torso = (deform_t){
        .from = { 0, WAIST, 0 },
        .to = { 0, WAIST + lift - (p->torso_height - 1.0f) * hips, 0 },
        .scale = { p->torso_width, p->torso_height, p->torso_width },
        .taper = (p->chest_width - 1.0f) / (def->arm.y - WAIST),
    };
    const float leg_x = deform_point(&s.torso, def->leg).x;
    s.foot.from.x = def->leg.x;
    s.foot.to.x = s.leg.to.x = leg_x;
    j->hips = deform_point(&s.torso, def->hips);
    j->chest = deform_point(&s.torso, def->chest);
    j->leg = deform_point(&s.leg, def->leg);
    j->knee = deform_point(&s.leg, def->knee);
    j->ankle = deform_point(&s.leg, def->ankle);
    s.hips_height = j->hips.y / def->hips.y;

    s.arm = (deform_t){
        .from = def->arm,
        .to = deform_point(&s.torso, def->arm),
        .scale = { p->arm_width, p->arm_length, p->arm_width },
    };
    s.pauldron = (deform_t){ .from = s.arm.from, .to = s.arm.to, .scale = vec3f(p->pauldron_size) };
    j->arm = deform_point(&s.arm, def->arm);
    j->elbow = deform_point(&s.arm, def->elbow);
    j->wrist = deform_point(&s.arm, def->wrist);
    s.shoulder_offset = vm_sub(vm_sub(j->arm, j->chest), vm_sub(def->arm, def->chest));

    j->head = deform_point(&s.torso, def->head);
    const float head_width = p->head_size * p->head_width;
    s.head = (deform_t){
        .from = def->head,
        .to = j->head,
        .scale = { head_width, p->head_size * p->head_height, head_width },
    };
    j->eye = deform_point(&s.head, vec3(def->eye.x * p->eye_distance, def->eye.y, def->eye.z));
    const vec3_t base = knight_default_plume[0];
    s.crest = (deform_t){
        .from = base,
        .to = deform_point(&s.head, base),
        .scale = vec3f(p->head_size * p->plume_size),
    };
    for (int i = 0; i <= NUM_PLUME; i++) {
        s.plume[i] = deform_point(&s.crest, knight_default_plume[i]);
    }
    s.head_height = j->head.y / def->head.y;

    // these are modelled around the origin of their bones
    const vec3_t guard = vec3(0, 0.09f, 0);
    s.hand = (deform_t){ .scale = vec3f(p->hand_size) };
    s.weapon = (deform_t){
        .from = guard,
        .to = guard,
        .scale = { p->weapon_width, p->weapon_length, p->weapon_width },
    };
    s.shield = (deform_t){ .scale = { p->shield_width, p->shield_height, 1 } };
    return s;
}

void knight_set_params(const knight_params_t* params) {
    state.params = *params;
    state.shape = compute_shape(params);
    state.valid = true;
}

const knight_params_t* knight_params(void) {
    if (!state.valid) {
        knight_set_params(&defaults);
    }
    return &state.params;
}

const knight_shape_t* knight_shape(void) {
    if (!state.valid) {
        knight_set_params(&defaults);
    }
    return &state.shape;
}
