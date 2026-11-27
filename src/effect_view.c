#include "effect_view.h"
#include "plugin_params.h"

#include <stdio.h>

typedef struct {
    UiRect card;
    UiRect on_btn;
    UiRect sync_btn;
    UiRect div_btn;
    UiRect sliders[3];
} EffectCardRects;

static void compute_cards(UiRect bounds, EffectCardRects cards[4]) {
    int gap = 8;
    int card_w = (bounds.w - gap * 3) / 4;
    for (int i = 0; i < 4; ++i) {
        UiRect r = {bounds.x + i * (card_w + gap), bounds.y, card_w, bounds.h};
        cards[i].card = r;
        cards[i].on_btn = (UiRect){r.x + r.w - 42, r.y + 8, 34, 18};
        cards[i].sync_btn = (UiRect){r.x + r.w - 92, r.y + 8, 44, 18};
        cards[i].div_btn = (UiRect){r.x + 10, r.y + 42, r.w - 20, 16};
        for (int s = 0; s < 3; ++s) {
            cards[i].sliders[s] = (UiRect){r.x + 10, r.y + 46 + s * 40, r.w - 20, 12};
        }
    }
}

void effect_view_init(EffectViewState *state) {
    if (state != NULL) {
        state->active_slider = -1;
    }
}

void effect_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth) {
    EffectCardRects cards[4];
    compute_cards(bounds, cards);

    const char *titles[4] = {"FILTER", "CHORUS", "DELAY", "REVERB"};
    uint32_t cols[4] = {UI_COL_GREEN, UI_COL_PURPLE, UI_COL_CYAN, UI_COL_AMBER};

    bool enabled[4] = {
        synth->filter_enabled,
        synth->effects.chorus.enabled,
        synth->effects.delay.enabled,
        synth->effects.reverb.enabled
    };
    bool synced[4] = {
        false,
        synth->effects.chorus.tempo_sync,
        synth->effects.delay.tempo_sync,
        synth->effects.reverb.tempo_sync
    };

    for (int i = 0; i < 4; ++i) {
        ui_fill_rect(c, cards[i].card, UI_COL_PANEL);
        ui_stroke_rect(c, cards[i].card, enabled[i] ? cols[i] : UI_COL_BORDER);
        ui_draw_text(c, cards[i].card.x + 10, cards[i].card.y + 12, titles[i], cols[i], 1);

        if (i > 0) {
            ui_draw_toggle(c, cards[i].sync_btn, synced[i], "SYNC", UI_COL_AMBER);
        }
        ui_draw_toggle(c, cards[i].on_btn, enabled[i], enabled[i] ? "ON" : "OFF", cols[i]);
    }

    char buf[24];

    /* Card 0: Resonant Low-Pass Filter */
    snprintf(buf, sizeof(buf), "%.0fHZ", synth->filter_cutoff_hz);
    ui_draw_slider(c, cards[0].sliders[0], (synth->filter_cutoff_hz - 80.0) / 17920.0,
                   cols[0], "CUTOFF", buf);
    snprintf(buf, sizeof(buf), "%.0f%%", synth->filter_resonance * 100.0);
    ui_draw_slider(c, cards[0].sliders[1], synth->filter_resonance / 0.95, cols[0], "RES", buf);

    /* Card 1: Chorus */
    if (synth->effects.chorus.tempo_sync) {
        snprintf(buf, sizeof(buf), "DIV: %s", tempo_div_name(synth->effects.chorus.sync_div));
        ui_draw_toggle(c, cards[1].div_btn, true, buf, UI_COL_AMBER);
    } else {
        snprintf(buf, sizeof(buf), "%.1fHZ", synth->effects.chorus.rate_hz);
        ui_draw_slider(c, cards[1].sliders[0], (synth->effects.chorus.rate_hz - 0.1) / 9.9,
                       cols[1], "RATE", buf);
    }
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.chorus.depth * 100.0);
    ui_draw_slider(c, cards[1].sliders[1], synth->effects.chorus.depth, cols[1], "DEPTH", buf);
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.chorus.mix * 100.0);
    ui_draw_slider(c, cards[1].sliders[2], synth->effects.chorus.mix, cols[1], "MIX", buf);

    /* Card 2: Delay */
    if (synth->effects.delay.tempo_sync) {
        snprintf(buf, sizeof(buf), "DIV: %s", tempo_div_name(synth->effects.delay.sync_div));
        ui_draw_toggle(c, cards[2].div_btn, true, buf, UI_COL_AMBER);
    } else {
        snprintf(buf, sizeof(buf), "%.0fMS", synth->effects.delay.delay_ms);
        ui_draw_slider(c, cards[2].sliders[0], (synth->effects.delay.delay_ms - 10.0) / 990.0,
                       cols[2], "TIME", buf);
    }
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.delay.feedback * 100.0);
    ui_draw_slider(c, cards[2].sliders[1], synth->effects.delay.feedback / 0.90, cols[2], "FEEDBACK", buf);
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.delay.mix * 100.0);
    ui_draw_slider(c, cards[2].sliders[2], synth->effects.delay.mix, cols[2], "MIX", buf);

    /* Card 3: Reverb */
    if (synth->effects.reverb.tempo_sync) {
        snprintf(buf, sizeof(buf), "TAIL: %s", tempo_div_name(synth->effects.reverb.sync_div));
        ui_draw_toggle(c, cards[3].div_btn, true, buf, UI_COL_AMBER);
    } else {
        snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.reverb.room_size * 100.0);
        ui_draw_slider(c, cards[3].sliders[0], synth->effects.reverb.room_size, cols[3], "ROOM", buf);
    }
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.reverb.damping * 100.0);
    ui_draw_slider(c, cards[3].sliders[1], synth->effects.reverb.damping, cols[3], "DAMPING", buf);
    snprintf(buf, sizeof(buf), "%.0f%%", synth->effects.reverb.mix * 100.0);
    ui_draw_slider(c, cards[3].sliders[2], synth->effects.reverb.mix, cols[3], "MIX", buf);
}

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

