#include "preset_view.h"
#include "plugin_params.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define UI_COL_RED 0x00EF4444u

static void get_presets_dir(char *out, size_t sz) {
    preset_default_dir(out, sz);
}

static void preset_layout(UiRect bounds, UiRect *prev_btn, UiRect *name_box,
                          UiRect *next_btn, UiRect *refresh_btn, UiRect *add_btn) {
    int y = bounds.y + 6;
    int h = bounds.h - 12;
    int x = bounds.x + 68;

    *prev_btn    = (UiRect){x, y, 26, h};
    *name_box    = (UiRect){x + 32, y, 360, h};
    *next_btn    = (UiRect){x + 398, y, 26, h};
    *refresh_btn = (UiRect){bounds.x + bounds.w - 128, y, 76, h};
    *add_btn     = (UiRect){bounds.x + bounds.w - 44, y, 34, h};
}

static UiRect dropdown_rect(UiRect name_box, int count) {
    int visible = (count > 12) ? 12 : count;
    if (visible < 1) visible = 1;
    return (UiRect){name_box.x, name_box.y + name_box.h + 2, name_box.w, visible * 22 + 4};
}

void preset_view_init(PresetViewState *state) {
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    preset_bank_init(&state->bank);
    char dir[PRESET_PATH_MAX];
    get_presets_dir(dir, sizeof(dir));
    preset_bank_refresh(&state->bank, dir);
}

static void emit_synth_params(const Synth *s, UiParamSetFn on_param, void *cb_ctx) {
    on_param(cb_ctx, PARAM_ID_WAVEFORM, (double)s->waveform);
    on_param(cb_ctx, PARAM_ID_ANTI_ALIAS, s->anti_aliasing ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_DUTY_CYCLE, s->duty_cycle);
    on_param(cb_ctx, PARAM_ID_MASTER_VOL, (double)s->master_volume);
    on_param(cb_ctx, PARAM_ID_FILTER_ON, s->filter_enabled ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_FILTER_CUTOFF, s->filter_cutoff_hz);
    on_param(cb_ctx, PARAM_ID_FILTER_RES, s->filter_resonance);
    on_param(cb_ctx, PARAM_ID_ATTACK, s->attack_sec);
    on_param(cb_ctx, PARAM_ID_DECAY, s->decay_sec);
    on_param(cb_ctx, PARAM_ID_SUSTAIN, s->sustain_level);
    on_param(cb_ctx, PARAM_ID_RELEASE, s->release_sec);
    on_param(cb_ctx, PARAM_ID_ENV_SYNC, s->env_tempo_sync ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_ENV_ATK_DIV, (double)s->env_attack_div);
    on_param(cb_ctx, PARAM_ID_ENV_DEC_DIV, (double)s->env_decay_div);
    on_param(cb_ctx, PARAM_ID_ENV_REL_DIV, (double)s->env_release_div);
    on_param(cb_ctx, PARAM_ID_CHORUS_ON, s->effects.chorus.enabled ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_CHORUS_RATE, s->effects.chorus.rate_hz);
    on_param(cb_ctx, PARAM_ID_CHORUS_DEPTH, s->effects.chorus.depth);
    on_param(cb_ctx, PARAM_ID_CHORUS_MIX, s->effects.chorus.mix);
    on_param(cb_ctx, PARAM_ID_CHORUS_SYNC, s->effects.chorus.tempo_sync ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_CHORUS_DIV, (double)s->effects.chorus.sync_div);
    on_param(cb_ctx, PARAM_ID_DELAY_ON, s->effects.delay.enabled ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_DELAY_MS, s->effects.delay.delay_ms);
    on_param(cb_ctx, PARAM_ID_DELAY_FB, s->effects.delay.feedback);
    on_param(cb_ctx, PARAM_ID_DELAY_MIX, s->effects.delay.mix);
    on_param(cb_ctx, PARAM_ID_DELAY_SYNC, s->effects.delay.tempo_sync ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_DELAY_DIV, (double)s->effects.delay.sync_div);
    on_param(cb_ctx, PARAM_ID_REVERB_ON, s->effects.reverb.enabled ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_REVERB_ROOM, s->effects.reverb.room_size);
    on_param(cb_ctx, PARAM_ID_REVERB_DAMP, s->effects.reverb.damping);
    on_param(cb_ctx, PARAM_ID_REVERB_MIX, s->effects.reverb.mix);
    on_param(cb_ctx, PARAM_ID_REVERB_SYNC, s->effects.reverb.tempo_sync ? 1.0 : 0.0);
    on_param(cb_ctx, PARAM_ID_REVERB_DIV, (double)s->effects.reverb.sync_div);
}

static void load_preset_and_emit(PresetViewState *state, const Synth *cur_synth,
                                 int index, UiParamSetFn on_param, void *cb_ctx) {
    Synth tmp = *cur_synth;
    if (preset_bank_load_index(&state->bank, &tmp, index)) {
        emit_synth_params(&tmp, on_param, cb_ctx);
    }
}

