#include "preset.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#endif

typedef struct {
    const char *name;
    const char *filename;
    const char *chp_text;
} FactoryPreset;

static const FactoryPreset k_factory_presets[] = {
    {
        "8BIT PULSE LEAD",
        "presets/8bit_pulse_lead.chp",
        "# Chiptune Synth Preset\n"
        "waveform=pulse\n"
        "bit_depth=8\n"
        "anti_aliasing=1\n"
        "duty_cycle=0.25\n"
        "master_volume=0.55\n"
        "filter_enabled=0\n"
        "filter_cutoff=8000.0\n"
        "filter_resonance=0.20\n"
        "attack=0.005\n"
        "decay=0.12\n"
        "sustain=0.70\n"
        "release=0.10\n"
        "chorus_enabled=0\n"
        "delay_enabled=1\n"
        "delay_ms=250.0\n"
        "delay_feedback=0.35\n"
        "delay_mix=0.22\n"
        "reverb_enabled=0\n"
    },
    {
        "8BIT TRIANGLE BASS",
        "presets/8bit_triangle_bass.chp",
        "# Chiptune Synth Preset\n"
        "waveform=triangle\n"
        "bit_depth=8\n"
        "anti_aliasing=1\n"
        "duty_cycle=0.50\n"
        "master_volume=0.65\n"
        "filter_enabled=1\n"
        "filter_cutoff=1800.0\n"
        "filter_resonance=0.30\n"
        "attack=0.005\n"
        "decay=0.18\n"
        "sustain=0.55\n"
        "release=0.08\n"
        "chorus_enabled=0\n"
        "delay_enabled=0\n"
        "reverb_enabled=0\n"
    },
    {
        "CHIPTUNE BRASS",
        "presets/chiptune_brass.chp",
        "# Chiptune Synth Preset\n"
        "waveform=saw\n"
        "bit_depth=16\n"
        "anti_aliasing=1\n"
        "duty_cycle=0.50\n"
        "master_volume=0.50\n"
        "filter_enabled=1\n"
        "filter_cutoff=2600.0\n"
        "filter_resonance=0.38\n"
        "attack=0.05\n"
        "decay=0.22\n"
        "sustain=0.68\n"
        "release=0.18\n"
        "chorus_enabled=1\n"
        "chorus_rate=1.8\n"
        "chorus_depth=0.35\n"
        "chorus_mix=0.25\n"
        "delay_enabled=0\n"
        "reverb_enabled=1\n"
        "reverb_room=0.55\n"
        "reverb_damping=0.45\n"
        "reverb_mix=0.20\n"
    },
    {
        "RETRO STRINGS",
        "presets/retro_strings.chp",
        "# Chiptune Synth Preset\n"
        "waveform=pulse\n"
        "bit_depth=16\n"
        "anti_aliasing=1\n"
        "duty_cycle=0.35\n"
        "master_volume=0.45\n"
        "filter_enabled=1\n"
        "filter_cutoff=3400.0\n"
        "filter_resonance=0.20\n"
        "attack=0.32\n"
        "decay=0.30\n"
        "sustain=0.80\n"
        "release=0.55\n"
        "chorus_enabled=1\n"
        "chorus_rate=1.1\n"
        "chorus_depth=0.70\n"
        "chorus_mix=0.45\n"
        "delay_enabled=0\n"
        "reverb_enabled=1\n"
        "reverb_room=0.75\n"
        "reverb_damping=0.40\n"
        "reverb_mix=0.32\n"
    },
    {
        "8BIT NOISE PERC",
        "presets/8bit_noise_perc.chp",
        "# Chiptune Synth Preset\n"
        "waveform=noise\n"
        "bit_depth=8\n"
        "anti_aliasing=0\n"
        "duty_cycle=0.50\n"
        "master_volume=0.60\n"
        "filter_enabled=1\n"
        "filter_cutoff=5200.0\n"
        "filter_resonance=0.45\n"
        "attack=0.002\n"
        "decay=0.14\n"
        "sustain=0.00\n"
        "release=0.08\n"
        "chorus_enabled=0\n"
        "delay_enabled=0\n"
        "reverb_enabled=1\n"
        "reverb_room=0.40\n"
        "reverb_damping=0.50\n"
        "reverb_mix=0.18\n"
    }
};

