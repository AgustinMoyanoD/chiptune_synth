#include "gui.h"
#include "midi.h"
#include "oscilloscope_buffer.h"
#include "plugin_params.h"
#include "preset.h"
#include "synth.h"

#include <clap/clap.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    clap_plugin_t plugin;
    const clap_host_t *host;
    Synth synth;
    OscScopeBuffer scope;
    UiParamQueue ui_to_audio;
    ChiptuneGui *gui;
    double sample_rate;
    bool active;
    int current_preset;
} ChiptuneClapPlugin;

static const char *const s_features[] = {
    CLAP_PLUGIN_FEATURE_INSTRUMENT,
    CLAP_PLUGIN_FEATURE_SYNTHESIZER,
    CLAP_PLUGIN_FEATURE_STEREO,
    NULL
};

static const clap_plugin_descriptor_t s_descriptor = {
    .clap_version = CLAP_VERSION_INIT,
    .id = "com.chiptunesynth.osc",
    .name = "Chiptune Synth",
    .vendor = "Chiptune Synth",
    .url = "",
    .manual_url = "",
    .support_url = "",
    .version = "0.2.0",
    .description = "8-bit style polyphonic chiptune synthesizer",
    .features = s_features
};

/* ---------------- Audio Ports Extension ---------------- */

static uint32_t audio_ports_count(const clap_plugin_t *plugin, bool is_input) {
    (void)plugin;
    return is_input ? 0u : 1u;
}

static bool audio_ports_get(const clap_plugin_t *plugin, uint32_t index, bool is_input,
                            clap_audio_port_info_t *info) {
    (void)plugin;
    if (is_input || index != 0u || info == NULL) {
        return false;
    }

    memset(info, 0, sizeof(*info));
    info->id = 0u;
    snprintf(info->name, sizeof(info->name), "Main Out");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2u;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}

static const clap_plugin_audio_ports_t s_audio_ports = {
    .count = audio_ports_count,
    .get = audio_ports_get
};

/* ---------------- Note Ports Extension ---------------- */

static uint32_t note_ports_count(const clap_plugin_t *plugin, bool is_input) {
    (void)plugin;
    return is_input ? 1u : 0u;
}

static bool note_ports_get(const clap_plugin_t *plugin, uint32_t index, bool is_input,
                           clap_note_port_info_t *info) {
    (void)plugin;
    if (!is_input || index != 0u || info == NULL) {
        return false;
    }

    memset(info, 0, sizeof(*info));
    info->id = 0u;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    snprintf(info->name, sizeof(info->name), "Note In");
    return true;
}

static const clap_plugin_note_ports_t s_note_ports = {
    .count = note_ports_count,
    .get = note_ports_get
};

/* ---------------- Params Extension ---------------- */

static uint32_t params_count(const clap_plugin_t *plugin) {
    (void)plugin;
    return PARAM_COUNT;
}

