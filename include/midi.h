#ifndef CHIPTUNE_MIDI_H
#define CHIPTUNE_MIDI_H

#include "synth.h"

#include <clap/clap.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Processes a raw MIDI 1.0 channel message (up to 3 bytes) and updates the synth.
 *
 * Supports Note On (0x90), Note Off (0x80), and Control Change (0xB0)
 * for All Sound Off (CC 120) and All Notes Off (CC 123).
 */
void midi_process_bytes(Synth *synth, const uint8_t *bytes, size_t size);

/**
 * @brief Dispatches a CLAP input event (CLAP note events or raw MIDI) to the synth.
 */
void midi_handle_clap_event(Synth *synth, const clap_event_header_t *event);

#endif /* CHIPTUNE_MIDI_H */
