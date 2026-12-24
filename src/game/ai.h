// LLM maintained
#pragma once
// A simple state machine which controls a character in the same way as the player (via character_input_t)
#include "character/character.h"

typedef enum { AI_IDLE, AI_WANDER, AI_PERFORM, AI_FIGHT } ai_state_t;

typedef struct {
    ai_state_t state;
    float timer;            // until the current state ends
    float decision_timer;   // until the next decision in a fight
    int target;             // opponent in a fight
    int combo;              // number of attacks which are still to come
    int num_moves;          // number of random moves which are still to come
    bool block, saw_attack, run;
    float avoid_timer, avoid;   // steers around other characters
    vec3_t home, goal;
    rng_t rng;
} ai_t;

void ai_init(ai_t* ai, vec3_t home, uint32_t seed);
// 'ais' and 'characters' are all characters, 'self' is the one which is updated
void ai_update(ai_t* ais, const character_t* characters, int num, int self, character_input_t* in, float dt);
// call this instead of ai_update() for a character which is controlled by the player
void ai_update_player(ai_t* ais, int self, float dt);
// call this when a character got hit by another one
void ai_provoke(ai_t* ai, int attacker);