static bool params_get_info(const clap_plugin_t *plugin, uint32_t param_index,
                            clap_param_info_t *param_info) {
    (void)plugin;
    if (param_info == NULL || param_index >= PARAM_COUNT) {
        return false;
    }

    memset(param_info, 0, sizeof(*param_info));
    param_info->id = param_index;
    param_info->flags = CLAP_PARAM_IS_AUTOMATABLE;

    switch (param_index) {
        case PARAM_ID_WAVEFORM:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Waveform");
            param_info->min_value = 0.0;
            param_info->max_value = 4.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_DUTY_CYCLE:
            snprintf(param_info->name, sizeof(param_info->name), "Duty Cycle");
            param_info->min_value = 0.01;
            param_info->max_value = 0.99;
            param_info->default_value = 0.50;
            break;
        case PARAM_ID_ATTACK:
            snprintf(param_info->name, sizeof(param_info->name), "Attack");
            param_info->min_value = 0.0;
            param_info->max_value = 5.0;
            param_info->default_value = 0.01;
            break;
        case PARAM_ID_DECAY:
            snprintf(param_info->name, sizeof(param_info->name), "Decay");
            param_info->min_value = 0.0;
            param_info->max_value = 5.0;
            param_info->default_value = 0.10;
            break;
        case PARAM_ID_SUSTAIN:
            snprintf(param_info->name, sizeof(param_info->name), "Sustain");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.70;
            break;
        case PARAM_ID_RELEASE:
            snprintf(param_info->name, sizeof(param_info->name), "Release");
            param_info->min_value = 0.0;
            param_info->max_value = 5.0;
            param_info->default_value = 0.20;
            break;
        case PARAM_ID_MASTER_VOL:
            snprintf(param_info->name, sizeof(param_info->name), "Master Volume");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.50;
            break;
        case PARAM_ID_CHORUS_ON:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Enable");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_CHORUS_RATE:
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Rate (Hz)");
            param_info->min_value = 0.1;
            param_info->max_value = 10.0;
            param_info->default_value = 1.2;
            break;
        case PARAM_ID_CHORUS_DEPTH:
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Depth");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.6;
            break;
        case PARAM_ID_CHORUS_MIX:
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Mix");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.35;
            break;
        case PARAM_ID_DELAY_ON:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Delay Enable");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_DELAY_MS:
            snprintf(param_info->name, sizeof(param_info->name), "Delay Time (ms)");
            param_info->min_value = 10.0;
            param_info->max_value = 1000.0;
            param_info->default_value = 250.0;
            break;
        case PARAM_ID_DELAY_FB:
            snprintf(param_info->name, sizeof(param_info->name), "Delay Feedback");
            param_info->min_value = 0.0;
            param_info->max_value = 0.90;
            param_info->default_value = 0.40;
            break;
        case PARAM_ID_DELAY_MIX:
            snprintf(param_info->name, sizeof(param_info->name), "Delay Mix");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.30;
            break;
        case PARAM_ID_REVERB_ON:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Enable");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_REVERB_ROOM:
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Room Size");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.70;
            break;
        case PARAM_ID_REVERB_DAMP:
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Damping");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.40;
            break;
        case PARAM_ID_REVERB_MIX:
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Mix");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.25;
            break;
        case PARAM_ID_ENV_SYNC:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Env Tempo Sync");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_ENV_ATK_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Env Attack Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_32;
            break;
        case PARAM_ID_ENV_DEC_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Env Decay Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_8;
            break;
        case PARAM_ID_ENV_REL_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Env Release Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_4;
            break;
        case PARAM_ID_CHORUS_SYNC:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Tempo Sync");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_CHORUS_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Chorus Sync Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_1;
            break;
        case PARAM_ID_DELAY_SYNC:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Delay Tempo Sync");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_DELAY_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Delay Sync Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_8;
            break;
        case PARAM_ID_REVERB_SYNC:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Tempo Sync");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_REVERB_DIV:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Reverb Sync Div");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(TEMPO_DIV_COUNT - 1);
            param_info->default_value = (double)TEMPO_DIV_1_1;
            break;
        case PARAM_ID_ANTI_ALIAS:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Anti-Aliasing");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 1.0;
            break;
        case PARAM_ID_FILTER_ON:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Filter Enable");
            param_info->min_value = 0.0;
            param_info->max_value = 1.0;
            param_info->default_value = 0.0;
            break;
        case PARAM_ID_FILTER_CUTOFF:
            snprintf(param_info->name, sizeof(param_info->name), "Filter Cutoff (Hz)");
            param_info->min_value = 80.0;
            param_info->max_value = 18000.0;
            param_info->default_value = 4000.0;
            break;
        case PARAM_ID_FILTER_RES:
            snprintf(param_info->name, sizeof(param_info->name), "Filter Resonance");
            param_info->min_value = 0.0;
            param_info->max_value = 0.95;
            param_info->default_value = 0.25;
            break;
        case PARAM_ID_PRESET:
            param_info->flags |= CLAP_PARAM_IS_STEPPED;
            snprintf(param_info->name, sizeof(param_info->name), "Factory Preset");
            param_info->min_value = 0.0;
            param_info->max_value = (double)(preset_factory_count() - 1);
            param_info->default_value = 0.0;
            break;
        default:
            return false;
    }

    return true;
}

