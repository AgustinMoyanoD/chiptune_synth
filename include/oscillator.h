#ifndef CHIPTUNE_OSCILLATOR_H
#define CHIPTUNE_OSCILLATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Supported waveform types for the chiptune oscillator engine.
 */
typedef enum {
    OSC_WAVE_SQUARE = 0,
    OSC_WAVE_PULSE,
    OSC_WAVE_TRIANGLE,
    OSC_WAVE_SAW,
    OSC_WAVE_NOISE
} OscWaveform;

/**
 * @brief Encapsulates the internal state and parameters of a single oscillator.
 */
typedef struct {
    OscWaveform waveform;
    bool anti_aliasing;
    double sample_rate;
    double frequency;
    double amplitude;
    double duty_cycle;
    double phase;
    uint32_t noise_state;
} Oscillator;

/**
 * @brief Initializes an oscillator with safe default values.
 *
 * Defaults:
 * - waveform: OSC_WAVE_SQUARE
 * - frequency: 440.0 Hz
 * - amplitude: 0.8
 * - duty_cycle: 0.5 (50%)
 * - phase: 0.0
 * - noise_state: 0x6D2B79F5u (non-zero deterministic seed)
 *
 * @param osc Pointer to the Oscillator instance.
 * @param sample_rate Sampling rate in Hz (must be > 0).
 * @return true on success, false if osc is NULL or sample_rate is invalid.
 */
bool oscillator_init(Oscillator *osc, double sample_rate);

/**
 * @brief Sets the oscillation frequency in Hz.
 *
 * @param osc Pointer to the Oscillator instance.
 * @param frequency Frequency in Hz (must be > 0 and finite).
 * @return true on success, false on invalid input.
 */
bool oscillator_set_frequency(Oscillator *osc, double frequency);

/**
 * @brief Sets the output amplitude in the normalized range [0.0, 1.0].
 *
 * @param osc Pointer to the Oscillator instance.
 * @param amplitude Linear amplitude in [0.0, 1.0].
 * @return true on success, false on invalid input.
 */
bool oscillator_set_amplitude(Oscillator *osc, double amplitude);

/**
 * @brief Selects the active waveform type.
 *
 * @param osc Pointer to the Oscillator instance.
 * @param waveform Waveform enum value.
 * @return true on success, false if osc is NULL or waveform is invalid.
 */
bool oscillator_set_waveform(Oscillator *osc, OscWaveform waveform);

/**
 * @brief Sets the duty cycle (pulse width) for OSC_WAVE_PULSE.
 *
 * @param osc Pointer to the Oscillator instance.
 * @param duty_cycle Duty cycle in (0.0, 1.0), e.g., 0.5 for 50%.
 * @return true on success, false on invalid input.
 */
bool oscillator_set_duty_cycle(Oscillator *osc, double duty_cycle);

void oscillator_set_anti_aliasing(Oscillator *osc, bool enabled);

/**
 * @brief Sets the internal PRNG seed for deterministic noise generation.
 *
 * @param osc Pointer to the Oscillator instance.
 * @param seed 32-bit seed (if 0, a non-zero fallback seed is used).
 */
void oscillator_set_seed(Oscillator *osc, uint32_t seed);

/**
 * @brief Resets the oscillator phase accumulator to 0.0.
 *
 * @param osc Pointer to the Oscillator instance.
 */
void oscillator_reset_phase(Oscillator *osc);

/**
 * @brief Generates the next single audio sample in [-1.0, 1.0] and advances phase.
 *
 * @param osc Pointer to the Oscillator instance.
 * @return Generated sample in [-1.0f, 1.0f], or 0.0f if osc is NULL.
 */
float oscillator_next_sample(Oscillator *osc);

/**
 * @brief Generates a block of consecutive audio samples, preserving phase.
 *
 * @param osc Pointer to the Oscillator instance.
 * @param output Destination buffer for normalized samples in [-1.0f, 1.0f].
 * @param num_samples Number of samples to generate.
 * @return Number of samples actually written (0 on invalid arguments).
 */
size_t oscillator_process_block(Oscillator *osc, float *output, size_t num_samples);

/**
 * @brief Returns a human-readable name for a waveform type.
 *
 * @param waveform Waveform enum value.
 * @return Static string name (e.g., "square", "pulse", "triangle", "saw", "noise").
 */
const char *oscillator_waveform_name(OscWaveform waveform);

#endif /* CHIPTUNE_OSCILLATOR_H */
