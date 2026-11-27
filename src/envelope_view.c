#include "envelope_view.h"
#include "plugin_params.h"

#include <math.h>
#include <stdio.h>

#define ENV_MAX_STAGE_SEC 2.0

static void env_layout(UiRect bounds, UiRect *graph, UiRect *sync_btn,
                       UiRect div_btns[3]) {
    *sync_btn = (UiRect){bounds.x + bounds.w - 86, bounds.y + 8, 74, 18};
    *graph = (UiRect){bounds.x + 12, bounds.y + 30, bounds.w - 24, bounds.h - 68};

    int btn_y = graph->y + graph->h + 8;
    int btn_w = (bounds.w - 36) / 3;
    for (int i = 0; i < 3; ++i) {
        div_btns[i] = (UiRect){bounds.x + 12 + i * (btn_w + 6), btn_y, btn_w, 22};
    }
}

static void env_compute_points(UiRect graph, const Synth *synth,
                               int *x0, int *y_bot, int *y_top,
                               int *x_atk, int *x_dec, int *y_sus,
                               int *x_sus_end, int *x_rel) {
    double atk = synth->env_tempo_sync ? tempo_div_to_seconds(synth->bpm, synth->env_attack_div) : synth->attack_sec;
    double dec = synth->env_tempo_sync ? tempo_div_to_seconds(synth->bpm, synth->env_decay_div) : synth->decay_sec;
    double rel = synth->env_tempo_sync ? tempo_div_to_seconds(synth->bpm, synth->env_release_div) : synth->release_sec;

    if (atk > ENV_MAX_STAGE_SEC) atk = ENV_MAX_STAGE_SEC;
    if (dec > ENV_MAX_STAGE_SEC) dec = ENV_MAX_STAGE_SEC;
    if (rel > ENV_MAX_STAGE_SEC) rel = ENV_MAX_STAGE_SEC;

    int pad = 10;
    int inner_w = graph.w - pad * 2;
    int inner_h = graph.h - pad * 2;
    double seg_w = (double)inner_w * 0.25;

    *x0 = graph.x + pad;
    *y_bot = graph.y + graph.h - pad;
    *y_top = graph.y + pad;

    *x_atk = *x0 + (int)((atk / ENV_MAX_STAGE_SEC) * seg_w);
    *x_dec = *x_atk + (int)((dec / ENV_MAX_STAGE_SEC) * seg_w);
    *y_sus = *y_bot - (int)(synth->sustain_level * (double)inner_h);
    *x_sus_end = *x_dec + (int)(seg_w * 0.9);
    *x_rel = *x_sus_end + (int)((rel / ENV_MAX_STAGE_SEC) * seg_w);
    if (*x_rel > graph.x + graph.w - pad) {
        *x_rel = graph.x + graph.w - pad;
    }
}

void envelope_view_init(EnvelopeViewState *state) {
    if (state != NULL) {
        state->active_handle = -1;
    }
}

void envelope_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth) {
    ui_fill_rect(c, bounds, UI_COL_PANEL);
    ui_stroke_rect(c, bounds, UI_COL_BORDER);
    ui_draw_text(c, bounds.x + 12, bounds.y + 11, "ENVELOPE (ADSR)", UI_COL_GREEN, 1);

    UiRect graph, sync_btn, div_btns[3];
    env_layout(bounds, &graph, &sync_btn, div_btns);

    ui_draw_toggle(c, sync_btn, synth->env_tempo_sync, "BPM SYNC", UI_COL_AMBER);

    ui_fill_rect(c, graph, UI_COL_BG);
    ui_stroke_rect(c, graph, UI_COL_BORDER);

    int x0, y_bot, y_top, x_atk, x_dec, y_sus, x_sus_end, x_rel;
    env_compute_points(graph, synth, &x0, &y_bot, &y_top, &x_atk, &x_dec, &y_sus, &x_sus_end, &x_rel);

    /* Subtle horizontal guide for sustain level */
    ui_draw_line(c, graph.x + 2, y_sus, graph.x + graph.w - 3, y_sus, UI_COL_GRID);

    /* ADSR curve */
    ui_draw_line(c, x0, y_bot, x_atk, y_top, UI_COL_GREEN);
    ui_draw_line(c, x_atk, y_top, x_dec, y_sus, UI_COL_GREEN);
    ui_draw_line(c, x_dec, y_sus, x_sus_end, y_sus, UI_COL_AMBER);
    ui_draw_line(c, x_sus_end, y_sus, x_rel, y_bot, UI_COL_GREEN);

    /* Draggable control nodes */
    ui_fill_circle(c, x_atk, y_top, 5, UI_COL_TEXT);
    ui_fill_circle(c, x_dec, y_sus, 5, UI_COL_AMBER);
    ui_fill_circle(c, x_rel, y_bot, 5, UI_COL_TEXT);

    char lbl0[24], lbl1[24], lbl2[24];
    if (synth->env_tempo_sync) {
        snprintf(lbl0, sizeof(lbl0), "A:%s", tempo_div_name(synth->env_attack_div));
        snprintf(lbl1, sizeof(lbl1), "D:%s", tempo_div_name(synth->env_decay_div));
        snprintf(lbl2, sizeof(lbl2), "R:%s", tempo_div_name(synth->env_release_div));
    } else {
        snprintf(lbl0, sizeof(lbl0), "A:%.2fS", synth->attack_sec);
        snprintf(lbl1, sizeof(lbl1), "D:%.2fS", synth->decay_sec);
        snprintf(lbl2, sizeof(lbl2), "R:%.2fS", synth->release_sec);
    }

    ui_draw_toggle(c, div_btns[0], synth->env_tempo_sync, lbl0, UI_COL_GREEN);
    ui_draw_toggle(c, div_btns[1], synth->env_tempo_sync, lbl1, UI_COL_GREEN);
    ui_draw_toggle(c, div_btns[2], synth->env_tempo_sync, lbl2, UI_COL_GREEN);
}