static bool params_get_value(const clap_plugin_t *plugin, clap_id param_id, double *out_value) {
    const ChiptuneClapPlugin *plug = (const ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL || out_value == NULL) {
        return false;
    }

    switch (param_id) {
        case PARAM_ID_WAVEFORM:
            *out_value = (double)plug->synth.waveform;
            return true;
        case PARAM_ID_DUTY_CYCLE:
            *out_value = plug->synth.duty_cycle;
            return true;
        case PARAM_ID_ATTACK:
            *out_value = plug->synth.attack_sec;
            return true;
        case PARAM_ID_DECAY:
            *out_value = plug->synth.decay_sec;
            return true;
        case PARAM_ID_SUSTAIN:
            *out_value = plug->synth.sustain_level;
            return true;
        case PARAM_ID_RELEASE:
            *out_value = plug->synth.release_sec;
            return true;
        case PARAM_ID_MASTER_VOL:
            *out_value = (double)plug->synth.master_volume;
            return true;
        case PARAM_ID_CHORUS_ON:
            *out_value = plug->synth.effects.chorus.enabled ? 1.0 : 0.0;
            return true;
        case PARAM_ID_CHORUS_RATE:
            *out_value = plug->synth.effects.chorus.rate_hz;
            return true;
        case PARAM_ID_CHORUS_DEPTH:
            *out_value = plug->synth.effects.chorus.depth;
            return true;
        case PARAM_ID_CHORUS_MIX:
            *out_value = plug->synth.effects.chorus.mix;
            return true;
        case PARAM_ID_DELAY_ON:
            *out_value = plug->synth.effects.delay.enabled ? 1.0 : 0.0;
            return true;
        case PARAM_ID_DELAY_MS:
            *out_value = plug->synth.effects.delay.delay_ms;
            return true;
        case PARAM_ID_DELAY_FB:
            *out_value = plug->synth.effects.delay.feedback;
            return true;
        case PARAM_ID_DELAY_MIX:
            *out_value = plug->synth.effects.delay.mix;
            return true;
        case PARAM_ID_REVERB_ON:
            *out_value = plug->synth.effects.reverb.enabled ? 1.0 : 0.0;
            return true;
        case PARAM_ID_REVERB_ROOM:
            *out_value = plug->synth.effects.reverb.room_size;
            return true;
        case PARAM_ID_REVERB_DAMP:
            *out_value = plug->synth.effects.reverb.damping;
            return true;
        case PARAM_ID_REVERB_MIX:
            *out_value = plug->synth.effects.reverb.mix;
            return true;
        case PARAM_ID_ENV_SYNC:
            *out_value = plug->synth.env_tempo_sync ? 1.0 : 0.0;
            return true;
        case PARAM_ID_ENV_ATK_DIV:
            *out_value = (double)plug->synth.env_attack_div;
            return true;
        case PARAM_ID_ENV_DEC_DIV:
            *out_value = (double)plug->synth.env_decay_div;
            return true;
        case PARAM_ID_ENV_REL_DIV:
            *out_value = (double)plug->synth.env_release_div;
            return true;
        case PARAM_ID_CHORUS_SYNC:
            *out_value = plug->synth.effects.chorus.tempo_sync ? 1.0 : 0.0;
            return true;
        case PARAM_ID_CHORUS_DIV:
            *out_value = (double)plug->synth.effects.chorus.sync_div;
            return true;
        case PARAM_ID_DELAY_SYNC:
            *out_value = plug->synth.effects.delay.tempo_sync ? 1.0 : 0.0;
            return true;
        case PARAM_ID_DELAY_DIV:
            *out_value = (double)plug->synth.effects.delay.sync_div;
            return true;
        case PARAM_ID_REVERB_SYNC:
            *out_value = plug->synth.effects.reverb.tempo_sync ? 1.0 : 0.0;
            return true;
        case PARAM_ID_REVERB_DIV:
            *out_value = (double)plug->synth.effects.reverb.sync_div;
            return true;
        case PARAM_ID_ANTI_ALIAS:
            *out_value = plug->synth.anti_aliasing ? 1.0 : 0.0;
            return true;
        case PARAM_ID_FILTER_ON:
            *out_value = plug->synth.filter_enabled ? 1.0 : 0.0;
            return true;
        case PARAM_ID_FILTER_CUTOFF:
            *out_value = plug->synth.filter_cutoff_hz;
            return true;
        case PARAM_ID_FILTER_RES:
            *out_value = plug->synth.filter_resonance;
            return true;
        case PARAM_ID_PRESET:
            *out_value = (double)plug->current_preset;
            return true;
        default:
            return false;
    }
}

