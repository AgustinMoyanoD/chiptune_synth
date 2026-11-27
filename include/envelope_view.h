#ifndef CHIPTUNE_ENVELOPE_VIEW_H
#define CHIPTUNE_ENVELOPE_VIEW_H

#include "synth.h"
#include "ui_canvas.h"

#include <stdbool.h>

typedef struct {
    int active_handle; /* -1=none, 0=attack, 1=decay+sustain, 2=release */
} EnvelopeViewState;

void envelope_view_init(EnvelopeViewState *state);

void envelope_view_draw(const UiCanvas *c, UiRect bounds, const Synth *synth);

bool envelope_view_mouse(EnvelopeViewState *state, UiRect bounds, const Synth *synth,
                         int mx, int my, bool down, bool move,
                         UiParamSetFn on_param, void *cb_ctx);

#endif /* CHIPTUNE_ENVELOPE_VIEW_H */
