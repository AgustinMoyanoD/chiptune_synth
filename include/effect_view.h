#ifndef CHIPTUNE_EFFECT_VIEW_H
#define CHIPTUNE_EFFECT_VIEW_H

#include "synth.h"
#include "ui_canvas.h"

#include <stdbool.h>

typedef struct {
    int active_slider; /* -1=none, 0..8 */
} EffectViewState;

void effect_view_init(EffectViewState *state);

void effect_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth);

bool effect_view_mouse(EffectViewState *state, UiRect bounds, const Synth *synth,
                       int mx, int my, bool down, bool move,
                       UiParamSetFn on_param, void *cb_ctx);

#endif /* CHIPTUNE_EFFECT_VIEW_H */