void preset_view_draw(const UiCanvas *c, UiRect bounds, const PresetViewState *state) {
    ui_fill_rect(c, bounds, UI_COL_PANEL);
    ui_stroke_rect(c, bounds, UI_COL_BORDER);
    ui_draw_text(c, bounds.x + 12, bounds.y + 15, "PRESETS", UI_COL_CYAN, 1);

    UiRect prev_btn, name_box, next_btn, refresh_btn, add_btn;
    preset_layout(bounds, &prev_btn, &name_box, &next_btn, &refresh_btn, &add_btn);

    ui_draw_toggle(c, prev_btn, false, "-", UI_COL_CYAN);
    ui_draw_toggle(c, next_btn, false, "+", UI_COL_CYAN);
    /* Draw clearer < and > arrows over the buttons */
    ui_fill_rect(c, prev_btn, UI_COL_BG);
    ui_stroke_rect(c, prev_btn, UI_COL_BORDER);
    ui_draw_line(c, prev_btn.x + 16, prev_btn.y + 6, prev_btn.x + 9, prev_btn.y + 12, UI_COL_TEXT);
    ui_draw_line(c, prev_btn.x + 9, prev_btn.y + 12, prev_btn.x + 16, prev_btn.y + 18, UI_COL_TEXT);

    ui_fill_rect(c, next_btn, UI_COL_BG);
    ui_stroke_rect(c, next_btn, UI_COL_BORDER);
    ui_draw_line(c, next_btn.x + 10, next_btn.y + 6, next_btn.x + 17, next_btn.y + 12, UI_COL_TEXT);
    ui_draw_line(c, next_btn.x + 17, next_btn.y + 12, next_btn.x + 10, next_btn.y + 18, UI_COL_TEXT);

    /* Central preset name / inline editor */
    uint32_t box_border = UI_COL_BORDER;
    if (state->editing_name) {
        box_border = state->duplicate_error ? UI_COL_RED : UI_COL_AMBER;
    } else if (state->dropdown_open) {
        box_border = UI_COL_CYAN;
    }

    ui_fill_rect(c, name_box, UI_COL_BG);
    ui_stroke_rect(c, name_box, box_border);

    if (state->editing_name) {
        char disp[PRESET_NAME_MAX + 4];
        snprintf(disp, sizeof(disp), "%s_", state->edit_buf);
        ui_draw_text(c, name_box.x + 10, name_box.y + 9, disp, UI_COL_AMBER, 1);

        const char *hint = state->duplicate_error ? "REPETIDO!" : "ENTER:GUARDAR";
        uint32_t hcol = state->duplicate_error ? UI_COL_RED : UI_COL_MUTED;
        int hw = (int)strlen(hint) * 6;
        ui_draw_text(c, name_box.x + name_box.w - hw - 8, name_box.y + 9, hint, hcol, 1);
    } else {
        const char *cur_name = "NONE";
        if (state->bank.current_index >= 0 && state->bank.current_index < state->bank.count) {
            cur_name = state->bank.entries[state->bank.current_index].name;
        }
        ui_draw_text(c, name_box.x + 10, name_box.y + 9, cur_name, UI_COL_TEXT, 1);
        /* Dropdown chevron */
        int cx = name_box.x + name_box.w - 16;
        int cy = name_box.y + 10;
        ui_draw_line(c, cx, cy, cx + 4, cy + 4, UI_COL_MUTED);
        ui_draw_line(c, cx + 4, cy + 4, cx + 8, cy, UI_COL_MUTED);
    }

    ui_draw_toggle(c, refresh_btn, false, "REFRESH", UI_COL_CYAN);
    ui_draw_toggle(c, add_btn, state->editing_name, "+", UI_COL_GREEN);
}

void preset_view_draw_dropdown(const UiCanvas *c, UiRect bounds, const PresetViewState *state) {
    if (state == NULL || !state->dropdown_open || state->bank.count == 0) {
        return;
    }

    UiRect prev_btn, name_box, next_btn, refresh_btn, add_btn;
    preset_layout(bounds, &prev_btn, &name_box, &next_btn, &refresh_btn, &add_btn);

    UiRect dd = dropdown_rect(name_box, state->bank.count);
    ui_fill_rect(c, dd, UI_COL_PANEL_ALT);
    ui_stroke_rect(c, dd, UI_COL_CYAN);

    int visible = (state->bank.count > 12) ? 12 : state->bank.count;
    for (int i = 0; i < visible; ++i) {
        UiRect item = {dd.x + 2, dd.y + 2 + i * 22, dd.w - 4, 20};
        bool sel = (i == state->bank.current_index);
        if (sel) {
            ui_fill_rect(c, item, UI_COL_CYAN);
        }
        ui_draw_text(c, item.x + 8, item.y + 6, state->bank.entries[i].name,
                     sel ? UI_COL_BG : UI_COL_TEXT, 1);
    }
}

