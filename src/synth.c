#include "synth.h"

#include <math.h>
#include <stddef.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SYNTH_DEFAULT_MASTER_VOLUME 0.5f

static float clamp_sample(float x) {
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x < -1.0f) {
        return -1.0f;
    }
    return x;
}

static Voice *find_voice_for_note(Synth *synth, int midi_note) {
    Voice *free_voice = NULL;
    Voice *oldest_releasing = NULL;
    Voice *oldest_held = NULL;

    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        Voice *v = &synth->voices[i];
        if (voice_is_active(v)) {
            if (v->midi_note == midi_note) {
                return v;
            }
            if (!voice_is_held(v)) {
                if (oldest_releasing == NULL || v->age < oldest_releasing->age) {
                    oldest_releasing = v;
                }
            } else {
                if (oldest_held == NULL || v->age < oldest_held->age) {
                    oldest_held = v;
                }
            }
        } else if (free_voice == NULL) {
            free_voice = v;
        }
    }

    if (free_voice != NULL) {
        return free_voice;
    }
    if (oldest_releasing != NULL) {
        return oldest_releasing;
    }
    return oldest_held;
}

bool synth_init(Synth *synth, double sample_rate) {
    if (synth == NULL || !isfinite(sample_rate) || sample_rate <= 0.0) {
        return false;
    }

    synth->sample_rate = sample_rate;
    synth->waveform = OSC_WAVE_SQUARE;
    synth->anti_aliasing = true;
    synth->duty_cycle = 0.5;
    synth->pitch_bend_semitones = 0.0;
    synth->filter_enabled = false;
    synth->filter_cutoff_hz = 4000.0;
    synth->filter_resonance = 0.25;
    synth->svf_ic1eq = 0.0;
    synth->svf_ic2eq = 0.0;
    synth->attack_sec = 0.01;
    synth->decay_sec = 0.10;
    synth->sustain_level = 0.70;
    synth->release_sec = 0.20;
    synth->bpm = 120.0;
    synth->env_tempo_sync = false;
    synth->env_attack_div = TEMPO_DIV_1_32;
    synth->env_decay_div = TEMPO_DIV_1_8;
    synth->env_release_div = TEMPO_DIV_1_4;
    synth->master_volume = SYNTH_DEFAULT_MASTER_VOLUME;
    synth->sustain_pedal = false;
    synth->note_counter = 0u;

    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (!voice_init(&synth->voices[i], sample_rate)) {
            return false;
        }
    }

    if (!effects_init(&synth->effects, sample_rate)) {
        return false;
    }

    return true;
}

bool synth_note_on(Synth *synth, int midi_note, float velocity) {
    if (synth == NULL || midi_note < 0 || midi_note > 127 || !isfinite(velocity)) {
        return false;
    }

    if (velocity <= 0.0f) {
        synth_note_off(synth, midi_note);
        return true;
    }

    Voice *target = find_voice_for_note(synth, midi_note);
    if (target == NULL) {
        return false;
    }

    synth->note_counter++;
    return voice_note_on(target, midi_note, velocity, synth->note_counter);
}

void synth_note_off(Synth *synth, int midi_note) {
    if (synth == NULL || midi_note < 0 || midi_note > 127) {
        return;
    }

    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        Voice *v = &synth->voices[i];
        if (voice_is_active(v) && voice_is_held(v) && v->midi_note == midi_note) {
            if (synth->sustain_pedal) {
                voice_hold_sustain(v);
            } else {
                voice_note_off(v);
            }
        }
    }
}

void synth_set_sustain_pedal(Synth *synth, bool down) {
    if (synth == NULL) {
        return;
    }
    synth->sustain_pedal = down;
    if (!down) {
        for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
            voice_release_sustain(&synth->voices[i]);
        }
    }
}

void synth_all_notes_off(Synth *synth) {
    if (synth == NULL) {
        return;
    }
    synth->sustain_pedal = false;
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        voice_note_off(&synth->voices[i]);
        voice_release_sustain(&synth->voices[i]);
    }
}

void synth_panic(Synth *synth) {
    if (synth == NULL) {
        return;
    }
    synth->sustain_pedal = false;
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        voice_reset(&synth->voices[i]);
    }
    synth->svf_ic1eq = 0.0;
    synth->svf_ic2eq = 0.0;
    effects_reset(&synth->effects);
}

bool synth_set_waveform(Synth *synth, OscWaveform waveform) {
    if (synth == NULL) {
        return false;
    }
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (!voice_set_waveform(&synth->voices[i], waveform)) {
            return false;
        }
    }
    synth->waveform = waveform;
    return true;
}

bool synth_set_duty_cycle(Synth *synth, double duty_cycle) {
    if (synth == NULL) {
        return false;
    }
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (!voice_set_duty_cycle(&synth->voices[i], duty_cycle)) {
            return false;
        }
    }
    synth->duty_cycle = duty_cycle;
    return true;
}

void synth_set_anti_aliasing(Synth *synth, bool enabled) {
    if (synth == NULL) {
        return;
    }
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        voice_set_anti_aliasing(&synth->voices[i], enabled);
    }
    synth->anti_aliasing = enabled;
}

void synth_set_pitch_bend(Synth *synth, double semitones) {
    if (synth == NULL || !isfinite(semitones)) {
        return;
    }
    synth->pitch_bend_semitones = semitones;
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        voice_set_pitch_bend(&synth->voices[i], semitones);
    }
}

