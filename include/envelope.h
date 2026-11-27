#ifndef CHIPTUNE_ENVELOPE_H
#define CHIPTUNE_ENVELOPE_H

#include "tempo.h"

#include <stdbool.h>

/**
 * @brief Stages of an ADSR amplitude envelope.
 */
typedef enum {
    ENV_STAGE_IDLE = 0,
    ENV_STAGE_ATTACK,
    ENV_STAGE_DECAY,
    ENV_STAGE_SUSTAIN,
    ENV_STAGE_RELEASE
} EnvelopeStage;

/**
 * @brief Linear ADSR envelope generator with per-sample state.
 */
typedef struct {
    double sample_rate;
    double attack_sec;
    double decay_sec;
    double sustain_level;
    double release_sec;

    bool tempo_sync;
    double bpm;
    TempoDivision attack_div;
    TempoDivision decay_div;
    TempoDivision release_div;

    EnvelopeStage stage;
    double level;
    double release_start_level;
} Envelope;

/**
 * @brief Initializes an envelope with default ADSR settings.
 *
 * Defaults: attack=0.01s, decay=0.1s, sustain=0.7, release=0.2s.
 *
 * @param env Pointer to the Envelope instance.
 * @param sample_rate Sampling rate in Hz (must be > 0).
 * @return true on success, false if env is NULL or sample_rate is invalid.
 */
bool envelope_init(Envelope *env, double sample_rate);

/**
 * @brief Configures all ADSR parameters at once.
 *
 * @param env Pointer to the Envelope instance.
 * @param attack_sec Attack time in seconds (>= 0.0).
 * @param decay_sec Decay time in seconds (>= 0.0).
 * @param sustain_level Sustain level in [0.0, 1.0].
 * @param release_sec Release time in seconds (>= 0.0).
 * @return true on success, false if any parameter is invalid.
 */
bool envelope_set_adsr(Envelope *env, double attack_sec, double decay_sec,
                       double sustain_level, double release_sec);

bool envelope_set_attack(Envelope *env, double attack_sec);
bool envelope_set_decay(Envelope *env, double decay_sec);
bool envelope_set_sustain(Envelope *env, double sustain_level);
bool envelope_set_release(Envelope *env, double release_sec);

bool envelope_set_bpm(Envelope *env, double bpm);
bool envelope_set_tempo_sync(Envelope *env, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div);

/**
 * @brief Triggers the Attack stage (note pressed).
 *
 * Continues smoothly from the current level to avoid clicks on retrigger.
 */
void envelope_note_on(Envelope *env);

/**
 * @brief Triggers the Release stage (note released).
 */
void envelope_note_off(Envelope *env);

/**
 * @brief Immediately resets the envelope to IDLE with level 0.0.
 */
void envelope_reset(Envelope *env);

/**
 * @brief Advances the envelope by one sample and returns the gain in [0.0, 1.0].
 */
float envelope_next_sample(Envelope *env);

/**
 * @brief Returns true if the envelope is not in ENV_STAGE_IDLE.
 */
bool envelope_is_active(const Envelope *env);

#endif /* CHIPTUNE_ENVELOPE_H */
