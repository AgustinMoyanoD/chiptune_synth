#ifndef CHIPTUNE_GUI_H
#define CHIPTUNE_GUI_H

#include "oscilloscope_buffer.h"
#include "synth.h"

#include <clap/clap.h>

#define GUI_DEFAULT_WIDTH 860u
#define GUI_DEFAULT_HEIGHT 580u

typedef struct ChiptuneGui ChiptuneGui;

/**
 * @brief Returns the static clap_plugin_gui_t extension table.
 */
const clap_plugin_gui_t *chiptune_gui_extension(void);

#endif /* CHIPTUNE_GUI_H */
