#include "effects.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define CHORUS_BASE_DELAY_SEC 0.015
#define CHORUS_MOD_RANGE_SEC 0.005

static double clamp_d(double v, double lo, double hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static size_t scale_delay_samples(size_t base_44k, double sample_rate, size_t max_len) {
    double scaled = (double)base_44k * (sample_rate / 44100.0);
    size_t len = (size_t)llround(scaled);
    if (len < 1u) {
        len = 1u;
    }
    if (len >= max_len) {
        len = max_len - 1u;
    }
    return len;
}

/* ---------------- Chorus ---------------- */

static void chorus_init(ChorusEffect *c, double sample_rate) {
    memset(c, 0, sizeof(*c));
    c->enabled = false;
    c->tempo_sync = false;
    c->sync_div = TEMPO_DIV_1_1;
    c->bpm = 120.0;
    c->sample_rate = sample_rate;
    c->rate_hz = 1.2;
    c->depth = 0.6;
    c->mix = 0.35;
}

static float chorus_process(ChorusEffect *c, float input) {
    c->buffer[c->write_idx] = input;

    double lfo = sin(2.0 * M_PI * c->lfo_phase);
    double delay_sec = CHORUS_BASE_DELAY_SEC + lfo * (CHORUS_MOD_RANGE_SEC * c->depth);
    double delay_samples = clamp_d(delay_sec * c->sample_rate, 1.0, (double)(FX_CHORUS_MAX_SAMPLES - 2u));

    /* Fractional read with linear interpolation. */
    size_t int_delay = (size_t)delay_samples;
    double frac = delay_samples - (double)int_delay;

    size_t idx0 = (c->write_idx + FX_CHORUS_MAX_SAMPLES - int_delay) % FX_CHORUS_MAX_SAMPLES;
    size_t idx1 = (idx0 + FX_CHORUS_MAX_SAMPLES - 1u) % FX_CHORUS_MAX_SAMPLES;

    float delayed = (float)((1.0 - frac) * c->buffer[idx0] + frac * c->buffer[idx1]);

    double rate = c->tempo_sync
                      ? clamp_d(1.0 / tempo_div_to_seconds(c->bpm, c->sync_div), 0.05, 20.0)
                      : c->rate_hz;

    c->write_idx = (c->write_idx + 1u) % FX_CHORUS_MAX_SAMPLES;
    c->lfo_phase += rate / c->sample_rate;
    if (c->lfo_phase >= 1.0) {
        c->lfo_phase -= floor(c->lfo_phase);
    }

    if (!c->enabled) {
        return input;
    }
    return (float)((1.0 - c->mix) * input + c->mix * delayed);
}

/* ---------------- Delay ---------------- */

static void delay_init(DelayEffect *d, double sample_rate) {
    memset(d, 0, sizeof(*d));
    d->enabled = false;
    d->tempo_sync = false;
    d->sync_div = TEMPO_DIV_1_8;
    d->bpm = 120.0;
    d->sample_rate = sample_rate;
    d->delay_ms = 250.0;
    d->feedback = 0.40;
    d->mix = 0.30;
}

static float delay_process(DelayEffect *d, float input) {
    double effective_ms = d->tempo_sync
                              ? clamp_d(tempo_div_to_seconds(d->bpm, d->sync_div) * 1000.0, 10.0, 1400.0)
                              : d->delay_ms;
    size_t delay_samples = (size_t)llround((effective_ms * 0.001) * d->sample_rate);
    if (delay_samples < 1u) {
        delay_samples = 1u;
    }
    if (delay_samples >= FX_DELAY_MAX_SAMPLES) {
        delay_samples = FX_DELAY_MAX_SAMPLES - 1u;
    }

    size_t read_idx = (d->write_idx + FX_DELAY_MAX_SAMPLES - delay_samples) % FX_DELAY_MAX_SAMPLES;
    float delayed = d->buffer[read_idx];

    if (d->enabled) {
        d->buffer[d->write_idx] = input + (float)(delayed * d->feedback);
    } else {
        d->buffer[d->write_idx] = 0.0f;
    }
    d->write_idx = (d->write_idx + 1u) % FX_DELAY_MAX_SAMPLES;

    if (!d->enabled) {
        return input;
    }
    return (float)((1.0 - d->mix) * input + d->mix * delayed);
}

/* ---------------- Reverb (Schroeder) ---------------- */

static void reverb_init(ReverbEffect *r, double sample_rate) {
    static const size_t k_comb_44k[FX_REVERB_NUM_COMBS] = {1557u, 1617u, 1491u, 1422u};
    static const size_t k_ap_44k[FX_REVERB_NUM_ALLPASS] = {225u, 556u};

    memset(r, 0, sizeof(*r));
    r->enabled = false;
    r->tempo_sync = false;
    r->sync_div = TEMPO_DIV_1_1;
    r->bpm = 120.0;
    r->sample_rate = sample_rate;
    r->room_size = 0.70;
    r->damping = 0.40;
    r->mix = 0.25;

    for (size_t i = 0; i < FX_REVERB_NUM_COMBS; ++i) {
        r->comb_len[i] = scale_delay_samples(k_comb_44k[i], sample_rate, FX_REVERB_MAX_COMB_SAMPLES);
    }
    for (size_t i = 0; i < FX_REVERB_NUM_ALLPASS; ++i) {
        r->ap_len[i] = scale_delay_samples(k_ap_44k[i], sample_rate, FX_REVERB_MAX_AP_SAMPLES);
    }
}

static float reverb_process(ReverbEffect *r, float input) {
    if (!r->enabled) {
        return input;
    }

    double comb_fb = 0.70 + 0.25 * r->room_size;
    if (r->tempo_sync) {
        double rt60 = clamp_d(tempo_div_to_seconds(r->bpm, r->sync_div), 0.1, 10.0);
        double avg_len = 0.0;
        for (size_t i = 0; i < FX_REVERB_NUM_COMBS; ++i) {
            avg_len += (double)r->comb_len[i];
        }
        double tau_avg = (avg_len / (double)FX_REVERB_NUM_COMBS) / r->sample_rate;
        comb_fb = clamp_d(pow(10.0, (-3.0 * tau_avg) / rt60), 0.45, 0.96);
    }
    double damp = 0.50 * r->damping;
    float wet = 0.0f;

    /* 4 parallel lowpass-damped feedback comb filters. */
    for (size_t i = 0; i < FX_REVERB_NUM_COMBS; ++i) {
        size_t idx = r->comb_idx[i];
        float out = r->comb_buf[i][idx];

        r->comb_lp[i] = (float)((1.0 - damp) * out + damp * r->comb_lp[i]);
        r->comb_buf[i][idx] = input * 0.25f + (float)(r->comb_lp[i] * comb_fb);

        r->comb_idx[i] = (idx + 1u) % r->comb_len[i];
        wet += out;
    }

    /* 2 series allpass diffusers (g = 0.5, flat magnitude response). */
    const float ap_g = 0.5f;
    for (size_t i = 0; i < FX_REVERB_NUM_ALLPASS; ++i) {
        size_t idx = r->ap_idx[i];
        float buf_out = r->ap_buf[i][idx];
        float out = -ap_g * wet + buf_out;
        r->ap_buf[i][idx] = wet + ap_g * out;
        r->ap_idx[i] = (idx + 1u) % r->ap_len[i];
        wet = out;
    }

    return (float)((1.0 - r->mix) * input + r->mix * wet);
}

/* ---------------- Public Chain API ---------------- */

bool effects_init(EffectsChain *fx, double sample_rate) {
    if (fx == NULL || !isfinite(sample_rate) || sample_rate <= 0.0) {
        return false;
    }

    chorus_init(&fx->chorus, sample_rate);
    delay_init(&fx->delay, sample_rate);
    reverb_init(&fx->reverb, sample_rate);
    return true;
}

void effects_reset(EffectsChain *fx) {
    if (fx == NULL) {
        return;
    }
    memset(fx->chorus.buffer, 0, sizeof(fx->chorus.buffer));
    fx->chorus.write_idx = 0u;
    fx->chorus.lfo_phase = 0.0;

    memset(fx->delay.buffer, 0, sizeof(fx->delay.buffer));
    fx->delay.write_idx = 0u;

    memset(fx->reverb.comb_buf, 0, sizeof(fx->reverb.comb_buf));
    memset(fx->reverb.comb_idx, 0, sizeof(fx->reverb.comb_idx));
    memset(fx->reverb.comb_lp, 0, sizeof(fx->reverb.comb_lp));
    memset(fx->reverb.ap_buf, 0, sizeof(fx->reverb.ap_buf));
    memset(fx->reverb.ap_idx, 0, sizeof(fx->reverb.ap_idx));
}

bool effects_set_chorus(EffectsChain *fx, bool enabled, double rate_hz, double depth, double mix) {
    if (fx == NULL || !isfinite(rate_hz) || !isfinite(depth) || !isfinite(mix)) {
        return false;
    }
    fx->chorus.enabled = enabled;
    fx->chorus.rate_hz = clamp_d(rate_hz, 0.1, 10.0);
    fx->chorus.depth = clamp_d(depth, 0.0, 1.0);
    fx->chorus.mix = clamp_d(mix, 0.0, 1.0);
    return true;
}

bool effects_set_delay(EffectsChain *fx, bool enabled, double delay_ms, double feedback, double mix) {
    if (fx == NULL || !isfinite(delay_ms) || !isfinite(feedback) || !isfinite(mix)) {
        return false;
    }
    fx->delay.enabled = enabled;
    fx->delay.delay_ms = clamp_d(delay_ms, 10.0, 1000.0);
    fx->delay.feedback = clamp_d(feedback, 0.0, 0.90);
    fx->delay.mix = clamp_d(mix, 0.0, 1.0);
    return true;
}

bool effects_set_reverb(EffectsChain *fx, bool enabled, double room_size, double damping, double mix) {
    if (fx == NULL || !isfinite(room_size) || !isfinite(damping) || !isfinite(mix)) {
        return false;
    }
    fx->reverb.enabled = enabled;
    fx->reverb.room_size = clamp_d(room_size, 0.0, 1.0);
    fx->reverb.damping = clamp_d(damping, 0.0, 1.0);
    fx->reverb.mix = clamp_d(mix, 0.0, 1.0);
    return true;
}

bool effects_set_bpm(EffectsChain *fx, double bpm) {
    if (fx == NULL || !isfinite(bpm) || bpm <= 0.0) {
        return false;
    }
    double safe = tempo_clamp_bpm(bpm);
    fx->chorus.bpm = safe;
    fx->delay.bpm = safe;
    fx->reverb.bpm = safe;
    return true;
}

bool effects_set_chorus_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div) {
    if (fx == NULL || div < TEMPO_DIV_1_32 || div >= TEMPO_DIV_COUNT) {
        return false;
    }
    fx->chorus.tempo_sync = tempo_sync;
    fx->chorus.sync_div = div;
    return true;
}

