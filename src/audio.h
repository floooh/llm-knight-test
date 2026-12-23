// DISCLAIMER: this file is LLM generated
#pragma once
#include "common.h"

// Sound effects, synthesized once at startup and played back through a
// simple mixer using the sokol-audio push model (so everything runs on the main thread).

typedef enum {
    SOUND_STEP,
    SOUND_WHOOSH,
    SOUND_SMASH,
    SOUND_JUMP,
    SOUND_LAND,
    SOUND_SHIELD,
    SOUND_HORN,     // a single note, pitch 1.0 is C5
    NUM_SOUNDS,
} sound_t;

void audio_init(void);
void audio_shutdown(void);
void audio_update(void);        // call once per frame
void audio_play(sound_t sound, float gain, float pitch, float pan);     // pan: -1 (left) .. +1 (right)
void audio_toggle_mute(void);
bool audio_muted(void);
bool audio_suspended(void);     // true in browsers until the first user input

// lower level functions, don't depend on sokol-audio
void audio_synthesize(float sample_rate);
void audio_mix(float* frames, int num_frames);      // interleaved stereo
