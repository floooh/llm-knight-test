// LLM maintained
#include "game/cast.h"
#include "knight/knight.h"
#include "samurai/samurai.h"
#include "zombie/zombie.h"

const character_type_t* const cast_types[NUM_CAST] = {
    [CAST_KNIGHT] = &knight_type,
    [CAST_SAMURAI] = &samurai_type,
    [CAST_ZOMBIE] = &zombie_type,
};

void cast_init(void) {
    for (int i = 0; i < NUM_CAST; i++) {
        character_type_init(cast_types[i]);
    }
}