static bool params_value_to_text(const clap_plugin_t *plugin, clap_id param_id, double value,
                                 char *out_buffer, uint32_t out_buffer_capacity) {
    (void)plugin;
    if (out_buffer == NULL || out_buffer_capacity == 0u) {
        return false;
    }

    if (param_id == PARAM_ID_WAVEFORM) {
        int idx = (int)llround(value);
        if (idx < OSC_WAVE_SQUARE || idx > OSC_WAVE_NOISE) {
            return false;
        }
        snprintf(out_buffer, out_buffer_capacity, "%s", oscillator_waveform_name((OscWaveform)idx));
        return true;
    }

    if (param_id == PARAM_ID_ENV_ATK_DIV || param_id == PARAM_ID_ENV_DEC_DIV ||
        param_id == PARAM_ID_ENV_REL_DIV || param_id == PARAM_ID_CHORUS_DIV ||
        param_id == PARAM_ID_DELAY_DIV || param_id == PARAM_ID_REVERB_DIV) {
        int idx = (int)llround(value);
        if (idx < 0 || idx >= TEMPO_DIV_COUNT) {
            return false;
        }
        snprintf(out_buffer, out_buffer_capacity, "%s", tempo_div_name((TempoDivision)idx));
        return true;
    }

    if (param_id == PARAM_ID_PRESET) {
        int idx = (int)llround(value);
        if (idx < 0 || idx >= preset_factory_count()) {
            return false;
        }
        snprintf(out_buffer, out_buffer_capacity, "%s", preset_factory_name(idx));
        return true;
    }

    snprintf(out_buffer, out_buffer_capacity, "%.2f", value);
    return true;
}

static bool params_text_to_value(const clap_plugin_t *plugin, clap_id param_id,
                                 const char *param_value_text, double *out_value) {
    (void)plugin;
    (void)param_id;
    if (param_value_text == NULL || out_value == NULL) {
        return false;
    }
    char *endptr = NULL;
    double v = strtod(param_value_text, &endptr);
    if (endptr == param_value_text) {
        return false;
    }
    *out_value = v;
    return true;
}

