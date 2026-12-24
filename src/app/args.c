// LLM maintained
#include <string.h>
#include "sokol_args.h"
#include "app/args.h"

// NOTE: atof() would add about 8 KB (gzipped) to the web version
static float parse_float(const char* s) {
    const float sign = *s == '-' ? -1.0f : 1.0f;
    if (*s == '-' || *s == '+') {
        s++;
    }
    float value = 0, scale = 1;
    for (; *s >= '0' && *s <= '9'; s++) {
        value = value * 10.0f + (float)(*s - '0');
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) {
            scale *= 0.1f;
            value += (float)(*s - '0') * scale;
        }
    }
    return sign * value;
}

static arg_number_t parse_number(const char* name) {
    return (arg_number_t){ .is_set = sargs_exists(name), .value = parse_float(sargs_value(name)) };
}

static bool has_value(const char* name, const char* value) {
    return 0 == strcmp(sargs_value(name), value);
}

static arg_action_t parse_action(void) {
    static const char* names[NUM_ARG_ACTIONS] = {
        [ARG_ACTION_NONE] = "",
        [ARG_ACTION_SLASH] = "slash",
        [ARG_ACTION_SMASH] = "smash",
        [ARG_ACTION_SPIN] = "spin",
        [ARG_ACTION_CHEER] = "cheer",
        [ARG_ACTION_DANCE] = "dance",
        [ARG_ACTION_BLOCK] = "block",
        [ARG_ACTION_JUMP] = "jump",
        [ARG_ACTION_WALK] = "walk",
        [ARG_ACTION_RUN] = "run",
        [ARG_ACTION_HIT] = "hit",
        [ARG_ACTION_FALL] = "fall",
    };
    for (int i = 0; i < NUM_ARG_ACTIONS; i++) {
        if (has_value("action", names[i])) {
            return (arg_action_t)i;
        }
    }
    return ARG_ACTION_NONE;
}

static equipment_t parse_equipment(void) {
    return (equipment_t){
        .helmet = has_value("helmet", "round") ? HELMET_ROUND
            : (has_value("helmet", "hound") ? HELMET_HOUND : HELMET_BUCKET),
        .weapon = has_value("weapon", "star") ? WEAPON_MORNING_STAR : WEAPON_SWORD,
        .shield = has_value("shield", "round") ? SHIELD_ROUND : SHIELD_HEATER,
    };
}

args_t args_parse(int argc, char* argv[]) {
    sargs_setup(&(sargs_desc){ .argc = argc, .argv = argv });
    const args_t args = {
        .action = parse_action(),
        .freeze = parse_number("freeze"),
        .yaw = parse_number("yaw"),
        .pitch = parse_number("pitch"),
        .dist = parse_number("dist"),
        .crowd = parse_number("crowd"),
        .equipment = parse_equipment(),
        .designer = sargs_exists("designer"),
        .simple_cloth = has_value("cape", "simple"),
        .no_help = sargs_exists("nohelp"),
    };
    // nothing in args_t points to the strings
    sargs_shutdown();
    return args;
}
