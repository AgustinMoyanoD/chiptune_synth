#ifndef CHIPTUNE_EFFECTS_H
#define CHIPTUNE_EFFECTS_H

#include "tempo.h"

#include <stdbool.h>
#include <stddef.h>

#define FX_CHORUS_MAX_SAMPLES 8192u
#define FX_DELAY_MAX_SAMPLES 65536u
#define FX_REVERB_NUM_COMBS 4u
#define FX_REVERB_NUM_ALLPASS 2u
#define FX_REVERB_MAX_COMB_SAMPLES 8192u
#define FX_REVERB_MAX_AP_SAMPLES 2048u

/**
 * @brief Modulated delay line chorus effect.
 */
typedef struct {
    bool enabled;
    bool tempo_sync;
    TempoDivision sync_div;
    double bpm;
    double sample_rate;
    double rate_hz;
    double depth;
    double mix;
    double lfo_phase;
    float buffer[FX_CHORUS_MAX_SAMPLES];
    size_t write_idx;
} ChorusEffect;

/**
 * @brief Feedback delay line effect.
 */
typedef struct {
    bool enabled;
    bool tempo_sync;
    TempoDivision sync_div;
    double bpm;
    double sample_rate;
    double delay_ms;
    double feedback;
    double mix;
    float buffer[FX_DELAY_MAX_SAMPLES];
    size_t write_idx;
} DelayEffect;

/**
 * @brief Schroeder-style reverb (4 damped parallel combs + 2 series allpasses).
 */
typedef struct {
    bool enabled;
    bool tempo_sync;
    TempoDivision sync_div;
    double bpm;
    double sample_rate;
    double room_size;
    double damping;
    double mix;

    float comb_buf[FX_REVERB_NUM_COMBS][FX_REVERB_MAX_COMB_SAMPLES];
    size_t comb_len[FX_REVERB_NUM_COMBS];
    size_t comb_idx[FX_REVERB_NUM_COMBS];
    float comb_lp[FX_REVERB_NUM_COMBS];

    float ap_buf[FX_REVERB_NUM_ALLPASS][FX_REVERB_MAX_AP_SAMPLES];
    size_t ap_len[FX_REVERB_NUM_ALLPASS];
    size_t ap_idx[FX_REVERB_NUM_ALLPASS];
} ReverbEffect;

/**
 * @brief Complete post-mix effects chain: Chorus -> Delay -> Reverb.
 */
typedef struct {
    ChorusEffect chorus;
    DelayEffect delay;
    ReverbEffect reverb;
} EffectsChain;

bool effects_init(EffectsChain *fx, double sample_rate);
void effects_reset(EffectsChain *fx);

bool effects_set_chorus(EffectsChain *fx, bool enabled, double rate_hz, double depth, double mix);
bool effects_set_delay(EffectsChain *fx, bool enabled, double delay_ms, double feedback, double mix);
bool effects_set_reverb(EffectsChain *fx, bool enabled, double room_size, double damping, double mix);

bool effects_set_bpm(EffectsChain *fx, double bpm);
bool effects_set_chorus_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div);
bool effects_set_delay_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div);
bool effects_set_reverb_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div);

float effects_process_sample(EffectsChain *fx, float input);
size_t effects_process_block(EffectsChain *fx, float *buffer, size_t num_samples);

#endif /* CHIPTUNE_EFFECTS_H */