static void apply_param_value(ChiptuneClapPlugin *plug, clap_id param_id, double value) {
    Synth *s = &plug->synth;
    switch (param_id) {
        case PARAM_ID_WAVEFORM: {
            int w = (int)llround(value);
            if (w >= OSC_WAVE_SQUARE && w <= OSC_WAVE_NOISE) {
                synth_set_waveform(s, (OscWaveform)w);
            }
            break;
        }
        case PARAM_ID_DUTY_CYCLE:
            synth_set_duty_cycle(s, value);
            break;
        case PARAM_ID_ATTACK:
            synth_set_adsr(s, value, s->decay_sec, s->sustain_level, s->release_sec);
            break;
        case PARAM_ID_DECAY:
            synth_set_adsr(s, s->attack_sec, value, s->sustain_level, s->release_sec);
            break;
        case PARAM_ID_SUSTAIN:
            synth_set_adsr(s, s->attack_sec, s->decay_sec, value, s->release_sec);
            break;
        case PARAM_ID_RELEASE:
            synth_set_adsr(s, s->attack_sec, s->decay_sec, s->sustain_level, value);
            break;
        case PARAM_ID_MASTER_VOL:
            synth_set_master_volume(s, (float)value);
            break;
        case PARAM_ID_CHORUS_ON:
            synth_set_chorus(s, value >= 0.5, s->effects.chorus.rate_hz,
                             s->effects.chorus.depth, s->effects.chorus.mix);
            break;
        case PARAM_ID_CHORUS_RATE:
            synth_set_chorus(s, s->effects.chorus.enabled, value,
                             s->effects.chorus.depth, s->effects.chorus.mix);
            break;
        case PARAM_ID_CHORUS_DEPTH:
            synth_set_chorus(s, s->effects.chorus.enabled, s->effects.chorus.rate_hz,
                             value, s->effects.chorus.mix);
            break;
        case PARAM_ID_CHORUS_MIX:
            synth_set_chorus(s, s->effects.chorus.enabled, s->effects.chorus.rate_hz,
                             s->effects.chorus.depth, value);
            break;
        case PARAM_ID_DELAY_ON:
            synth_set_delay(s, value >= 0.5, s->effects.delay.delay_ms,
                            s->effects.delay.feedback, s->effects.delay.mix);
            break;
        case PARAM_ID_DELAY_MS:
            synth_set_delay(s, s->effects.delay.enabled, value,
                            s->effects.delay.feedback, s->effects.delay.mix);
            break;
        case PARAM_ID_DELAY_FB:
            synth_set_delay(s, s->effects.delay.enabled, s->effects.delay.delay_ms,
                            value, s->effects.delay.mix);
            break;
        case PARAM_ID_DELAY_MIX:
            synth_set_delay(s, s->effects.delay.enabled, s->effects.delay.delay_ms,
                            s->effects.delay.feedback, value);
            break;
        case PARAM_ID_REVERB_ON:
            synth_set_reverb(s, value >= 0.5, s->effects.reverb.room_size,
                             s->effects.reverb.damping, s->effects.reverb.mix);
            break;
        case PARAM_ID_REVERB_ROOM:
            synth_set_reverb(s, s->effects.reverb.enabled, value,
                             s->effects.reverb.damping, s->effects.reverb.mix);
            break;
        case PARAM_ID_REVERB_DAMP:
            synth_set_reverb(s, s->effects.reverb.enabled, s->effects.reverb.room_size,
                             value, s->effects.reverb.mix);
            break;
        case PARAM_ID_REVERB_MIX:
            synth_set_reverb(s, s->effects.reverb.enabled, s->effects.reverb.room_size,
                             s->effects.reverb.damping, value);
            break;
        case PARAM_ID_ENV_SYNC:
            synth_set_envelope_sync(s, value >= 0.5, s->env_attack_div,
                                    s->env_decay_div, s->env_release_div);
            break;
        case PARAM_ID_ENV_ATK_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_envelope_sync(s, s->env_tempo_sync, (TempoDivision)d,
                                        s->env_decay_div, s->env_release_div);
            }
            break;
        }
        case PARAM_ID_ENV_DEC_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_envelope_sync(s, s->env_tempo_sync, s->env_attack_div,
                                        (TempoDivision)d, s->env_release_div);
            }
            break;
        }
        case PARAM_ID_ENV_REL_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_envelope_sync(s, s->env_tempo_sync, s->env_attack_div,
                                        s->env_decay_div, (TempoDivision)d);
            }
            break;
        }
        case PARAM_ID_CHORUS_SYNC:
            synth_set_chorus_sync(s, value >= 0.5, s->effects.chorus.sync_div);
            break;
        case PARAM_ID_CHORUS_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_chorus_sync(s, s->effects.chorus.tempo_sync, (TempoDivision)d);
            }
            break;
        }
        case PARAM_ID_DELAY_SYNC:
            synth_set_delay_sync(s, value >= 0.5, s->effects.delay.sync_div);
            break;
        case PARAM_ID_DELAY_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_delay_sync(s, s->effects.delay.tempo_sync, (TempoDivision)d);
            }
            break;
        }
        case PARAM_ID_REVERB_SYNC:
            synth_set_reverb_sync(s, value >= 0.5, s->effects.reverb.sync_div);
            break;
        case PARAM_ID_REVERB_DIV: {
            int d = (int)llround(value);
            if (d >= 0 && d < TEMPO_DIV_COUNT) {
                synth_set_reverb_sync(s, s->effects.reverb.tempo_sync, (TempoDivision)d);
            }
            break;
        }
        case PARAM_ID_ANTI_ALIAS:
            synth_set_anti_aliasing(s, value >= 0.5);
            break;
        case PARAM_ID_FILTER_ON:
            synth_set_filter(s, value >= 0.5, s->filter_cutoff_hz, s->filter_resonance);
            break;
        case PARAM_ID_FILTER_CUTOFF:
            synth_set_filter(s, s->filter_enabled, value, s->filter_resonance);
            break;
        case PARAM_ID_FILTER_RES:
            synth_set_filter(s, s->filter_enabled, s->filter_cutoff_hz, value);
            break;
        case PARAM_ID_PRESET: {
            int idx = (int)llround(value);
            if (idx >= 0 && idx < preset_factory_count()) {
                plug->current_preset = idx;
                preset_load_factory(s, idx);
            }
            break;
        }
        default:
            break;
    }
}

static void drain_ui_params(ChiptuneClapPlugin *plug, const clap_output_events_t *out) {
    UiParamChange ch;
    while (ui_param_queue_pop(&plug->ui_to_audio, &ch)) {
        apply_param_value(plug, ch.param_id, ch.value);
        if (out != NULL && out->try_push != NULL) {
            clap_event_param_value_t ev;
            memset(&ev, 0, sizeof(ev));
            ev.header.size = sizeof(ev);
            ev.header.time = 0u;
            ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
            ev.header.type = CLAP_EVENT_PARAM_VALUE;
            ev.param_id = ch.param_id;
            ev.note_id = -1;
            ev.port_index = -1;
            ev.channel = -1;
            ev.key = -1;
            ev.value = ch.value;
            out->try_push(out, &ev.header);
        }
    }
}