static OscWaveform parse_waveform(const char *val) {
    if (strcmp(val, "square") == 0) return OSC_WAVE_SQUARE;
    if (strcmp(val, "pulse") == 0) return OSC_WAVE_PULSE;
    if (strcmp(val, "triangle") == 0) return OSC_WAVE_TRIANGLE;
    if (strcmp(val, "saw") == 0) return OSC_WAVE_SAW;
    if (strcmp(val, "noise") == 0) return OSC_WAVE_NOISE;
    return (OscWaveform)atoi(val);
}

size_t preset_serialize(const Synth *synth, char *out_buf, size_t buf_size) {
    if (synth == NULL || out_buf == NULL || buf_size == 0u) {
        return 0u;
    }

    int written = snprintf(
        out_buf, buf_size,
        "# Chiptune Synth Preset (.chp)\n"
        "waveform=%s\n"
        "anti_aliasing=%d\n"
        "duty_cycle=%.6f\n"
        "master_volume=%.6f\n"
        "filter_enabled=%d\n"
        "filter_cutoff=%.4f\n"
        "filter_resonance=%.6f\n"
        "attack=%.6f\n"
        "decay=%.6f\n"
        "sustain=%.6f\n"
        "release=%.6f\n"
        "env_sync=%d\n"
        "env_atk_div=%d\n"
        "env_dec_div=%d\n"
        "env_rel_div=%d\n"
        "chorus_enabled=%d\n"
        "chorus_rate=%.6f\n"
        "chorus_depth=%.6f\n"
        "chorus_mix=%.6f\n"
        "chorus_sync=%d\n"
        "chorus_div=%d\n"
        "delay_enabled=%d\n"
        "delay_ms=%.4f\n"
        "delay_feedback=%.6f\n"
        "delay_mix=%.6f\n"
        "delay_sync=%d\n"
        "delay_div=%d\n"
        "reverb_enabled=%d\n"
        "reverb_room=%.6f\n"
        "reverb_damping=%.6f\n"
        "reverb_mix=%.6f\n"
        "reverb_sync=%d\n"
        "reverb_div=%d\n",
        oscillator_waveform_name(synth->waveform),
        synth->anti_aliasing ? 1 : 0,
        synth->duty_cycle,
        (double)synth->master_volume,
        synth->filter_enabled ? 1 : 0,
        synth->filter_cutoff_hz,
        synth->filter_resonance,
        synth->attack_sec,
        synth->decay_sec,
        synth->sustain_level,
        synth->release_sec,
        synth->env_tempo_sync ? 1 : 0,
        (int)synth->env_attack_div,
        (int)synth->env_decay_div,
        (int)synth->env_release_div,
        synth->effects.chorus.enabled ? 1 : 0,
        synth->effects.chorus.rate_hz,
        synth->effects.chorus.depth,
        synth->effects.chorus.mix,
        synth->effects.chorus.tempo_sync ? 1 : 0,
        (int)synth->effects.chorus.sync_div,
        synth->effects.delay.enabled ? 1 : 0,
        synth->effects.delay.delay_ms,
        synth->effects.delay.feedback,
        synth->effects.delay.mix,
        synth->effects.delay.tempo_sync ? 1 : 0,
        (int)synth->effects.delay.sync_div,
        synth->effects.reverb.enabled ? 1 : 0,
        synth->effects.reverb.room_size,
        synth->effects.reverb.damping,
        synth->effects.reverb.mix,
        synth->effects.reverb.tempo_sync ? 1 : 0,
        (int)synth->effects.reverb.sync_div
    );

    if (written < 0 || (size_t)written >= buf_size) {
        return 0u;
    }
    return (size_t)written;
}

