// LLM maintained
#pragma once
//------------------------------------------------------------------------------
//  Optional command line args, or URL args in the browser (mainly for testing):
//
//  action=[slash|smash|spin|cheer|dance|block|jump|walk|run|hit|fall]  trigger an action...
//  freeze=[seconds]    ...and freeze the simulation at that time
//  yaw=, pitch=, dist= camera position in degrees and meters
//  character=[knight|samurai|zombie]  and its equipment:
//    knight:   helmet=[bucket|round|hound], weapon=[sword|star], shield=[heater|round]
//    samurai:  helmet=[kabuto|hat|fox], weapon=[katana|kanabo], back=[banner|quiver]
//    zombie:   helmet=[sack|bucket|bandage], weapon=[bone|cleaver|shovel], back=[cape|grave|arrows]
//  crowd=[number]      start with many characters (up to 512)
//  designer=1          start with the character designer (only useful in knight-ui)
//  cape=simple         no cloth simulation, for testing the fallback (ignored by knight-compute)
//  nohelp=1            start with the help text hidden
//------------------------------------------------------------------------------
#include <stdbool.h>
#include "game/cast.h"

typedef enum {
    ARG_ACTION_NONE,
    ARG_ACTION_SLASH,
    ARG_ACTION_SMASH,
    ARG_ACTION_SPIN,
    ARG_ACTION_CHEER,
    ARG_ACTION_DANCE,
    ARG_ACTION_BLOCK,
    ARG_ACTION_JUMP,
    ARG_ACTION_WALK,
    ARG_ACTION_RUN,
    ARG_ACTION_HIT,
    ARG_ACTION_FALL,
    NUM_ARG_ACTIONS,
} arg_action_t;

typedef struct {
    bool is_set;
    float value;            // 0 if this isn't a number
} arg_number_t;

typedef struct {
    arg_action_t action;
    arg_number_t freeze;
    arg_number_t yaw, pitch, dist;
    arg_number_t crowd;
    cast_t character;
    look_t look;
    bool designer;
    bool simple_cloth;
    bool no_help;
} args_t;

args_t args_parse(int argc, char* argv[]);
