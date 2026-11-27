#ifndef CHIPTUNE_SYNTH_H
#define CHIPTUNE_SYNTH_H

#include "effects.h"
#include "voice.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SYNTH_MAX_VOICES 16u

/**
 * @brief Polyphonic chiptune synthesizer engine.
 *
 * Manages a pool of voices, coordinates oscillators and envelopes,
 * mixes active voices, and applies master volume.
 */
typedef struct {
    Voice voices[SYNTH_MAX_VOICES];
    EffectsChain effects;
    double sample_rate;
    OscWaveform waveform;
    bool anti_aliasing;
    double duty_cycle;
    double pitch_bend_semitones;
    bool filter_enabled;
    double filter_cutoff_hz;
    double filter_resonance;
    double svf_ic1eq;
    double svf_ic2eq;
    double attack_sec;
    double decay_sec;
    double sustain_level;
    double release_sec;
    double bpm;
    bool env_tempo_sync;
    TempoDivision env_attack_div;
    TempoDivision env_decay_div;
    TempoDivision env_release_div;
    float master_volume;
    bool sustain_pedal;
    uint64_t note_counter;
} Synth;

/**
 * @brief Initializes the synthesizer and all voices in the pool.
 */
bool synth_init(Synth *synth, double sample_rate);

/**
 * @brief Triggers a MIDI note (0..127) with normalized velocity [0.0f, 1.0f].
 *
 * A velocity <= 0.0f is treated as a note-off per MIDI convention.
 */
bool synth_note_on(Synth *synth, int midi_note, float velocity);

/**
 * @brief Releases any held voice matching the given MIDI note.
 */
void synth_note_off(Synth *synth, int midi_note);
void synth_set_sustain_pedal(Synth *synth, bool down);

/**
 * @brief Releases all currently held notes (enters Release stage).
 */
void synth_all_notes_off(Synth *synth);

/**
 * @brief Immediately silences and resets all voices.
 */
void synth_panic(Synth *synth);

bool synth_set_waveform(Synth *synth, OscWaveform waveform);
bool synth_set_duty_cycle(Synth *synth, double duty_cycle);
void synth_set_anti_aliasing(Synth *synth, bool enabled);
void synth_set_pitch_bend(Synth *synth, double semitones);
bool synth_set_filter(Synth *synth, bool enabled, double cutoff_hz, double resonance);
bool synth_set_adsr(Synth *synth, double attack_sec, double decay_sec,
                    double sustain_level, double release_sec);
bool synth_set_master_volume(Synth *synth, float volume);

bool synth_set_chorus(Synth *synth, bool enabled, double rate_hz, double depth, double mix);
bool synth_set_delay(Synth *synth, bool enabled, double delay_ms, double feedback, double mix);
bool synth_set_reverb(Synth *synth, bool enabled, double room_size, double damping, double mix);

bool synth_set_bpm(Synth *synth, double bpm);
bool synth_set_envelope_sync(Synth *synth, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div);
bool synth_set_chorus_sync(Synth *synth, bool enabled, TempoDivision div);
bool synth_set_delay_sync(Synth *synth, bool enabled, TempoDivision div);
bool synth_set_reverb_sync(Synth *synth, bool enabled, TempoDivision div);

/**
 * @brief Returns the number of currently active (non-idle) voices.
 */
size_t synth_active_voice_count(const Synth *synth);

/**
 * @brief Processes active voices, mixes them, applies master volume, and writes to output.
 *
 * @param synth Pointer to the Synth instance.
 * @param output Destination mono audio buffer.
 * @param num_samples Number of samples to render.
 * @return Number of samples written (0 on invalid arguments).
 */
size_t synth_process_block(Synth *synth, float *output, size_t num_samples);

#endif /* CHIPTUNE_SYNTH_H */
