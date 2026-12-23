// DISCLAIMER: this file is LLM generated
#include <stdlib.h>
#include <string.h>
#include "sokol_audio.h"
#include "sokol_log.h"
#include "audio.h"

#define MAX_VOICES (24)
#define MAX_MIX_FRAMES (512)

typedef struct {
    float* samples;
    int num;
} sample_t;

typedef struct {
    const sample_t* sample;     // null if voice is inactive
    float pos, step;
    float left, right;
} voice_t;

static struct {
    sample_t samples[NUM_SOUNDS];
    voice_t voices[MAX_VOICES];
    uint32_t rng;
    bool muted;
} audio;

//=== synthesis ===============================================================
static float rnd(void) {
    audio.rng ^= audio.rng << 13; audio.rng ^= audio.rng >> 17; audio.rng ^= audio.rng << 5;
    return (float)(audio.rng & 0xFFFF) / 65535.0f;
}
static float noise(void) { return rnd() * 2.0f - 1.0f; }
static float decay(float t, float time) { return t < 0 ? 0 : expf(-t / time); }

// state variable filter
typedef struct { float ic1, ic2, low, band; } filter_t;

static void filter(filter_t* f, float in, float freq, float q, float rate) {
    const float g = tanf(PI * fminf(freq / rate, 0.45f)), k = 1.0f / q;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = in - f->ic2;
    f->band = a1 * f->ic1 + a2 * v3;
    f->low = f->ic2 + a2 * f->ic1 + a3 * v3;
    f->ic1 = 2.0f * f->band - f->ic1;
    f->ic2 = 2.0f * f->low - f->ic2;
}

// inharmonic partials, the higher ones fade faster
static float metal(float t, float base, float time) {
    static const float ratios[] = { 1.0f, 1.483f, 1.932f, 2.546f, 2.63f, 3.897f, 5.12f };
    float v = 0;
    for (int i = 0; i < COUNTOF(ratios); i++) {
        v += sinf(2.0f * PI * base * ratios[i] * t + (float)i) * decay(t, time / (1.0f + 0.35f * (float)i)) / (1.0f + 0.3f * (float)i);
    }
    return v * 0.35f;
}

// heavy iron: low partials which ring for a long time, each one is a slightly
// detuned pair so that the sound is slowly beating
static float clong(float t) {
    static const struct { float freq, gain, time; } partials[] = {
        { 98, 0.55f, 0.75f }, { 187, 1.00f, 0.70f }, { 271, 0.80f, 0.55f }, { 394, 0.65f, 0.42f },
        { 533, 0.45f, 0.30f }, { 742, 0.30f, 0.18f }, { 1130, 0.18f, 0.09f }, { 1720, 0.10f, 0.04f },
    };
    float v = 0;
    for (int i = 0; i < COUNTOF(partials); i++) {
        const float w = 2.0f * PI * partials[i].freq * t;
        v += partials[i].gain * decay(t, partials[i].time) * (sinf(w) + 0.6f * sinf(w * 1.009f));
    }
    // a soft attack avoids a click
    return 0.35f * v * smoothf(0, 0.004f, t);
}

// low drum-like hit with falling pitch
static float thump(float t, float f0, float f1, float pitch_time, float time) {
    const float phase = f1 * t + (f0 - f1) * pitch_time * (1.0f - decay(t, pitch_time));
    return sinf(2.0f * PI * phase) * decay(t, time);
}

static void synthesize(sound_t sound, float duration, float level, float rate) {
    sample_t* s = &audio.samples[sound];
    free(s->samples);
    s->num = (int)(duration * rate);
    s->samples = calloc((size_t)s->num + 1, sizeof(float));     // one extra sample for interpolation
    filter_t f = { 0 };
    float phase = 0, peak = 0;
    for (int i = 0; i < s->num; i++) {
        const float t = (float)i / rate, u = t / duration;
        float v = 0;
        switch (sound) {
            case SOUND_STEP:
                filter(&f, noise(), 1400.0f, 0.8f, rate);
                v = 0.8f * thump(t, 150, 70, 0.02f, 0.035f) + 0.9f * f.low * decay(t, 0.014f) + 0.10f * metal(t - 0.008f, 2350, 0.045f);
                break;
            case SOUND_WHOOSH: {
                const float bell = powf(sinf(PI * powf(u, 0.7f)), 2.0f);
                filter(&f, noise(), 350.0f + 1900.0f * bell, 1.6f, rate);
                v = f.band * bell;
                break;
            }
            case SOUND_SMASH:
                // a short dull burst for the ground hit, and a big slab of iron
                filter(&f, noise(), 120.0f + 900.0f * decay(t, 0.03f), 0.7f, rate);
                v = 0.9f * thump(t, 190, 48, 0.04f, 0.16f) + 0.6f * f.low * decay(t, 0.045f) + 0.9f * clong(t);
                break;
            case SOUND_JUMP:
                phase += (210.0f + 330.0f * u) / rate;
                filter(&f, noise(), 700.0f + 1500.0f * u, 1.2f, rate);
                v = (0.55f * asinf(sinf(2.0f * PI * phase)) * 2.0f / PI + 0.35f * f.band) * sinf(PI * powf(u, 0.5f));
                break;
            case SOUND_LAND:
                filter(&f, noise(), 900.0f, 0.8f, rate);
                v = thump(t, 140, 50, 0.03f, 0.08f) + 0.7f * f.low * decay(t, 0.04f) + 0.12f * metal(t - 0.012f, 1750, 0.09f) + 0.07f * metal(t - 0.06f, 2100, 0.06f);
                break;
            case SOUND_SHIELD:
                filter(&f, noise(), 2200.0f, 0.9f, rate);
                v = 0.5f * thump(t, 260, 130, 0.02f, 0.05f) + 0.4f * f.band * decay(t, 0.012f) + 0.6f * metal(t, 480, 0.16f);
                break;
            case SOUND_HORN: {
                // two detuned sawtooth waves through a filter which opens with the note
                const float vibrato = 1.0f + 0.006f * sinf(2.0f * PI * 5.5f * t) * smoothf(0.15f, 0.35f, t);
                phase += 523.25f * vibrato / rate;
                const float p2 = phase * 1.004f;
                const float saw = 2.0f * (phase - floorf(phase)) - 1.0f + 2.0f * (p2 - floorf(p2)) - 1.0f;
                const float env = smoothf(0, 0.025f, t) * (0.55f + 0.45f * decay(t, 0.08f)) * (1.0f - smoothf(0.45f, 1.0f, u));
                filter(&f, saw * 0.5f, 700.0f + 2600.0f * env, 0.9f, rate);
                v = f.low * env;
                break;
            }
            default: break;
        }
        // no clicks at the end
        v *= fminf(1.0f, (duration - t) / 0.01f);
        s->samples[i] = v;
        peak = fmaxf(peak, fabsf(v));
    }
    for (int i = 0; i < s->num; i++) { s->samples[i] *= level / fmaxf(peak, 0.0001f); }
}

