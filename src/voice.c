#include "voice.h"

#include <math.h>
#include <stddef.h>

double voice_midi_to_freq(int midi_note) {
    /* Standard 12-TET tuning: A4 (MIDI 69) = 440.0 Hz. */
    return 440.0 * pow(2.0, ((double)midi_note - 69.0) / 12.0);
}

bool voice_init(Voice *voice, double sample_rate) {
    if (voice == NULL) {
        return false;
    }
    if (!oscillator_init(&voice->osc, sample_rate)) {
        return false;
    }
    if (!envelope_init(&voice->env, sample_rate)) {
        return false;
    }

    /* Voice controls amplitude via envelope + velocity; keep oscillator at full scale. */
    oscillator_set_amplitude(&voice->osc, 1.0);
    voice->midi_note = -1;
    voice->velocity = 0.0f;
    voice->pitch_bend_semitones = 0.0;
    voice->note_held = false;
    voice->sustained = false;
    voice->age = 0u;
    return true;
}

static void voice_update_frequency(Voice *voice) {
    if (voice->midi_note >= 0 && voice->midi_note <= 127) {
        double base = voice_midi_to_freq(voice->midi_note);
        double bent = base * pow(2.0, voice->pitch_bend_semitones / 12.0);
        oscillator_set_frequency(&voice->osc, bent);
    }
}

bool voice_note_on(Voice *voice, int midi_note, float velocity, uint64_t age) {
    if (voice == NULL || midi_note < 0 || midi_note > 127) {
        return false;
    }
    if (!isfinite(velocity) || velocity < 0.0f) {
        velocity = 0.0f;
    } else if (velocity > 1.0f) {
        velocity = 1.0f;
    }

    bool retrigger_same_note = (voice_is_active(voice) && voice->midi_note == midi_note);
    if (!retrigger_same_note) {
        oscillator_reset_phase(&voice->osc);
    }

    voice->midi_note = midi_note;
    voice_update_frequency(voice);
    voice->velocity = velocity;
    voice->note_held = true;
    voice->sustained = false;
    voice->age = age;
    envelope_note_on(&voice->env);
    return true;
}

void voice_note_off(Voice *voice) {
    if (voice == NULL || !voice->note_held) {
        return;
    }
    voice->note_held = false;
    voice->sustained = false;
    envelope_note_off(&voice->env);
}

void voice_hold_sustain(Voice *voice) {
    if (voice == NULL || !voice->note_held) {
        return;
    }
    voice->note_held = false;
    voice->sustained = true;
}

void voice_release_sustain(Voice *voice) {
    if (voice == NULL || !voice->sustained) {
        return;
    }
    voice->sustained = false;
    if (!voice->note_held && voice_is_active(voice)) {
        envelope_note_off(&voice->env);
    }
}

void voice_reset(Voice *voice) {
    if (voice == NULL) {
        return;
    }
    oscillator_reset_phase(&voice->osc);
    envelope_reset(&voice->env);
    voice->midi_note = -1;
    voice->velocity = 0.0f;
    voice->note_held = false;
    voice->sustained = false;
    voice->age = 0u;
}

bool voice_is_active(const Voice *voice) {
    if (voice == NULL) {
        return false;
    }
    return envelope_is_active(&voice->env);
}

bool voice_is_held(const Voice *voice) {
    if (voice == NULL) {
        return false;
    }
    return voice->note_held;
}

bool voice_set_waveform(Voice *voice, OscWaveform waveform) {
    if (voice == NULL) {
        return false;
    }
    return oscillator_set_waveform(&voice->osc, waveform);
}

bool voice_set_duty_cycle(Voice *voice, double duty_cycle) {
    if (voice == NULL) {
        return false;
    }
    return oscillator_set_duty_cycle(&voice->osc, duty_cycle);
}

void voice_set_anti_aliasing(Voice *voice, bool enabled) {
    if (voice != NULL) {
        oscillator_set_anti_aliasing(&voice->osc, enabled);
    }
}

void voice_set_pitch_bend(Voice *voice, double semitones) {
    if (voice == NULL || !isfinite(semitones)) {
        return;
    }
    voice->pitch_bend_semitones = semitones;
    voice_update_frequency(voice);
}

bool voice_set_adsr(Voice *voice, double attack_sec, double decay_sec,
                    double sustain_level, double release_sec) {
    if (voice == NULL) {
        return false;
    }
    return envelope_set_adsr(&voice->env, attack_sec, decay_sec, sustain_level, release_sec);
}

bool voice_set_bpm(Voice *voice, double bpm) {
    if (voice == NULL) {
        return false;
    }
    return envelope_set_bpm(&voice->env, bpm);
}

bool voice_set_envelope_sync(Voice *voice, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div) {
    if (voice == NULL) {
        return false;
    }
    return envelope_set_tempo_sync(&voice->env, enabled, attack_div, decay_div, release_div);
}

float voice_next_sample(Voice *voice) {
    if (voice == NULL || !voice_is_active(voice)) {
        return 0.0f;
    }

    float env_val = envelope_next_sample(&voice->env);
    if (!envelope_is_active(&voice->env)) {
        voice->midi_note = -1;
        voice->note_held = false;
        return 0.0f;
    }

    float osc_val = oscillator_next_sample(&voice->osc);
    return osc_val * env_val * voice->velocity;
}

size_t voice_process_block(Voice *voice, float *output, size_t num_samples) {
    if (voice == NULL || output == NULL || num_samples == 0) {
        return 0;
    }

    for (size_t i = 0; i < num_samples; ++i) {
        output[i] = voice_next_sample(voice);
    }

    return num_samples;
}
