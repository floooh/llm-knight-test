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

static cast_t parse_character(void) {
    for (int i = 0; i < NUM_CAST; i++) {
        if (has_value("character", cast_types[i]->name.arg)) {
            return (cast_t)i;
        }
    }
    return CAST_KNIGHT;
}

static look_t parse_look(const character_type_t* type) {
    look_t look = { 0 };
    for (int s = 0; s < MAX_SLOTS; s++) {
        const slot_t* slot = &type->slots[s];
        for (int i = 0; i < slot->num_items; i++) {
            if (has_value(slot->name.arg, slot->items[i].arg)) {
                look.items[s] = i;
            }
        }
    }
    return look;
}

args_t args_parse(int argc, char* argv[]) {
    sargs_setup(&(sargs_desc){ .argc = argc, .argv = argv });
    const cast_t character = parse_character();
    const args_t args = {
        .action = parse_action(),
        .freeze = parse_number("freeze"),
        .yaw = parse_number("yaw"),
        .pitch = parse_number("pitch"),
        .dist = parse_number("dist"),
        .crowd = parse_number("crowd"),
        .character = character,
        .look = parse_look(cast_types[character]),
        .designer = sargs_exists("designer"),
        .simple_cloth = has_value("cape", "simple"),
        .no_help = sargs_exists("nohelp"),
    };
    // nothing in args_t points to the strings
    sargs_shutdown();
    return args;
}
