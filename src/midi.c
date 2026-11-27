#include "midi.h"

#include <stddef.h>

#define MIDI_STATUS_NOTE_OFF 0x80u
#define MIDI_STATUS_NOTE_ON 0x90u
#define MIDI_STATUS_CONTROL_CHANGE 0xB0u
#define MIDI_STATUS_PITCH_BEND 0xE0u

#define MIDI_CC_SUSTAIN_PEDAL 64u
#define MIDI_CC_ALL_SOUND_OFF 120u
#define MIDI_CC_ALL_NOTES_OFF 123u
#define MIDI_PITCH_BEND_RANGE_ST 2.0

void midi_process_bytes(Synth *synth, const uint8_t *bytes, size_t size) {
    if (synth == NULL || bytes == NULL || size < 2u) {
        return;
    }

    uint8_t status = (uint8_t)(bytes[0] & 0xF0u);
    uint8_t data1 = (uint8_t)(bytes[1] & 0x7Fu);
    uint8_t data2 = (size >= 3u) ? (uint8_t)(bytes[2] & 0x7Fu) : 0u;

    switch (status) {
        case MIDI_STATUS_NOTE_ON:
            if (data2 > 0u) {
                synth_note_on(synth, (int)data1, (float)data2 / 127.0f);
            } else {
                synth_note_off(synth, (int)data1);
            }
            break;

        case MIDI_STATUS_NOTE_OFF:
            synth_note_off(synth, (int)data1);
            break;

        case MIDI_STATUS_CONTROL_CHANGE:
            if (data1 == MIDI_CC_SUSTAIN_PEDAL) {
                synth_set_sustain_pedal(synth, data2 >= 64u);
            } else if (data1 == MIDI_CC_ALL_SOUND_OFF) {
                synth_panic(synth);
            } else if (data1 == MIDI_CC_ALL_NOTES_OFF) {
                synth_all_notes_off(synth);
            }
            break;

        case MIDI_STATUS_PITCH_BEND: {
            int raw14 = ((int)data2 << 7) | (int)data1;
            double norm = ((double)raw14 - 8192.0) / 8192.0;
            synth_set_pitch_bend(synth, norm * MIDI_PITCH_BEND_RANGE_ST);
            break;
        }

        default:
            break;
    }
}

void midi_handle_clap_event(Synth *synth, const clap_event_header_t *event) {
    if (synth == NULL || event == NULL) {
        return;
    }
    if (event->space_id != CLAP_CORE_EVENT_SPACE_ID) {
        return;
    }

    switch (event->type) {
        case CLAP_EVENT_NOTE_ON: {
            const clap_event_note_t *note = (const clap_event_note_t *)event;
            if (note->key >= 0 && note->key <= 127) {
                synth_note_on(synth, (int)note->key, (float)note->velocity);
            }
            break;
        }

        case CLAP_EVENT_NOTE_OFF: {
            const clap_event_note_t *note = (const clap_event_note_t *)event;
            if (note->key >= 0 && note->key <= 127) {
                synth_note_off(synth, (int)note->key);
            }
            break;
        }

        case CLAP_EVENT_NOTE_CHOKE: {
            const clap_event_note_t *note = (const clap_event_note_t *)event;
            if (note->key < 0) {
                synth_panic(synth);
            } else if (note->key <= 127) {
                synth_note_off(synth, (int)note->key);
            }
            break;
        }

        case CLAP_EVENT_NOTE_EXPRESSION: {
            const clap_event_note_expression_t *ne = (const clap_event_note_expression_t *)event;
            if (ne->expression_id == CLAP_NOTE_EXPRESSION_TUNING) {
                synth_set_pitch_bend(synth, ne->value);
            }
            break;
        }

        case CLAP_EVENT_MIDI: {
            const clap_event_midi_t *midi = (const clap_event_midi_t *)event;
            midi_process_bytes(synth, midi->data, sizeof(midi->data));
            break;
        }

        default:
            break;
    }
}