bool effect_view_mouse(EffectViewState *state, UiRect bounds, const Synth *synth,
                       int mx, int my, bool down, bool move,
                       UiParamSetFn on_param, void *cb_ctx) {
    if (state == NULL || on_param == NULL) {
        return false;
    }

    EffectCardRects cards[4];
    compute_cards(bounds, cards);

    if (!down) {
        state->active_slider = -1;
        return false;
    }

    if (!move) {
        static const uint32_t on_ids[4] = {
            PARAM_ID_FILTER_ON, PARAM_ID_CHORUS_ON, PARAM_ID_DELAY_ON, PARAM_ID_REVERB_ON
        };
        static const uint32_t sync_ids[4] = {
            0u, PARAM_ID_CHORUS_SYNC, PARAM_ID_DELAY_SYNC, PARAM_ID_REVERB_SYNC
        };
        static const uint32_t div_ids[4] = {
            0u, PARAM_ID_CHORUS_DIV, PARAM_ID_DELAY_DIV, PARAM_ID_REVERB_DIV
        };
        bool cur_on[4] = {
            synth->filter_enabled, synth->effects.chorus.enabled,
            synth->effects.delay.enabled, synth->effects.reverb.enabled
        };
        bool cur_sync[4] = {
            false, synth->effects.chorus.tempo_sync,
            synth->effects.delay.tempo_sync, synth->effects.reverb.tempo_sync
        };
        TempoDivision cur_div[4] = {
            TEMPO_DIV_1_4, synth->effects.chorus.sync_div,
            synth->effects.delay.sync_div, synth->effects.reverb.sync_div
        };

        for (int i = 0; i < 4; ++i) {
            if (ui_rect_contains(cards[i].on_btn, mx, my)) {
                on_param(cb_ctx, on_ids[i], cur_on[i] ? 0.0 : 1.0);
                return true;
            }
            if (i > 0 && ui_rect_contains(cards[i].sync_btn, mx, my)) {
                on_param(cb_ctx, sync_ids[i], cur_sync[i] ? 0.0 : 1.0);
                return true;
            }
            if (i > 0 && cur_sync[i] && ui_rect_contains(cards[i].div_btn, mx, my)) {
                int next = ((int)cur_div[i] + 1) % TEMPO_DIV_COUNT;
                on_param(cb_ctx, div_ids[i], (double)next);
                return true;
            }
            int num_sliders = (i == 0) ? 2 : 3;
            for (int s = 0; s < num_sliders; ++s) {
                if (i > 0 && s == 0 && cur_sync[i]) {
                    continue;
                }
                UiRect hit = {cards[i].sliders[s].x, cards[i].sliders[s].y - 4,
                              cards[i].sliders[s].w, cards[i].sliders[s].h + 8};
                if (ui_rect_contains(hit, mx, my)) {
                    state->active_slider = i * 3 + s;
                    break;
                }
            }
        }
    }

    if (state->active_slider < 0) {
        return false;
    }

    int card_idx = state->active_slider / 3;
    int sl_idx = state->active_slider % 3;
    UiRect tr = cards[card_idx].sliders[sl_idx];
    double n = clamp01((double)(mx - tr.x) / (double)(tr.w > 1 ? tr.w : 1));

    switch (state->active_slider) {
        case 0: on_param(cb_ctx, PARAM_ID_FILTER_CUTOFF, 80.0 + n * 17920.0); break;
        case 1: on_param(cb_ctx, PARAM_ID_FILTER_RES, n * 0.95); break;
        case 3: on_param(cb_ctx, PARAM_ID_CHORUS_RATE, 0.1 + n * 9.9); break;
        case 4: on_param(cb_ctx, PARAM_ID_CHORUS_DEPTH, n); break;
        case 5: on_param(cb_ctx, PARAM_ID_CHORUS_MIX, n); break;
        case 6: on_param(cb_ctx, PARAM_ID_DELAY_MS, 10.0 + n * 990.0); break;
        case 7: on_param(cb_ctx, PARAM_ID_DELAY_FB, n * 0.90); break;
        case 8: on_param(cb_ctx, PARAM_ID_DELAY_MIX, n); break;
        case 9: on_param(cb_ctx, PARAM_ID_REVERB_ROOM, n); break;
        case 10: on_param(cb_ctx, PARAM_ID_REVERB_DAMP, n); break;
        case 11: on_param(cb_ctx, PARAM_ID_REVERB_MIX, n); break;
        default: return false;
    }
    return true;
}