static char *trim_span(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

bool preset_deserialize(Synth *synth, const char *text, size_t len) {
    if (synth == NULL || text == NULL || len == 0u) {
        return false;
    }

    char *copy = (char *)malloc(len + 1u);
    if (copy == NULL) {
        return false;
    }
    memcpy(copy, text, len);
    copy[len] = '\0';

    char *cursor = copy;
    while (*cursor != '\0') {
        char *nl = strchr(cursor, '\n');
        if (nl != NULL) {
            *nl = '\0';
        }

        char *line = trim_span(cursor);
        if (line[0] != '\0' && line[0] != '#') {
            char *eq = strchr(line, '=');
            if (eq != NULL) {
                *eq = '\0';
                char *key = trim_span(line);
                char *val = trim_span(eq + 1);
                double dval = strtod(val, NULL);
                int ival = atoi(val);

                if (strcmp(key, "waveform") == 0) {
                    synth_set_waveform(synth, parse_waveform(val));
                } else if (strcmp(key, "anti_aliasing") == 0) {
                    synth_set_anti_aliasing(synth, ival != 0);
                } else if (strcmp(key, "duty_cycle") == 0) {
                    synth_set_duty_cycle(synth, dval);
                } else if (strcmp(key, "master_volume") == 0) {
                    synth_set_master_volume(synth, (float)dval);
                } else if (strcmp(key, "filter_enabled") == 0) {
                    synth_set_filter(synth, ival != 0, synth->filter_cutoff_hz, synth->filter_resonance);
                } else if (strcmp(key, "filter_cutoff") == 0) {
                    synth_set_filter(synth, synth->filter_enabled, dval, synth->filter_resonance);
                } else if (strcmp(key, "filter_resonance") == 0) {
                    synth_set_filter(synth, synth->filter_enabled, synth->filter_cutoff_hz, dval);
                } else if (strcmp(key, "attack") == 0) {
                    synth_set_adsr(synth, dval, synth->decay_sec, synth->sustain_level, synth->release_sec);
                } else if (strcmp(key, "decay") == 0) {
                    synth_set_adsr(synth, synth->attack_sec, dval, synth->sustain_level, synth->release_sec);
                } else if (strcmp(key, "sustain") == 0) {
                    synth_set_adsr(synth, synth->attack_sec, synth->decay_sec, dval, synth->release_sec);
                } else if (strcmp(key, "release") == 0) {
                    synth_set_adsr(synth, synth->attack_sec, synth->decay_sec, synth->sustain_level, dval);
                } else if (strcmp(key, "env_sync") == 0) {
                    synth_set_envelope_sync(synth, ival != 0, synth->env_attack_div,
                                            synth->env_decay_div, synth->env_release_div);
                } else if (strcmp(key, "env_atk_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_envelope_sync(synth, synth->env_tempo_sync, (TempoDivision)ival,
                                            synth->env_decay_div, synth->env_release_div);
                } else if (strcmp(key, "env_dec_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_envelope_sync(synth, synth->env_tempo_sync, synth->env_attack_div,
                                            (TempoDivision)ival, synth->env_release_div);
                } else if (strcmp(key, "env_rel_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_envelope_sync(synth, synth->env_tempo_sync, synth->env_attack_div,
                                            synth->env_decay_div, (TempoDivision)ival);
                } else if (strcmp(key, "chorus_enabled") == 0) {
                    synth_set_chorus(synth, ival != 0, synth->effects.chorus.rate_hz,
                                     synth->effects.chorus.depth, synth->effects.chorus.mix);
                } else if (strcmp(key, "chorus_rate") == 0) {
                    synth_set_chorus(synth, synth->effects.chorus.enabled, dval,
                                     synth->effects.chorus.depth, synth->effects.chorus.mix);
                } else if (strcmp(key, "chorus_depth") == 0) {
                    synth_set_chorus(synth, synth->effects.chorus.enabled, synth->effects.chorus.rate_hz,
                                     dval, synth->effects.chorus.mix);
                } else if (strcmp(key, "chorus_mix") == 0) {
                    synth_set_chorus(synth, synth->effects.chorus.enabled, synth->effects.chorus.rate_hz,
                                     synth->effects.chorus.depth, dval);
                } else if (strcmp(key, "chorus_sync") == 0) {
                    synth_set_chorus_sync(synth, ival != 0, synth->effects.chorus.sync_div);
                } else if (strcmp(key, "chorus_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_chorus_sync(synth, synth->effects.chorus.tempo_sync, (TempoDivision)ival);
                } else if (strcmp(key, "delay_enabled") == 0) {
                    synth_set_delay(synth, ival != 0, synth->effects.delay.delay_ms,
                                    synth->effects.delay.feedback, synth->effects.delay.mix);
                } else if (strcmp(key, "delay_ms") == 0) {
                    synth_set_delay(synth, synth->effects.delay.enabled, dval,
                                    synth->effects.delay.feedback, synth->effects.delay.mix);
                } else if (strcmp(key, "delay_feedback") == 0) {
                    synth_set_delay(synth, synth->effects.delay.enabled, synth->effects.delay.delay_ms,
                                    dval, synth->effects.delay.mix);
                } else if (strcmp(key, "delay_mix") == 0) {
                    synth_set_delay(synth, synth->effects.delay.enabled, synth->effects.delay.delay_ms,
                                    synth->effects.delay.feedback, dval);
                } else if (strcmp(key, "delay_sync") == 0) {
                    synth_set_delay_sync(synth, ival != 0, synth->effects.delay.sync_div);
                } else if (strcmp(key, "delay_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_delay_sync(synth, synth->effects.delay.tempo_sync, (TempoDivision)ival);
                } else if (strcmp(key, "reverb_enabled") == 0) {
                    synth_set_reverb(synth, ival != 0, synth->effects.reverb.room_size,
                                     synth->effects.reverb.damping, synth->effects.reverb.mix);
                } else if (strcmp(key, "reverb_room") == 0) {
                    synth_set_reverb(synth, synth->effects.reverb.enabled, dval,
                                     synth->effects.reverb.damping, synth->effects.reverb.mix);
                } else if (strcmp(key, "reverb_damping") == 0) {
                    synth_set_reverb(synth, synth->effects.reverb.enabled, synth->effects.reverb.room_size,
                                     dval, synth->effects.reverb.mix);
                } else if (strcmp(key, "reverb_mix") == 0) {
                    synth_set_reverb(synth, synth->effects.reverb.enabled, synth->effects.reverb.room_size,
                                     synth->effects.reverb.damping, dval);
                } else if (strcmp(key, "reverb_sync") == 0) {
                    synth_set_reverb_sync(synth, ival != 0, synth->effects.reverb.sync_div);
                } else if (strcmp(key, "reverb_div") == 0 && ival >= 0 && ival < TEMPO_DIV_COUNT) {
                    synth_set_reverb_sync(synth, synth->effects.reverb.tempo_sync, (TempoDivision)ival);
                }
            }
        }

        if (nl == NULL) {
            break;
        }
        cursor = nl + 1;
    }

    free(copy);
    return true;
}

bool preset_save_file(const Synth *synth, const char *filepath) {
    if (synth == NULL || filepath == NULL) {
        return false;
    }
    char buf[2048];
    size_t len = preset_serialize(synth, buf, sizeof(buf));
    if (len == 0u) {
        return false;
    }
    FILE *f = fopen(filepath, "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = (fwrite(buf, 1u, len, f) == len);
    fclose(f);
    return ok;
}

bool preset_load_file(Synth *synth, const char *filepath) {
    if (synth == NULL || filepath == NULL) {
        return false;
    }
    FILE *f = fopen(filepath, "rb");
    if (f == NULL) {
        return false;
    }
    char buf[4096];
    size_t n = fread(buf, 1u, sizeof(buf) - 1u, f);
    fclose(f);
    if (n == 0u) {
        return false;
    }
    return preset_deserialize(synth, buf, n);
}

int preset_factory_count(void) {
    return (int)(sizeof(k_factory_presets) / sizeof(k_factory_presets[0]));
}

const char *preset_factory_name(int index) {
    if (index < 0 || index >= preset_factory_count()) {
        return "CUSTOM";
    }
    return k_factory_presets[index].name;
}

bool preset_load_factory(Synth *synth, int index) {
    if (synth == NULL || index < 0 || index >= preset_factory_count()) {
        return false;
    }
    if (preset_load_file(synth, k_factory_presets[index].filename)) {
        return true;
    }
    const char *txt = k_factory_presets[index].chp_text;
    return preset_deserialize(synth, txt, strlen(txt));
}

static bool str_eq_nocase(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == *b;
}

static void filename_to_display_name(const char *filename, char *out, size_t out_sz) {
    size_t j = 0u;
    for (size_t i = 0u; filename[i] != '\0' && j + 1u < out_sz; ++i) {
        if (filename[i] == '.' && str_eq_nocase(filename + i, ".chp")) {
            break;
        }
        char ch = filename[i];
        out[j++] = (ch == '_') ? ' ' : (char)toupper((unsigned char)ch);
    }
    out[j] = '\0';
}

static void add_bank_entry(PresetBank *bank, const char *name, const char *filepath, int factory_idx) {
    if (bank->count >= PRESET_MAX_LIST) {
        return;
    }
    PresetEntry *e = &bank->entries[bank->count++];
    snprintf(e->name, sizeof(e->name), "%s", name);
    snprintf(e->filepath, sizeof(e->filepath), "%s", filepath);
    e->factory_index = factory_idx;
}

static void ensure_dir_recursive(const char *path) {
#ifdef _WIN32
    char tmp[PRESET_PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            if (p != tmp && *(p - 1) != ':') {
                char saved = *p;
                *p = '\0';
                CreateDirectoryA(tmp, NULL);
                *p = saved;
            }
        }
    }
    CreateDirectoryA(tmp, NULL);
#else
    (void)path;
#endif
}

void preset_default_dir(char *out_dir, size_t out_size) {
    if (out_dir == NULL || out_size == 0u) {
        return;
    }

#ifdef _WIN32
    HKEY hKey;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Chiptune Synth",
                      0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0;
        DWORD sz = (DWORD)out_size;
        LONG res = RegQueryValueExA(hKey, "PresetsDir", NULL, &type, (LPBYTE)out_dir, &sz);
        RegCloseKey(hKey);
        if (res == ERROR_SUCCESS && type == REG_SZ && out_dir[0] != '\0') {
            return;
        }
    }

    const char *appdata = getenv("APPDATA");
    if (appdata != NULL && appdata[0] != '\0') {
        snprintf(out_dir, out_size, "%s\\Chiptune Synth\\presets", appdata);
        return;
    }
#endif

    snprintf(out_dir, out_size, "presets");
}

void preset_bank_init(PresetBank *bank) {
    if (bank == NULL) {
        return;
    }
    memset(bank, 0, sizeof(*bank));
    bank->current_index = 0;
}

bool preset_bank_exists(const PresetBank *bank, const char *name) {
    if (bank == NULL || name == NULL || name[0] == '\0') {
        return false;
    }
    for (int i = 0; i < bank->count; ++i) {
        if (str_eq_nocase(bank->entries[i].name, name)) {
            return true;
        }
    }
    return false;
}

int preset_bank_refresh(PresetBank *bank, const char *dir_path) {
    if (bank == NULL) {
        return 0;
    }

    char prev_name[PRESET_NAME_MAX] = {0};
    if (bank->current_index >= 0 && bank->current_index < bank->count) {
        snprintf(prev_name, sizeof(prev_name), "%s", bank->entries[bank->current_index].name);
    }

    bank->count = 0;
    const char *folder = (dir_path != NULL && dir_path[0] != '\0') ? dir_path : "presets";

#ifdef _WIN32
    char pattern[PRESET_PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s\\*.chp", folder);
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(pattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                char disp[PRESET_NAME_MAX];
                char full[PRESET_PATH_MAX];
                filename_to_display_name(fd.cFileName, disp, sizeof(disp));
                snprintf(full, sizeof(full), "%s/%s", folder, fd.cFileName);
                add_bank_entry(bank, disp, full, -1);
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR *d = opendir(folder);
    if (d != NULL) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            size_t len = strlen(ent->d_name);
            if (len > 4u && str_eq_nocase(ent->d_name + len - 4u, ".chp")) {
                char disp[PRESET_NAME_MAX];
                char full[PRESET_PATH_MAX];
                filename_to_display_name(ent->d_name, disp, sizeof(disp));
                snprintf(full, sizeof(full), "%s/%s", folder, ent->d_name);
                add_bank_entry(bank, disp, full, -1);
            }
        }
        closedir(d);
    }
#endif

    /* Ensure built-in factory presets are always available if folder isn't in CWD */
    for (int i = 0; i < preset_factory_count(); ++i) {
        if (!preset_bank_exists(bank, k_factory_presets[i].name)) {
            add_bank_entry(bank, k_factory_presets[i].name, k_factory_presets[i].filename, i);
        }
    }

    bank->current_index = 0;
    if (prev_name[0] != '\0') {
        for (int i = 0; i < bank->count; ++i) {
            if (str_eq_nocase(bank->entries[i].name, prev_name)) {
                bank->current_index = i;
                break;
            }
        }
    }

    return bank->count;
}

bool preset_bank_load_index(PresetBank *bank, Synth *synth, int index) {
    if (bank == NULL || synth == NULL || index < 0 || index >= bank->count) {
        return false;
    }
    const PresetEntry *e = &bank->entries[index];
    bool ok = false;
    if (e->filepath[0] != '\0' && preset_load_file(synth, e->filepath)) {
        ok = true;
    } else if (e->factory_index >= 0) {
        ok = preset_load_factory(synth, e->factory_index);
    }
    if (ok) {
        bank->current_index = index;
    }
    return ok;
}

bool preset_bank_save_new(PresetBank *bank, const Synth *synth, const char *dir_path, const char *name) {
    if (bank == NULL || synth == NULL || name == NULL) {
        return false;
    }

    char clean_name[PRESET_NAME_MAX];
    size_t j = 0u;
    for (size_t i = 0u; name[i] != '\0' && j + 1u < sizeof(clean_name); ++i) {
        char ch = name[i];
        if (isalnum((unsigned char)ch) || ch == ' ' || ch == '-' || ch == '_') {
            clean_name[j++] = (char)toupper((unsigned char)ch);
        }
    }
    clean_name[j] = '\0';

    /* Trim trailing spaces */
    while (j > 0u && clean_name[j - 1u] == ' ') {
        clean_name[--j] = '\0';
    }
    if (j == 0u) {
        return false;
    }
    if (preset_bank_exists(bank, clean_name)) {
        return false;
    }

    const char *folder = (dir_path != NULL && dir_path[0] != '\0') ? dir_path : "presets";
    ensure_dir_recursive(folder);

    char slug[PRESET_NAME_MAX];
    for (size_t i = 0u; i <= j; ++i) {
        char ch = clean_name[i];
        slug[i] = (ch == ' ') ? '_' : (char)tolower((unsigned char)ch);
    }

    char path[PRESET_PATH_MAX];
    snprintf(path, sizeof(path), "%s/%s.chp", folder, slug);
    if (!preset_save_file(synth, path)) {
        return false;
    }

    preset_bank_refresh(bank, folder);
    for (int i = 0; i < bank->count; ++i) {
        if (str_eq_nocase(bank->entries[i].name, clean_name)) {
            bank->current_index = i;
            break;
        }
    }
    return true;
}