bool synth_set_filter(Synth *synth, bool enabled, double cutoff_hz, double resonance) {
    if (synth == NULL || !isfinite(cutoff_hz) || !isfinite(resonance)) {
        return false;
    }
    if (cutoff_hz < 80.0) cutoff_hz = 80.0;
    if (cutoff_hz > 18000.0) cutoff_hz = 18000.0;
    if (resonance < 0.0) resonance = 0.0;
    if (resonance > 0.95) resonance = 0.95;

    synth->filter_enabled = enabled;
    synth->filter_cutoff_hz = cutoff_hz;
    synth->filter_resonance = resonance;
    return true;
}

bool synth_set_adsr(Synth *synth, double attack_sec, double decay_sec,
                    double sustain_level, double release_sec) {
    if (synth == NULL) {
        return false;
    }
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (!voice_set_adsr(&synth->voices[i], attack_sec, decay_sec,
                            sustain_level, release_sec)) {
            return false;
        }
    }
    synth->attack_sec = attack_sec;
    synth->decay_sec = decay_sec;
    synth->sustain_level = sustain_level;
    synth->release_sec = release_sec;
    return true;
}

bool synth_set_master_volume(Synth *synth, float volume) {
    if (synth == NULL || !isfinite(volume) || volume < 0.0f || volume > 1.0f) {
        return false;
    }
    synth->master_volume = volume;
    return true;
}

bool synth_set_chorus(Synth *synth, bool enabled, double rate_hz, double depth, double mix) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_chorus(&synth->effects, enabled, rate_hz, depth, mix);
}

bool synth_set_delay(Synth *synth, bool enabled, double delay_ms, double feedback, double mix) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_delay(&synth->effects, enabled, delay_ms, feedback, mix);
}

bool synth_set_reverb(Synth *synth, bool enabled, double room_size, double damping, double mix) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_reverb(&synth->effects, enabled, room_size, damping, mix);
}

bool synth_set_bpm(Synth *synth, double bpm) {
    if (synth == NULL || !isfinite(bpm) || bpm <= 0.0) {
        return false;
    }
    double safe = tempo_clamp_bpm(bpm);
    synth->bpm = safe;
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        voice_set_bpm(&synth->voices[i], safe);
    }
    effects_set_bpm(&synth->effects, safe);
    return true;
}

bool synth_set_envelope_sync(Synth *synth, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div) {
    if (synth == NULL) {
        return false;
    }
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (!voice_set_envelope_sync(&synth->voices[i], enabled, attack_div, decay_div, release_div)) {
            return false;
        }
    }
    synth->env_tempo_sync = enabled;
    synth->env_attack_div = attack_div;
    synth->env_decay_div = decay_div;
    synth->env_release_div = release_div;
    return true;
}

bool synth_set_chorus_sync(Synth *synth, bool enabled, TempoDivision div) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_chorus_sync(&synth->effects, enabled, div);
}

bool synth_set_delay_sync(Synth *synth, bool enabled, TempoDivision div) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_delay_sync(&synth->effects, enabled, div);
}

bool synth_set_reverb_sync(Synth *synth, bool enabled, TempoDivision div) {
    if (synth == NULL) {
        return false;
    }
    return effects_set_reverb_sync(&synth->effects, enabled, div);
}

size_t synth_active_voice_count(const Synth *synth) {
    if (synth == NULL) {
        return 0;
    }
    size_t count = 0;
    for (size_t i = 0; i < SYNTH_MAX_VOICES; ++i) {
        if (voice_is_active(&synth->voices[i])) {
            count++;
        }
    }
    return count;
}

size_t synth_process_block(Synth *synth, float *output, size_t num_samples) {
    if (synth == NULL || output == NULL || num_samples == 0) {
        return 0;
    }

    for (size_t s = 0; s < num_samples; ++s) {
        output[s] = 0.0f;
    }

    for (size_t v = 0; v < SYNTH_MAX_VOICES; ++v) {
        Voice *voice = &synth->voices[v];
        if (!voice_is_active(voice)) {
            continue;
        }
        for (size_t s = 0; s < num_samples; ++s) {
            output[s] += voice_next_sample(voice);
        }
    }

    if (synth->filter_enabled) {
        double max_fc = synth->sample_rate * 0.45;
        double fc = (synth->filter_cutoff_hz > max_fc) ? max_fc : synth->filter_cutoff_hz;
        double g = tan(M_PI * fc / synth->sample_rate);
        double k = 2.0 - 2.0 * synth->filter_resonance;
        double a1 = 1.0 / (1.0 + g * (g + k));
        double a2 = g * a1;
        double a3 = g * a2;

        for (size_t s = 0; s < num_samples; ++s) {
            double v0 = (double)output[s];
            double v3 = v0 - synth->svf_ic2eq;
            double v1 = a1 * synth->svf_ic1eq + a2 * v3;
            double v2 = synth->svf_ic2eq + a2 * synth->svf_ic1eq + a3 * v3;
            synth->svf_ic1eq = 2.0 * v1 - synth->svf_ic1eq;
            synth->svf_ic2eq = 2.0 * v2 - synth->svf_ic2eq;
            output[s] = (float)v2;
        }
    }

    effects_process_block(&synth->effects, output, num_samples);

    for (size_t s = 0; s < num_samples; ++s) {
        output[s] = clamp_sample(output[s] * synth->master_volume);
    }

    return num_samples;
}
