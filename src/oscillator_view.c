#include "oscillator_view.h"
#include "plugin_params.h"

#include <math.h>
#include <stdio.h>

static void osc_layout(UiRect bounds, UiRect *scope_rect, UiRect wave_btns[5],
                       UiRect *aa_btn, UiRect *duty_track, UiRect *vol_track) {
    *aa_btn = (UiRect){bounds.x + bounds.w - 134, bounds.y + 6, 52, 18};

    *scope_rect = (UiRect){bounds.x + 12, bounds.y + 28, bounds.w - 24, bounds.h - 82};
    int btn_y = scope_rect->y + scope_rect->h + 10;
    int btn_w = 78;
    for (int i = 0; i < 5; ++i) {
        wave_btns[i] = (UiRect){bounds.x + 12 + i * (btn_w + 6), btn_y, btn_w, 24};
    }
    int right_x = bounds.x + 12 + 5 * (btn_w + 6) + 14;
    int rem_w = (bounds.x + bounds.w - 12) - right_x;
    int slider_w = (rem_w - 14) / 2;
    *duty_track = (UiRect){right_x, btn_y + 12, slider_w, 12};
    *vol_track = (UiRect){right_x + slider_w + 14, btn_y + 12, slider_w, 12};
}

void oscillator_view_init(OscillatorViewState *state) {
    if (state != NULL) {
        state->active_drag = -1;
    }
}

void oscillator_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth,
                          const OscScopeBuffer *scope) {
    ui_fill_rect(c, bounds, UI_COL_PANEL);
    ui_stroke_rect(c, bounds, UI_COL_BORDER);
    ui_draw_text(c, bounds.x + 12, bounds.y + 10, "OSCILLATOR ENGINE - LIVE WAVEFORM", UI_COL_CYAN, 1);

    char bpm_buf[32];
    snprintf(bpm_buf, sizeof(bpm_buf), "BPM:%.0f", synth->bpm);
    ui_draw_text(c, bounds.x + bounds.w - 72, bounds.y + 10, bpm_buf, UI_COL_AMBER, 1);

    UiRect scope_rect, wave_btns[5], aa_btn, duty_track, vol_track;
    osc_layout(bounds, &scope_rect, wave_btns, &aa_btn, &duty_track, &vol_track);

    ui_draw_toggle(c, aa_btn, synth->anti_aliasing, synth->anti_aliasing ? "AA:ON" : "AA:OFF", UI_COL_GREEN);

    /* Scope background & grid */
    ui_fill_rect(c, scope_rect, UI_COL_BG);
    ui_stroke_rect(c, scope_rect, UI_COL_BORDER);
    int mid_y = scope_rect.y + scope_rect.h / 2;
    ui_draw_line(c, scope_rect.x + 1, mid_y, scope_rect.x + scope_rect.w - 2, mid_y, UI_COL_GRID);
    for (int g = 1; g < 8; ++g) {
        int gx = scope_rect.x + (scope_rect.w * g) / 8;
        ui_draw_line(c, gx, scope_rect.y + 1, gx, scope_rect.y + scope_rect.h - 2, UI_COL_GRID);
    }

    /* Read latest samples without interrupting audio thread */
    float samples[1024];
    osc_buffer_read_latest(scope, samples, 1024u);

    /* Rising zero-crossing trigger in first half of buffer to stabilize periodic waves */
    size_t trig = 0u;
    for (size_t i = 1u; i < 512u; ++i) {
        if (samples[i - 1u] < 0.0f && samples[i] >= 0.0f) {
            trig = i;
            break;
        }
    }

    int draw_w = scope_rect.w - 4;
    size_t view_samples = 512u;
    int prev_x = scope_rect.x + 2;
    int prev_y = mid_y;

    for (int px = 0; px < draw_w; ++px) {
        size_t idx = trig + (size_t)((double)px * (double)view_samples / (double)draw_w);
        if (idx >= 1024u) {
            idx = 1023u;
        }
        float s = samples[idx];
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;

        int sx = scope_rect.x + 2 + px;
        int sy = mid_y - (int)(s * (float)(scope_rect.h / 2 - 6));
        if (px > 0) {
            ui_draw_line(c, prev_x, prev_y, sx, sy, UI_COL_CYAN);
        }
        prev_x = sx;
        prev_y = sy;
    }

    static const char *k_wave_labels[5] = {"SQUARE", "PULSE", "TRI", "SAW", "NOISE"};
    for (int i = 0; i < 5; ++i) {
        ui_draw_toggle(c, wave_btns[i], (int)synth->waveform == i, k_wave_labels[i], UI_COL_CYAN);
    }

    char duty_txt[16], vol_txt[16];
    snprintf(duty_txt, sizeof(duty_txt), "%.0f%%", synth->duty_cycle * 100.0);
    snprintf(vol_txt, sizeof(vol_txt), "%.0f%%", (double)synth->master_volume * 100.0);

    double duty_norm = (synth->duty_cycle - 0.01) / 0.98;
    ui_draw_slider(c, duty_track, duty_norm, UI_COL_CYAN, "DUTY", duty_txt);
    ui_draw_slider(c, vol_track, (double)synth->master_volume, UI_COL_GREEN, "MASTER", vol_txt);
}

static double slider_norm(UiRect track, int mx) {
    double n = (double)(mx - track.x) / (double)(track.w > 1 ? track.w : 1);
    if (n < 0.0) n = 0.0;
    if (n > 1.0) n = 1.0;
    return n;
}

bool oscillator_view_mouse(OscillatorViewState *state, UiRect bounds, const Synth *synth,
                           int mx, int my, bool down, bool move,
                           UiParamSetFn on_param, void *cb_ctx) {
    if (state == NULL || on_param == NULL) {
        return false;
    }

    UiRect scope_rect, wave_btns[5], aa_btn, duty_track, vol_track;
    osc_layout(bounds, &scope_rect, wave_btns, &aa_btn, &duty_track, &vol_track);

    if (!down) {
        state->active_drag = -1;
        return false;
    }

    if (!move) {
        if (ui_rect_contains(aa_btn, mx, my)) {
            on_param(cb_ctx, PARAM_ID_ANTI_ALIAS, synth->anti_aliasing ? 0.0 : 1.0);
            return true;
        }
        for (int i = 0; i < 5; ++i) {
            if (ui_rect_contains(wave_btns[i], mx, my)) {
                on_param(cb_ctx, PARAM_ID_WAVEFORM, (double)i);
                return true;
            }
        }
        if (ui_rect_contains((UiRect){duty_track.x, duty_track.y - 4, duty_track.w, duty_track.h + 8}, mx, my)) {
            state->active_drag = 0;
        } else if (ui_rect_contains((UiRect){vol_track.x, vol_track.y - 4, vol_track.w, vol_track.h + 8}, mx, my)) {
            state->active_drag = 1;
        }
    }

    if (state->active_drag == 0) {
        double n = slider_norm(duty_track, mx);
        on_param(cb_ctx, PARAM_ID_DUTY_CYCLE, 0.01 + n * 0.98);
        return true;
    }
    if (state->active_drag == 1) {
        double n = slider_norm(vol_track, mx);
        on_param(cb_ctx, PARAM_ID_MASTER_VOL, n);
        return true;
    }

    return false;
}