bool preset_view_mouse(PresetViewState *state, UiRect bounds, const Synth *synth,
                       int mx, int my, bool down,
                       UiParamSetFn on_param, void *cb_ctx, bool *out_consumed) {
    if (out_consumed != NULL) {
        *out_consumed = false;
    }
    if (state == NULL || !down || on_param == NULL) {
        return false;
    }

    UiRect prev_btn, name_box, next_btn, refresh_btn, add_btn;
    preset_layout(bounds, &prev_btn, &name_box, &next_btn, &refresh_btn, &add_btn);

    if (state->dropdown_open) {
        UiRect dd = dropdown_rect(name_box, state->bank.count);
        if (ui_rect_contains(dd, mx, my)) {
            int idx = (my - (dd.y + 2)) / 22;
            if (idx >= 0 && idx < state->bank.count) {
                load_preset_and_emit(state, synth, idx, on_param, cb_ctx);
            }
            state->dropdown_open = false;
            if (out_consumed != NULL) *out_consumed = true;
            return true;
        }
        state->dropdown_open = false;
        if (!ui_rect_contains(bounds, mx, my)) {
            if (out_consumed != NULL) *out_consumed = true;
            return true;
        }
    }

    if (!ui_rect_contains(bounds, mx, my)) {
        return false;
    }

    if (out_consumed != NULL) {
        *out_consumed = true;
    }

    if (ui_rect_contains(prev_btn, mx, my) && state->bank.count > 0) {
        state->editing_name = false;
        int idx = (state->bank.current_index - 1 + state->bank.count) % state->bank.count;
        load_preset_and_emit(state, synth, idx, on_param, cb_ctx);
        return true;
    }

    if (ui_rect_contains(next_btn, mx, my) && state->bank.count > 0) {
        state->editing_name = false;
        int idx = (state->bank.current_index + 1) % state->bank.count;
        load_preset_and_emit(state, synth, idx, on_param, cb_ctx);
        return true;
    }

    if (ui_rect_contains(name_box, mx, my)) {
        if (!state->editing_name) {
            state->dropdown_open = !state->dropdown_open;
        }
        return true;
    }

    if (ui_rect_contains(refresh_btn, mx, my)) {
        state->editing_name = false;
        state->dropdown_open = false;
        char dir[PRESET_PATH_MAX];
        get_presets_dir(dir, sizeof(dir));
        preset_bank_refresh(&state->bank, dir);
        return true;
    }

    if (ui_rect_contains(add_btn, mx, my)) {
        state->dropdown_open = false;
        if (!state->editing_name) {
            state->editing_name = true;
            state->duplicate_error = false;
            state->edit_buf[0] = '\0';
            state->edit_len = 0u;
        } else {
            if (state->edit_len > 0u && !preset_bank_exists(&state->bank, state->edit_buf)) {
                char dir[PRESET_PATH_MAX];
                get_presets_dir(dir, sizeof(dir));
                if (preset_bank_save_new(&state->bank, synth, dir, state->edit_buf)) {
                    state->editing_name = false;
                    state->duplicate_error = false;
                }
            } else {
                state->duplicate_error = true;
            }
        }
        return true;
    }

    return true;
}

bool preset_view_key(PresetViewState *state, const Synth *synth,
                     unsigned int key_char, bool is_enter, bool is_escape, bool is_backspace) {
    if (state == NULL || !state->editing_name) {
        return false;
    }

    if (is_escape) {
        state->editing_name = false;
        state->duplicate_error = false;
        return true;
    }

    if (is_enter) {
        if (state->edit_len == 0u || preset_bank_exists(&state->bank, state->edit_buf)) {
            state->duplicate_error = true;
            return true;
        }
        char dir[PRESET_PATH_MAX];
        get_presets_dir(dir, sizeof(dir));
        if (preset_bank_save_new(&state->bank, synth, dir, state->edit_buf)) {
            state->editing_name = false;
            state->duplicate_error = false;
        } else {
            state->duplicate_error = true;
        }
        return true;
    }

    if (is_backspace) {
        if (state->edit_len > 0u) {
            state->edit_buf[--state->edit_len] = '\0';
            state->duplicate_error = preset_bank_exists(&state->bank, state->edit_buf);
        }
        return true;
    }

    if (key_char >= 32u && key_char < 127u && state->edit_len + 1u < PRESET_NAME_MAX) {
        char ch = (char)key_char;
        if (isalnum((unsigned char)ch) || ch == ' ' || ch == '-' || ch == '_') {
            state->edit_buf[state->edit_len++] = (char)toupper((unsigned char)ch);
            state->edit_buf[state->edit_len] = '\0';
            state->duplicate_error = preset_bank_exists(&state->bank, state->edit_buf);
            return true;
        }
    }

    return false;
}
