#ifndef CHIPTUNE_OSCILLATOR_VIEW_H
#define CHIPTUNE_OSCILLATOR_VIEW_H

#include "oscilloscope_buffer.h"
#include "synth.h"
#include "ui_canvas.h"

#include <stdbool.h>

typedef struct {
    int active_drag; /* -1 = none, 0 = duty, 1 = master_vol */
} OscillatorViewState;

void oscillator_view_init(OscillatorViewState *state);

void oscillator_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth,
                          const OscScopeBuffer *scope);

bool oscillator_view_mouse(OscillatorViewState *state, UiRect bounds, const Synth *synth,
                           int mx, int my, bool down, bool move,
                           UiParamSetFn on_param, void *cb_ctx);

#endif /* CHIPTUNE_OSCILLATOR_VIEW_H */