static void params_flush(const clap_plugin_t *plugin, const clap_input_events_t *in,
                         const clap_output_events_t *out) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL) {
        return;
    }

    drain_ui_params(plug, out);

    if (in == NULL) {
        return;
    }

    uint32_t count = in->size(in);
    for (uint32_t i = 0; i < count; ++i) {
        const clap_event_header_t *ev = in->get(in, i);
        if (ev != NULL && ev->space_id == CLAP_CORE_EVENT_SPACE_ID &&
            ev->type == CLAP_EVENT_PARAM_VALUE) {
            const clap_event_param_value_t *pv = (const clap_event_param_value_t *)ev;
            apply_param_value(plug, pv->param_id, pv->value);
        }
    }
}

static const clap_plugin_params_t s_params = {
    .count = params_count,
    .get_info = params_get_info,
    .get_value = params_get_value,
    .value_to_text = params_value_to_text,
    .text_to_value = params_text_to_value,
    .flush = params_flush
};

/* ---------------- State Extension (.chp data-driven) ---------------- */

static bool state_save(const clap_plugin_t *plugin, const clap_ostream_t *stream) {
    const ChiptuneClapPlugin *plug = (const ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL || stream == NULL || stream->write == NULL) {
        return false;
    }

    char buf[2048];
    size_t total = preset_serialize(&plug->synth, buf, sizeof(buf));
    if (total == 0u) {
        return false;
    }

    size_t written = 0u;
    while (written < total) {
        int64_t n = stream->write(stream, buf + written, (uint64_t)(total - written));
        if (n <= 0) {
            return false;
        }
        written += (size_t)n;
    }
    return true;
}

static bool state_load(const clap_plugin_t *plugin, const clap_istream_t *stream) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL || stream == NULL || stream->read == NULL) {
        return false;
    }

    char buf[4096];
    size_t total = 0u;
    while (total + 1u < sizeof(buf)) {
        int64_t n = stream->read(stream, buf + total, (uint64_t)(sizeof(buf) - 1u - total));
        if (n < 0) {
            return false;
        }
        if (n == 0) {
            break;
        }
        total += (size_t)n;
    }
    buf[total] = '\0';

    if (total == 0u) {
        return false;
    }
    return preset_deserialize(&plug->synth, buf, total);
}

static const clap_plugin_state_t s_state = {
    .save = state_save,
    .load = state_load
};

/* ---------------- Core Plugin Callbacks ---------------- */

static bool plugin_init(const clap_plugin_t *plugin) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    osc_buffer_init(&plug->scope);
    ui_param_queue_init(&plug->ui_to_audio);
    return synth_init(&plug->synth, plug->sample_rate);
}

static void plugin_destroy(const clap_plugin_t *plugin) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug != NULL) {
        if (plug->gui != NULL) {
            chiptune_gui_extension()->destroy(plugin);
        }
        free(plug);
    }
}

