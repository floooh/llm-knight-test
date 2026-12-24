// LLM maintained
#pragma once
// All types of characters in the game.
#include "character/character.h"

typedef enum { CAST_KNIGHT, CAST_SAMURAI, CAST_ZOMBIE, NUM_CAST } cast_t;

extern const character_type_t* const cast_types[NUM_CAST];
// call before anything else which uses characters
void cast_init(void);