void audio_synthesize(float rate) {
    audio.rng = 0x12345678;
    memset(audio.voices, 0, sizeof(audio.voices));
    synthesize(SOUND_STEP, 0.18f, 0.30f, rate);
    synthesize(SOUND_WHOOSH, 0.30f, 0.45f, rate);
    synthesize(SOUND_SMASH, 2.20f, 0.95f, rate);
    synthesize(SOUND_JUMP, 0.20f, 0.30f, rate);
    synthesize(SOUND_LAND, 0.35f, 0.65f, rate);
    synthesize(SOUND_SHIELD, 0.55f, 0.45f, rate);
    synthesize(SOUND_HORN, 0.60f, 0.35f, rate);
}

//=== mixer ===================================================================
void audio_play(sound_t sound, float gain, float pitch, float pan) {
    // use a free voice, or steal the one that's closest to its end
    voice_t* voice = &audio.voices[0];
    float least = 1e9f;
    for (int i = 0; i < MAX_VOICES; i++) {
        voice_t* v = &audio.voices[i];
        const float remaining = v->sample ? (float)v->sample->num - v->pos : -1.0f;
        if (remaining < least) { least = remaining; voice = v; }
    }
    // a bit of variation so that repeated sounds don't get annoying
    if (sound != SOUND_HORN) {
        pitch *= 0.94f + 0.12f * rnd();
        gain *= 0.85f + 0.15f * rnd();
    }
    // constant power panning
    const float a = (clampf(pan, -1, 1) + 1.0f) * PI * 0.25f;
    *voice = (voice_t){ .sample = &audio.samples[sound], .step = pitch, .left = gain * cosf(a), .right = gain * sinf(a) };
}

void audio_mix(float* frames, int num_frames) {
    memset(frames, 0, (size_t)num_frames * 2 * sizeof(float));
    for (int i = 0; i < MAX_VOICES; i++) {
        voice_t* v = &audio.voices[i];
        for (int n = 0; n < num_frames && v->sample; n++) {
            const int p = (int)v->pos;
            if (p >= v->sample->num) { v->sample = 0; break; }
            const float s = mixf(v->sample->samples[p], v->sample->samples[p + 1], v->pos - (float)p);
            frames[n*2 + 0] += s * v->left;
            frames[n*2 + 1] += s * v->right;
            v->pos += v->step;
        }
    }
    // soft clipping
    for (int i = 0; i < num_frames * 2; i++) { frames[i] = audio.muted ? 0.0f : tanhf(frames[i]); }
}

//=== sokol-audio glue ========================================================
void audio_init(void) {
    // a shorter queue than the default to keep the latency low
    saudio_setup(&(saudio_desc){
        .num_channels = 2,
        .buffer_frames = 1024,
        .packet_frames = 128,
        .num_packets = 24,
        .logger.func = slog_func,
    });
    if (saudio_isvalid()) { audio_synthesize((float)saudio_sample_rate()); }
}

void audio_shutdown(void) {
    saudio_shutdown();
    for (int i = 0; i < NUM_SOUNDS; i++) { free(audio.samples[i].samples); }
    memset(&audio, 0, sizeof(audio));
}

void audio_update(void) {
    if (!saudio_isvalid()) { return; }
    if (saudio_suspended()) {
        // don't queue up sounds which would then all play at once
        memset(audio.voices, 0, sizeof(audio.voices));
        return;
    }
    const bool stereo = saudio_channels() == 2;
    for (int remaining = saudio_expect(); remaining > 0; remaining -= MAX_MIX_FRAMES) {
        static float frames[MAX_MIX_FRAMES * 2];
        const int num = remaining < MAX_MIX_FRAMES ? remaining : MAX_MIX_FRAMES;
        audio_mix(frames, num);
        if (!stereo) {
            for (int i = 0; i < num; i++) { frames[i] = 0.5f * (frames[i*2] + frames[i*2 + 1]); }
        }
        saudio_push(frames, num);
    }
}

void audio_toggle_mute(void) { audio.muted = !audio.muted; }
bool audio_muted(void) { return audio.muted; }
bool audio_suspended(void) { return saudio_isvalid() && saudio_suspended(); }