static bool plugin_activate(const clap_plugin_t *plugin, double sample_rate,
                            uint32_t min_frames_count, uint32_t max_frames_count) {
    (void)min_frames_count;
    (void)max_frames_count;
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL || !isfinite(sample_rate) || sample_rate <= 0.0) {
        return false;
    }

    /* Preserve current patch settings across sample rate changes. */
    OscWaveform wave = plug->synth.waveform;
    bool aa = plug->synth.anti_aliasing;
    double duty = plug->synth.duty_cycle;
    bool flt_on = plug->synth.filter_enabled;
    double flt_cut = plug->synth.filter_cutoff_hz;
    double flt_res = plug->synth.filter_resonance;
    double a = plug->synth.attack_sec;
    double d = plug->synth.decay_sec;
    double s = plug->synth.sustain_level;
    double r = plug->synth.release_sec;
    float vol = plug->synth.master_volume;
    double bpm = plug->synth.bpm;
    bool env_sync = plug->synth.env_tempo_sync;
    TempoDivision env_ad = plug->synth.env_attack_div;
    TempoDivision env_dd = plug->synth.env_decay_div;
    TempoDivision env_rd = plug->synth.env_release_div;
    ChorusEffect ch = plug->synth.effects.chorus;
    DelayEffect dl = plug->synth.effects.delay;
    ReverbEffect rv = plug->synth.effects.reverb;

    plug->sample_rate = sample_rate;
    if (!synth_init(&plug->synth, sample_rate)) {
        return false;
    }
    synth_set_waveform(&plug->synth, wave);
    synth_set_anti_aliasing(&plug->synth, aa);
    synth_set_duty_cycle(&plug->synth, duty);
    synth_set_filter(&plug->synth, flt_on, flt_cut, flt_res);
    synth_set_adsr(&plug->synth, a, d, s, r);
    synth_set_master_volume(&plug->synth, vol);
    synth_set_bpm(&plug->synth, bpm);
    synth_set_envelope_sync(&plug->synth, env_sync, env_ad, env_dd, env_rd);
    synth_set_chorus(&plug->synth, ch.enabled, ch.rate_hz, ch.depth, ch.mix);
    synth_set_chorus_sync(&plug->synth, ch.tempo_sync, ch.sync_div);
    synth_set_delay(&plug->synth, dl.enabled, dl.delay_ms, dl.feedback, dl.mix);
    synth_set_delay_sync(&plug->synth, dl.tempo_sync, dl.sync_div);
    synth_set_reverb(&plug->synth, rv.enabled, rv.room_size, rv.damping, rv.mix);
    synth_set_reverb_sync(&plug->synth, rv.tempo_sync, rv.sync_div);
    plug->active = true;
    return true;
}

static void plugin_deactivate(const clap_plugin_t *plugin) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug != NULL) {
        synth_panic(&plug->synth);
        plug->active = false;
    }
}

static bool plugin_start_processing(const clap_plugin_t *plugin) {
    (void)plugin;
    return true;
}

static void plugin_stop_processing(const clap_plugin_t *plugin) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug != NULL) {
        synth_panic(&plug->synth);
    }
}

static void plugin_reset(const clap_plugin_t *plugin) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug != NULL) {
        synth_panic(&plug->synth);
    }
}

static void handle_event(ChiptuneClapPlugin *plug, const clap_event_header_t *ev) {
    if (ev->space_id != CLAP_CORE_EVENT_SPACE_ID) {
        return;
    }
    if (ev->type == CLAP_EVENT_PARAM_VALUE) {
        const clap_event_param_value_t *pv = (const clap_event_param_value_t *)ev;
        apply_param_value(plug, pv->param_id, pv->value);
    } else if (ev->type == CLAP_EVENT_TRANSPORT) {
        const clap_event_transport_t *tr = (const clap_event_transport_t *)ev;
        if ((tr->flags & CLAP_TRANSPORT_HAS_TEMPO) != 0u) {
            synth_set_bpm(&plug->synth, tr->tempo);
        }
    } else {
        midi_handle_clap_event(&plug->synth, ev);
    }
}

static clap_process_status plugin_process(const clap_plugin_t *plugin, const clap_process_t *process) {
    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)plugin->plugin_data;
    if (plug == NULL || process == NULL || process->audio_outputs_count == 0u) {
        return CLAP_PROCESS_ERROR;
    }

    const clap_audio_buffer_t *out = &process->audio_outputs[0];
    if (out->channel_count == 0u || out->data32 == NULL || out->data32[0] == NULL) {
        return CLAP_PROCESS_ERROR;
    }

    const uint32_t total_frames = process->frames_count;
    float *out_l = out->data32[0];
    float *out_r = (out->channel_count > 1u) ? out->data32[1] : NULL;

    if (process->transport != NULL && (process->transport->flags & CLAP_TRANSPORT_HAS_TEMPO) != 0u) {
        synth_set_bpm(&plug->synth, process->transport->tempo);
    }

    drain_ui_params(plug, process->out_events);

    const clap_input_events_t *in_events = process->in_events;
    const uint32_t event_count = (in_events != NULL) ? in_events->size(in_events) : 0u;
    uint32_t event_idx = 0u;
    uint32_t frame_pos = 0u;

    while (frame_pos < total_frames) {
        while (event_idx < event_count) {
            const clap_event_header_t *ev = in_events->get(in_events, event_idx);
            if (ev == NULL) {
                event_idx++;
                continue;
            }
            if (ev->time > frame_pos) {
                break;
            }
            handle_event(plug, ev);
            event_idx++;
        }

        uint32_t next_stop = total_frames;
        if (event_idx < event_count) {
            const clap_event_header_t *next_ev = in_events->get(in_events, event_idx);
            if (next_ev != NULL && next_ev->time < next_stop) {
                next_stop = next_ev->time;
            }
        }

        uint32_t chunk = next_stop - frame_pos;
        if (chunk > 0u) {
            synth_process_block(&plug->synth, out_l + frame_pos, (size_t)chunk);
            osc_buffer_push(&plug->scope, out_l + frame_pos, (size_t)chunk);
            if (out_r != NULL && out_r != out_l) {
                memcpy(out_r + frame_pos, out_l + frame_pos, (size_t)chunk * sizeof(float));
            }
            frame_pos += chunk;
        }
    }

    /* Drain any events timestamped at or past total_frames. */
    while (event_idx < event_count) {
        const clap_event_header_t *ev = in_events->get(in_events, event_idx++);
        if (ev != NULL) {
            handle_event(plug, ev);
        }
    }

    bool fx_active = plug->synth.effects.chorus.enabled ||
                     plug->synth.effects.delay.enabled ||
                     plug->synth.effects.reverb.enabled;
    return (synth_active_voice_count(&plug->synth) > 0u || fx_active)
               ? CLAP_PROCESS_CONTINUE
               : CLAP_PROCESS_SLEEP;
}

