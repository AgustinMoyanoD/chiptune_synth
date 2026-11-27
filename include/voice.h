#ifndef CHIPTUNE_VOICE_H
#define CHIPTUNE_VOICE_H

#include "envelope.h"
#include "oscillator.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Represents a single polyphonic synthesizer voice.
 *
 * Combines an Oscillator and an ADSR Envelope, bound to a MIDI note.
 */
typedef struct {
    Oscillator osc;
    Envelope env;
    int midi_note;
    float velocity;
    double pitch_bend_semitones;
    bool note_held;
    bool sustained;
    uint64_t age;
} Voice;

/**
 * @brief Converts a MIDI note number (0..127) to frequency in Hz (A4 = 69 = 440 Hz).
 */
double voice_midi_to_freq(int midi_note);

/**
 * @brief Initializes a voice with default oscillator and envelope settings.
 */
bool voice_init(Voice *voice, double sample_rate);

/**
 * @brief Triggers a MIDI note on this voice.
 *
 * @param voice Pointer to the Voice instance.
 * @param midi_note MIDI note number (0..127).
 * @param velocity Normalized velocity in [0.0f, 1.0f].
 * @param age Monotonic trigger order used for voice stealing.
 * @return true on success, false if arguments are invalid.
 */
bool voice_note_on(Voice *voice, int midi_note, float velocity, uint64_t age);

/**
 * @brief Releases the currently playing note on this voice (enters Release stage).
 */
void voice_note_off(Voice *voice);
void voice_hold_sustain(Voice *voice);
void voice_release_sustain(Voice *voice);

/**
 * @brief Immediately silences and resets the voice.
 */
void voice_reset(Voice *voice);

/**
 * @brief Returns true if the voice is still producing audio (envelope not IDLE).
 */
bool voice_is_active(const Voice *voice);

/**
 * @brief Returns true if the voice is active and its key is currently held (not released).
 */
bool voice_is_held(const Voice *voice);

bool voice_set_waveform(Voice *voice, OscWaveform waveform);
bool voice_set_duty_cycle(Voice *voice, double duty_cycle);
void voice_set_anti_aliasing(Voice *voice, bool enabled);
void voice_set_pitch_bend(Voice *voice, double semitones);
bool voice_set_adsr(Voice *voice, double attack_sec, double decay_sec,
                    double sustain_level, double release_sec);
bool voice_set_bpm(Voice *voice, double bpm);
bool voice_set_envelope_sync(Voice *voice, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div);

/**
 * @brief Generates the next audio sample for this voice (osc * env * velocity).
 */
float voice_next_sample(Voice *voice);

/**
 * @brief Generates a block of consecutive samples for this voice.
 */
size_t voice_process_block(Voice *voice, float *output, size_t num_samples);

#endif /* CHIPTUNE_VOICE_H */