bool effects_set_delay_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div) {
    if (fx == NULL || div < TEMPO_DIV_1_32 || div >= TEMPO_DIV_COUNT) {
        return false;
    }
    fx->delay.tempo_sync = tempo_sync;
    fx->delay.sync_div = div;
    return true;
}

bool effects_set_reverb_sync(EffectsChain *fx, bool tempo_sync, TempoDivision div) {
    if (fx == NULL || div < TEMPO_DIV_1_32 || div >= TEMPO_DIV_COUNT) {
        return false;
    }
    fx->reverb.tempo_sync = tempo_sync;
    fx->reverb.sync_div = div;
    return true;
}

float effects_process_sample(EffectsChain *fx, float input) {
    if (fx == NULL) {
        return input;
    }
    float sig = chorus_process(&fx->chorus, input);
    sig = delay_process(&fx->delay, sig);
    sig = reverb_process(&fx->reverb, sig);
    return sig;
}

size_t effects_process_block(EffectsChain *fx, float *buffer, size_t num_samples) {
    if (fx == NULL || buffer == NULL || num_samples == 0u) {
        return 0u;
    }
    for (size_t i = 0; i < num_samples; ++i) {
        buffer[i] = effects_process_sample(fx, buffer[i]);
    }
    return num_samples;
}