static const void *plugin_get_extension(const clap_plugin_t *plugin, const char *id) {
    (void)plugin;
    if (id == NULL) {
        return NULL;
    }
    if (strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) {
        return &s_audio_ports;
    }
    if (strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) {
        return &s_note_ports;
    }
    if (strcmp(id, CLAP_EXT_PARAMS) == 0) {
        return &s_params;
    }
    if (strcmp(id, CLAP_EXT_STATE) == 0) {
        return &s_state;
    }
    if (strcmp(id, CLAP_EXT_GUI) == 0) {
        return chiptune_gui_extension();
    }
    return NULL;
}

static void plugin_on_main_thread(const clap_plugin_t *plugin) {
    (void)plugin;
}

/* ---------------- Factory & Entry ---------------- */

static uint32_t factory_get_plugin_count(const clap_plugin_factory_t *factory) {
    (void)factory;
    return 1u;
}

static const clap_plugin_descriptor_t *factory_get_plugin_descriptor(
    const clap_plugin_factory_t *factory, uint32_t index) {
    (void)factory;
    return (index == 0u) ? &s_descriptor : NULL;
}

static const clap_plugin_t *factory_create_plugin(const clap_plugin_factory_t *factory,
                                                  const clap_host_t *host,
                                                  const char *plugin_id) {
    (void)factory;
    if (host == NULL || plugin_id == NULL || !clap_version_is_compatible(host->clap_version)) {
        return NULL;
    }
    if (strcmp(plugin_id, s_descriptor.id) != 0) {
        return NULL;
    }

    ChiptuneClapPlugin *plug = (ChiptuneClapPlugin *)calloc(1u, sizeof(*plug));
    if (plug == NULL) {
        return NULL;
    }

    plug->host = host;
    plug->sample_rate = 44100.0;
    plug->plugin.desc = &s_descriptor;
    plug->plugin.plugin_data = plug;
    plug->plugin.init = plugin_init;
    plug->plugin.destroy = plugin_destroy;
    plug->plugin.activate = plugin_activate;
    plug->plugin.deactivate = plugin_deactivate;
    plug->plugin.start_processing = plugin_start_processing;
    plug->plugin.stop_processing = plugin_stop_processing;
    plug->plugin.reset = plugin_reset;
    plug->plugin.process = plugin_process;
    plug->plugin.get_extension = plugin_get_extension;
    plug->plugin.on_main_thread = plugin_on_main_thread;

    return &plug->plugin;
}

static const clap_plugin_factory_t s_factory = {
    .get_plugin_count = factory_get_plugin_count,
    .get_plugin_descriptor = factory_get_plugin_descriptor,
    .create_plugin = factory_create_plugin
};

static bool entry_init(const char *plugin_path) {
    (void)plugin_path;
    return true;
}

static void entry_deinit(void) {
}

static const void *entry_get_factory(const char *factory_id) {
    if (factory_id != NULL && strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0) {
        return &s_factory;
    }
    return NULL;
}

CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    .clap_version = CLAP_VERSION_INIT,
    .init = entry_init,
    .deinit = entry_deinit,
    .get_factory = entry_get_factory
};