static int dist_sq(int x0, int y0, int x1, int y1) {
    int dx = x0 - x1;
    int dy = y0 - y1;
    return dx * dx + dy * dy;
}

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

bool envelope_view_mouse(EnvelopeViewState *state, UiRect bounds, const Synth *synth,
                         int mx, int my, bool down, bool move,
                         UiParamSetFn on_param, void *cb_ctx) {
    if (state == NULL || on_param == NULL) {
        return false;
    }

    UiRect graph, sync_btn, div_btns[3];
    env_layout(bounds, &graph, &sync_btn, div_btns);

    if (!down) {
        state->active_handle = -1;
        return false;
    }

    if (!move) {
        if (ui_rect_contains(sync_btn, mx, my)) {
            on_param(cb_ctx, PARAM_ID_ENV_SYNC, synth->env_tempo_sync ? 0.0 : 1.0);
            return true;
        }
        if (synth->env_tempo_sync) {
            if (ui_rect_contains(div_btns[0], mx, my)) {
                int next = ((int)synth->env_attack_div + 1) % TEMPO_DIV_COUNT;
                on_param(cb_ctx, PARAM_ID_ENV_ATK_DIV, (double)next);
                return true;
            }
            if (ui_rect_contains(div_btns[1], mx, my)) {
                int next = ((int)synth->env_decay_div + 1) % TEMPO_DIV_COUNT;
                on_param(cb_ctx, PARAM_ID_ENV_DEC_DIV, (double)next);
                return true;
            }
            if (ui_rect_contains(div_btns[2], mx, my)) {
                int next = ((int)synth->env_release_div + 1) % TEMPO_DIV_COUNT;
                on_param(cb_ctx, PARAM_ID_ENV_REL_DIV, (double)next);
                return true;
            }
        }

        int x0, y_bot, y_top, x_atk, x_dec, y_sus, x_sus_end, x_rel;
        env_compute_points(graph, synth, &x0, &y_bot, &y_top, &x_atk, &x_dec, &y_sus, &x_sus_end, &x_rel);

        if (dist_sq(mx, my, x_atk, y_top) <= 144) {
            state->active_handle = 0;
        } else if (dist_sq(mx, my, x_dec, y_sus) <= 144) {
            state->active_handle = 1;
        } else if (dist_sq(mx, my, x_rel, y_bot) <= 144) {
            state->active_handle = 2;
        }
    }

    if (state->active_handle < 0) {
        return false;
    }

    int pad = 10;
    int inner_w = graph.w - pad * 2;
    int inner_h = graph.h - pad * 2;
    double seg_w = (double)inner_w * 0.25;

    int x0, y_bot, y_top, x_atk, x_dec, y_sus, x_sus_end, x_rel;
    env_compute_points(graph, synth, &x0, &y_bot, &y_top, &x_atk, &x_dec, &y_sus, &x_sus_end, &x_rel);

    if (state->active_handle == 0) {
        double norm = clamp01((double)(mx - x0) / seg_w);
        if (synth->env_tempo_sync) {
            int div = (int)llround(norm * (double)(TEMPO_DIV_COUNT - 1));
            on_param(cb_ctx, PARAM_ID_ENV_ATK_DIV, (double)div);
        } else {
            on_param(cb_ctx, PARAM_ID_ATTACK, norm * ENV_MAX_STAGE_SEC);
        }
        return true;
    }

    if (state->active_handle == 1) {
        double d_norm = clamp01((double)(mx - x_atk) / seg_w);
        double s_norm = clamp01((double)(y_bot - my) / (double)inner_h);
        on_param(cb_ctx, PARAM_ID_SUSTAIN, s_norm);
        if (synth->env_tempo_sync) {
            int div = (int)llround(d_norm * (double)(TEMPO_DIV_COUNT - 1));
            on_param(cb_ctx, PARAM_ID_ENV_DEC_DIV, (double)div);
        } else {
            on_param(cb_ctx, PARAM_ID_DECAY, d_norm * ENV_MAX_STAGE_SEC);
        }
        return true;
    }

    if (state->active_handle == 2) {
        double r_norm = clamp01((double)(mx - x_sus_end) / seg_w);
        if (synth->env_tempo_sync) {
            int div = (int)llround(r_norm * (double)(TEMPO_DIV_COUNT - 1));
            on_param(cb_ctx, PARAM_ID_ENV_REL_DIV, (double)div);
        } else {
            on_param(cb_ctx, PARAM_ID_RELEASE, r_norm * ENV_MAX_STAGE_SEC);
        }
        return true;
    }

    return false;
}
