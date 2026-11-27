#include "oscillator.h"

#include <math.h>
#include <stddef.h>

#define OSC_DEFAULT_SEED 0x6D2B79F5u
#define OSC_DEFAULT_FREQ 440.0
#define OSC_DEFAULT_AMP 0.8
#define OSC_DEFAULT_DUTY 0.5

static bool is_valid_finite(double value) {
    return isfinite(value);
}

/* Polynomial Bandlimited Step (PolyBLEP) residual to suppress aliasing on sharp edges. */
static double poly_blep(double t, double dt) {
    if (dt <= 0.0 || dt >= 0.5) {
        return 0.0;
    }
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

/* Shared rectangular wave generator used by both Square (duty=0.5) and Pulse. */
static double generate_pulse(double phase, double duty_cycle, double phase_inc, bool aa) {
    double raw = (phase < duty_cycle) ? 1.0 : -1.0;
    if (aa) {
        raw += poly_blep(phase, phase_inc);
        double falling_phase = phase + (1.0 - duty_cycle);
        if (falling_phase >= 1.0) {
            falling_phase -= 1.0;
        }
        raw -= poly_blep(falling_phase, phase_inc);
    }
    return raw;
}

/* Triangle wave in [-1.0, 1.0]: rises on [0, 0.5), falls on [0.5, 1.0). */
static double generate_triangle(double phase) {
    if (phase < 0.5) {
        return 4.0 * phase - 1.0;
    }
    return 3.0 - 4.0 * phase;
}

/* Rising sawtooth wave in [-1.0, 1.0) over phase [0, 1). */
static double generate_saw(double phase, double phase_inc, bool aa) {
    double raw = 2.0 * phase - 1.0;
    if (aa) {
        raw -= poly_blep(phase, phase_inc);
    }
    return raw;
}

/* Deterministic Xorshift32 PRNG mapped to [-1.0, 1.0]. */
static double generate_noise(Oscillator *osc) {
    uint32_t x = osc->noise_state;
    if (x == 0u) {
        x = OSC_DEFAULT_SEED;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    osc->noise_state = x;

    return ((double)x / (double)UINT32_MAX) * 2.0 - 1.0;
}

bool oscillator_init(Oscillator *osc, double sample_rate) {
    if (osc == NULL || !is_valid_finite(sample_rate) || sample_rate <= 0.0) {
        return false;
    }

    osc->waveform = OSC_WAVE_SQUARE;
    osc->anti_aliasing = true;
    osc->sample_rate = sample_rate;
    osc->frequency = OSC_DEFAULT_FREQ;
    osc->amplitude = OSC_DEFAULT_AMP;
    osc->duty_cycle = OSC_DEFAULT_DUTY;
    osc->phase = 0.0;
    osc->noise_state = OSC_DEFAULT_SEED;

    return true;
}

bool oscillator_set_frequency(Oscillator *osc, double frequency) {
    if (osc == NULL || !is_valid_finite(frequency) || frequency <= 0.0) {
        return false;
    }
    osc->frequency = frequency;
    return true;
}

bool oscillator_set_amplitude(Oscillator *osc, double amplitude) {
    if (osc == NULL || !is_valid_finite(amplitude) || amplitude < 0.0 || amplitude > 1.0) {
        return false;
    }
    osc->amplitude = amplitude;
    return true;
}

bool oscillator_set_waveform(Oscillator *osc, OscWaveform waveform) {
    if (osc == NULL) {
        return false;
    }
    if (waveform < OSC_WAVE_SQUARE || waveform > OSC_WAVE_NOISE) {
        return false;
    }
    osc->waveform = waveform;
    return true;
}

bool oscillator_set_duty_cycle(Oscillator *osc, double duty_cycle) {
    if (osc == NULL || !is_valid_finite(duty_cycle) || duty_cycle <= 0.0 || duty_cycle >= 1.0) {
        return false;
    }
    osc->duty_cycle = duty_cycle;
    return true;
}

void oscillator_set_anti_aliasing(Oscillator *osc, bool enabled) {
    if (osc != NULL) {
        osc->anti_aliasing = enabled;
    }
}

void oscillator_set_seed(Oscillator *osc, uint32_t seed) {
    if (osc == NULL) {
        return;
    }
    osc->noise_state = (seed != 0u) ? seed : OSC_DEFAULT_SEED;
}

void oscillator_reset_phase(Oscillator *osc) {
    if (osc == NULL) {
        return;
    }
    osc->phase = 0.0;
}

float oscillator_next_sample(Oscillator *osc) {
    if (osc == NULL || osc->sample_rate <= 0.0) {
        return 0.0f;
    }

    double phase_increment = osc->frequency / osc->sample_rate;
    double raw = 0.0;

    switch (osc->waveform) {
        case OSC_WAVE_SQUARE:
            raw = generate_pulse(osc->phase, 0.5, phase_increment, osc->anti_aliasing);
            break;
        case OSC_WAVE_PULSE:
            raw = generate_pulse(osc->phase, osc->duty_cycle, phase_increment, osc->anti_aliasing);
            break;
        case OSC_WAVE_TRIANGLE:
            raw = generate_triangle(osc->phase);
            break;
        case OSC_WAVE_SAW:
            raw = generate_saw(osc->phase, phase_increment, osc->anti_aliasing);
            break;
        case OSC_WAVE_NOISE:
            raw = generate_noise(osc);
            break;
        default:
            raw = 0.0;
            break;
    }

    /* Advance normalized phase in [0.0, 1.0) for periodic waveforms. */
    if (osc->waveform != OSC_WAVE_NOISE) {
        osc->phase += phase_increment;
        if (osc->phase >= 1.0) {
            osc->phase -= floor(osc->phase);
        }
    }

    return (float)(raw * osc->amplitude);
}

size_t oscillator_process_block(Oscillator *osc, float *output, size_t num_samples) {
    if (osc == NULL || output == NULL || num_samples == 0) {
        return 0;
    }

    for (size_t i = 0; i < num_samples; ++i) {
        output[i] = oscillator_next_sample(osc);
    }

    return num_samples;
}

const char *oscillator_waveform_name(OscWaveform waveform) {
    switch (waveform) {
        case OSC_WAVE_SQUARE:
            return "square";
        case OSC_WAVE_PULSE:
            return "pulse";
        case OSC_WAVE_TRIANGLE:
            return "triangle";
        case OSC_WAVE_SAW:
            return "saw";
        case OSC_WAVE_NOISE:
            return "noise";
        default:
            return "unknown";
    }
}
