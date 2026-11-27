#ifndef CHIPTUNE_PRESET_VIEW_H
#define CHIPTUNE_PRESET_VIEW_H

#include "preset.h"
#include "synth.h"
#include "ui_canvas.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    PresetBank bank;
    bool dropdown_open;
    bool editing_name;
    bool duplicate_error;
    char edit_buf[PRESET_NAME_MAX];
    size_t edit_len;
} PresetViewState;

void preset_view_init(PresetViewState *state);

void preset_view_draw(const UiCanvas *c, UiRect bounds, const PresetViewState *state);
void preset_view_draw_dropdown(const UiCanvas *c, UiRect bounds, const PresetViewState *state);

/**
 * @brief Handles mouse input. Returns true if event was consumed (including dropdown overlay).
 */
bool preset_view_mouse(PresetViewState *state, UiRect bounds, const Synth *synth,
                       int mx, int my, bool down,
                       UiParamSetFn on_param, void *cb_ctx, bool *out_consumed);

/**
 * @brief Handles keyboard input while editing a new preset name.
 */
bool preset_view_key(PresetViewState *state, const Synth *synth,
                     unsigned int key_char, bool is_enter, bool is_escape, bool is_backspace);

#endif /* CHIPTUNE_PRESET_VIEW_H */
