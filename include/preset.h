#ifndef CHIPTUNE_PRESET_H
#define CHIPTUNE_PRESET_H

#include "synth.h"

#include <stdbool.h>
#include <stddef.h>

#define PRESET_MAX_LIST 64
#define PRESET_NAME_MAX 64
#define PRESET_PATH_MAX 512

typedef struct {
    char name[PRESET_NAME_MAX];
    char filepath[PRESET_PATH_MAX];
    int factory_index; /* >= 0 if built-in fallback available, -1 if disk-only */
} PresetEntry;

typedef struct {
    PresetEntry entries[PRESET_MAX_LIST];
    int count;
    int current_index;
} PresetBank;

/**
 * @brief Serializes all Synth parameters into human-readable key=value (.chp) format.
 *
 * @return Number of bytes written (excluding null terminator), or 0 on error.
 */
size_t preset_serialize(const Synth *synth, char *out_buf, size_t buf_size);

/**
 * @brief Parses key=value (.chp) text and applies settings to Synth.
 */
bool preset_deserialize(Synth *synth, const char *text, size_t len);

/**
 * @brief Saves current Synth settings to a .chp file.
 */
bool preset_save_file(const Synth *synth, const char *filepath);

/**
 * @brief Loads Synth settings from a .chp file.
 */
bool preset_load_file(Synth *synth, const char *filepath);

/**
 * @brief Returns the number of built-in factory presets.
 */
int preset_factory_count(void);

/**
 * @brief Returns the display name of a factory preset.
 */
const char *preset_factory_name(int index);

/**
 * @brief Loads a factory preset (reads presets/<file>.chp if present, else built-in .chp text).
 */
bool preset_load_factory(Synth *synth, int index);

void preset_default_dir(char *out_dir, size_t out_size);
void preset_bank_init(PresetBank *bank);
int preset_bank_refresh(PresetBank *bank, const char *dir_path);
bool preset_bank_exists(const PresetBank *bank, const char *name);
bool preset_bank_load_index(PresetBank *bank, Synth *synth, int index);
bool preset_bank_save_new(PresetBank *bank, const Synth *synth, const char *dir_path, const char *name);

#endif /* CHIPTUNE_PRESET_H */
