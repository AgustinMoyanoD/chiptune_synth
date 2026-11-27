#include "oscillator.h"
#include "synth.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_SAMPLE_RATE 44100.0
#define DEFAULT_FREQUENCY 440.0
#define DEFAULT_AMPLITUDE 0.8
#define DEFAULT_DURATION 3.0
#define DEFAULT_DUTY_CYCLE 0.5

#define MIN_SAMPLE_RATE 8000.0
#define MAX_SAMPLE_RATE 192000.0
#define MAX_DURATION_SEC 3600.0
#define AUDIO_BLOCK_SIZE 1024

/* 16-bit mono PCM WAV constants */
#define WAV_CHANNELS 1u
#define WAV_BITS_PER_SAMPLE 16u
#define WAV_HEADER_SIZE 44u

static void write_u16_le(uint8_t *dst, uint16_t value) {
    dst[0] = (uint8_t)(value & 0xFFu);
    dst[1] = (uint8_t)((value >> 8) & 0xFFu);
}

static void write_u32_le(uint8_t *dst, uint32_t value) {
    dst[0] = (uint8_t)(value & 0xFFu);
    dst[1] = (uint8_t)((value >> 8) & 0xFFu);
    dst[2] = (uint8_t)((value >> 16) & 0xFFu);
    dst[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static bool write_wav_header(FILE *file, uint32_t sample_rate, uint32_t total_samples) {
    uint32_t byte_rate = sample_rate * WAV_CHANNELS * (WAV_BITS_PER_SAMPLE / 8u);
    uint16_t block_align = (uint16_t)(WAV_CHANNELS * (WAV_BITS_PER_SAMPLE / 8u));
    uint32_t data_size = total_samples * block_align;
    uint32_t riff_size = 36u + data_size;

    uint8_t header[WAV_HEADER_SIZE];
    memcpy(header + 0, "RIFF", 4);
    write_u32_le(header + 4, riff_size);
    memcpy(header + 8, "WAVE", 4);

    memcpy(header + 12, "fmt ", 4);
    write_u32_le(header + 16, 16u); /* PCM subchunk size */
    write_u16_le(header + 20, 1u);  /* Audio format 1 = PCM */
    write_u16_le(header + 22, WAV_CHANNELS);
    write_u32_le(header + 24, sample_rate);
    write_u32_le(header + 28, byte_rate);
    write_u16_le(header + 32, block_align);
    write_u16_le(header + 34, WAV_BITS_PER_SAMPLE);

    memcpy(header + 36, "data", 4);
    write_u32_le(header + 40, data_size);

    return fwrite(header, 1, WAV_HEADER_SIZE, file) == WAV_HEADER_SIZE;
}

static int16_t float_to_pcm16(float sample) {
    if (sample > 1.0f) {
        sample = 1.0f;
    } else if (sample < -1.0f) {
        sample = -1.0f;
    }
    return (int16_t)lround((double)sample * 32767.0);
}

static bool compute_total_samples(double sample_rate, double duration, uint32_t *out_samples) {
    if (!isfinite(sample_rate) || !isfinite(duration) || sample_rate <= 0.0 || duration <= 0.0) {
        return false;
    }

    /* Ensure total_samples * 2 (16-bit mono bytes) fits in uint32_t without overflow. */
    double max_samples = (double)((UINT32_MAX - 36u) / 2u);
    double exact_samples = sample_rate * duration;
    if (!isfinite(exact_samples) || exact_samples < 1.0 || exact_samples > max_samples) {
        return false;
    }

    uint64_t rounded = (uint64_t)llround(exact_samples);
    if (rounded == 0 || rounded > (uint64_t)((UINT32_MAX - 36u) / 2u)) {
        return false;
    }

    *out_samples = (uint32_t)rounded;
    return true;
}

static bool write_pcm16_chunk(FILE *file, const float *float_buf, size_t chunk) {
    uint8_t pcm_buf[AUDIO_BLOCK_SIZE * 2];
    for (size_t i = 0; i < chunk; ++i) {
        int16_t pcm = float_to_pcm16(float_buf[i]);
        write_u16_le(pcm_buf + i * 2, (uint16_t)pcm);
    }
    return fwrite(pcm_buf, 2, chunk, file) == chunk;
}

static bool render_oscillator_to_wav(Oscillator *osc, double duration_sec, const char *filepath) {
    uint32_t total_samples = 0;
    if (!compute_total_samples(osc->sample_rate, duration_sec, &total_samples)) {
        fprintf(stderr, "Error: la cantidad de muestras excede el limite permitido.\n");
        return false;
    }

    FILE *file = fopen(filepath, "wb");
    if (file == NULL) {
        fprintf(stderr, "Error: no se pudo crear el archivo '%s'. Verifique que exista la carpeta 'output/'.\n",
                filepath);
        return false;
    }

    uint32_t sr_u32 = (uint32_t)llround(osc->sample_rate);
    if (!write_wav_header(file, sr_u32, total_samples)) {
        fprintf(stderr, "Error: no se pudo escribir la cabecera WAV.\n");
        fclose(file);
        return false;
    }

    float float_buf[AUDIO_BLOCK_SIZE];
    uint32_t remaining = total_samples;

    while (remaining > 0) {
        size_t chunk = (remaining > AUDIO_BLOCK_SIZE) ? AUDIO_BLOCK_SIZE : (size_t)remaining;
        size_t generated = oscillator_process_block(osc, float_buf, chunk);
        if (generated != chunk) {
            fprintf(stderr, "Error: fallo al generar el bloque de audio.\n");
            fclose(file);
            return false;
        }

        if (!write_pcm16_chunk(file, float_buf, chunk)) {
            fprintf(stderr, "Error: fallo al escribir muestras en '%s'.\n", filepath);
            fclose(file);
            return false;
        }

        remaining -= (uint32_t)chunk;
    }

    if (fclose(file) != 0) {
        fprintf(stderr, "Error: no se pudo cerrar correctamente '%s'.\n", filepath);
        return false;
    }

    return true;
}

typedef struct {
    uint32_t sample_offset;
    bool is_note_on;
    int midi_note;
    float velocity;
} DemoMidiEvent;

static bool render_synth_demo_to_wav(Synth *synth, const char *filepath) {
    const double duration_sec = 4.0;
    uint32_t total_samples = 0;
    if (!compute_total_samples(synth->sample_rate, duration_sec, &total_samples)) {
        return false;
    }

    FILE *file = fopen(filepath, "wb");
    if (file == NULL) {
        fprintf(stderr, "Error: no se pudo crear el archivo '%s'. Verifique que exista la carpeta 'output/'.\n",
                filepath);
        return false;
    }

    uint32_t sr_u32 = (uint32_t)llround(synth->sample_rate);
    if (!write_wav_header(file, sr_u32, total_samples)) {
        fclose(file);
        return false;
    }

    /* Simple 4-chord chiptune progression: C4-E4-G4 -> F4-A4-C5 -> G4-B4-D5 -> C4-E4-G4-C5 */
    uint32_t sr = sr_u32;
    const DemoMidiEvent events[] = {
        {0u, true, 60, 0.8f}, {0u, true, 64, 0.7f}, {0u, true, 67, 0.7f},
        {sr * 8u / 10u, false, 60, 0.0f}, {sr * 8u / 10u, false, 64, 0.0f}, {sr * 8u / 10u, false, 67, 0.0f},

        {sr * 1u, true, 65, 0.8f}, {sr * 1u, true, 69, 0.7f}, {sr * 1u, true, 72, 0.7f},
        {sr * 18u / 10u, false, 65, 0.0f}, {sr * 18u / 10u, false, 69, 0.0f}, {sr * 18u / 10u, false, 72, 0.0f},

        {sr * 2u, true, 67, 0.8f}, {sr * 2u, true, 71, 0.7f}, {sr * 2u, true, 74, 0.7f},
        {sr * 28u / 10u, false, 67, 0.0f}, {sr * 28u / 10u, false, 71, 0.0f}, {sr * 28u / 10u, false, 74, 0.0f},

        {sr * 3u, true, 60, 0.8f}, {sr * 3u, true, 64, 0.7f}, {sr * 3u, true, 67, 0.7f}, {sr * 3u, true, 72, 0.8f},
        {sr * 36u / 10u, false, 60, 0.0f}, {sr * 36u / 10u, false, 64, 0.0f},
        {sr * 36u / 10u, false, 67, 0.0f}, {sr * 36u / 10u, false, 72, 0.0f},
    };
    const size_t num_events = sizeof(events) / sizeof(events[0]);
    size_t next_event = 0;

    float float_buf[AUDIO_BLOCK_SIZE];
    uint32_t pos = 0;

    while (pos < total_samples) {
        while (next_event < num_events && events[next_event].sample_offset <= pos) {
            if (events[next_event].is_note_on) {
                synth_note_on(synth, events[next_event].midi_note, events[next_event].velocity);
            } else {
                synth_note_off(synth, events[next_event].midi_note);
            }
            next_event++;
        }

        uint32_t remaining = total_samples - pos;
        size_t chunk = (remaining > AUDIO_BLOCK_SIZE) ? AUDIO_BLOCK_SIZE : (size_t)remaining;
        if (next_event < num_events) {
            uint32_t until_event = events[next_event].sample_offset - pos;
            if (until_event < chunk) {
                chunk = (size_t)until_event;
            }
        }

        if (synth_process_block(synth, float_buf, chunk) != chunk ||
            !write_pcm16_chunk(file, float_buf, chunk)) {
            fclose(file);
            return false;
        }

        pos += (uint32_t)chunk;
    }

    return fclose(file) == 0;
}

static bool read_line_trimmed(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        return false;
    }
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || isspace((unsigned char)buf[len - 1]))) {
        buf[--len] = '\0';
    }
    return true;
}

static bool prompt_int_range(const char *prompt, int min_val, int max_val, int *out_val, bool *out_eof) {
    char line[128];
    *out_eof = false;

    for (;;) {
        printf("%s", prompt);
        fflush(stdout);

        if (!read_line_trimmed(line, sizeof(line))) {
            *out_eof = true;
            return false;
        }

        if (line[0] == '\0') {
            printf("Entrada vacia. Ingrese un numero entre %d y %d.\n", min_val, max_val);
            continue;
        }

        errno = 0;
        char *endptr = NULL;
        long val = strtol(line, &endptr, 10);
        if (errno != 0 || endptr == line || *endptr != '\0' || val < min_val || val > max_val) {
            printf("Valor invalido. Ingrese un numero entre %d y %d.\n", min_val, max_val);
            continue;
        }

        *out_val = (int)val;
        return true;
    }
}

static bool prompt_double_range(const char *label, double default_val, double min_val, double max_val,
                                bool allow_equal_min, bool allow_equal_max, double *out_val, bool *out_eof) {
    char line[128];
    *out_eof = false;

    for (;;) {
        printf("%s [%.2f]: ", label, default_val);
        fflush(stdout);

        if (!read_line_trimmed(line, sizeof(line))) {
            *out_eof = true;
            return false;
        }

        if (line[0] == '\0') {
            *out_val = default_val;
            return true;
        }

        errno = 0;
        char *endptr = NULL;
        double val = strtod(line, &endptr);
        if (errno != 0 || endptr == line || *endptr != '\0' || !isfinite(val)) {
            printf("Valor invalido. Ingrese un numero valido.\n");
            continue;
        }

        bool min_ok = allow_equal_min ? (val >= min_val) : (val > min_val);
        bool max_ok = allow_equal_max ? (val <= max_val) : (val < max_val);
        if (!min_ok || !max_ok) {
            printf("Fuera de rango. Debe estar entre %.4g y %.4g.\n", min_val, max_val);
            continue;
        }

        *out_val = val;
        return true;
    }
}

static void print_menu(void) {
    printf("\n================================\n");
    printf("       CHIPTUNE SYNTH v0.2\n");
    printf("================================\n\n");
    printf("Seleccione una opcion:\n\n");
    printf("[1] Square Wave\n");
    printf("[2] Pulse Wave\n");
    printf("[3] Triangle Wave\n");
    printf("[4] Saw Wave\n");
    printf("[5] Noise\n");
    printf("[6] Polyphonic Synth Demo (ADSR + Acordes)\n\n");
    printf("[0] Salir\n\n");
}

static bool handle_poly_synth_demo(int *file_counter, bool *out_eof) {
    double sample_rate = DEFAULT_SAMPLE_RATE;
    int wave_choice = 1;
    double duty_cycle = DEFAULT_DUTY_CYCLE;
    double attack = 0.02;
    double decay = 0.15;
    double sustain = 0.65;
    double release = 0.25;
    double master_vol = 0.45;

    printf("\n--- Configuracion Polyphonic Synth Demo ---\n");
    printf("(Presione Enter para usar el valor predeterminado)\n\n");

    if (!prompt_double_range("Frecuencia de muestreo en Hz (8000 - 192000)", DEFAULT_SAMPLE_RATE,
                             MIN_SAMPLE_RATE, MAX_SAMPLE_RATE, true, true, &sample_rate, out_eof)) {
        return false;
    }

    printf("Forma de onda (1=Square, 2=Pulse, 3=Triangle, 4=Saw) ");
    if (!prompt_int_range("[1-4]: ", 1, 4, &wave_choice, out_eof)) {
        return false;
    }

    OscWaveform waveform = (OscWaveform)(wave_choice - 1);
    if (waveform == OSC_WAVE_PULSE) {
        if (!prompt_double_range("Ancho de pulso / Duty cycle (0.01 - 0.99)", DEFAULT_DUTY_CYCLE,
                                 0.01, 0.99, true, true, &duty_cycle, out_eof)) {
            return false;
        }
    }

    if (!prompt_double_range("Attack en segundos (0.0 - 5.0)", attack, 0.0, 5.0,
                             true, true, &attack, out_eof) ||
        !prompt_double_range("Decay en segundos (0.0 - 5.0)", decay, 0.0, 5.0,
                             true, true, &decay, out_eof) ||
        !prompt_double_range("Sustain nivel (0.0 - 1.0)", sustain, 0.0, 1.0,
                             true, true, &sustain, out_eof) ||
        !prompt_double_range("Release en segundos (0.0 - 5.0)", release, 0.0, 5.0,
                             true, true, &release, out_eof) ||
        !prompt_double_range("Volumen general (0.0 - 1.0)", master_vol, 0.0, 1.0,
                             true, true, &master_vol, out_eof)) {
        return false;
    }

    Synth synth;
    if (!synth_init(&synth, sample_rate) ||
        !synth_set_waveform(&synth, waveform) ||
        !synth_set_duty_cycle(&synth, duty_cycle) ||
        !synth_set_adsr(&synth, attack, decay, sustain, release) ||
        !synth_set_master_volume(&synth, (float)master_vol)) {
        fprintf(stderr, "Error: parametros invalidos al inicializar el sintetizador.\n");
        return true;
    }

    char filepath[256];
    snprintf(filepath, sizeof(filepath), "output/%02d_synth_%s_demo.wav",
             *file_counter, oscillator_waveform_name(waveform));

    if (render_synth_demo_to_wav(&synth, filepath)) {
        printf("\nArchivo WAV polifonico generado correctamente: %s\n", filepath);
        (*file_counter)++;
    }
    return true;
}

int main(void) {
    int file_counter = 1;

    for (;;) {
        print_menu();

        int option = 0;
        bool eof = false;
        if (!prompt_int_range("Opcion: ", 0, 6, &option, &eof)) {
            if (eof) {
                printf("\nSaliendo...\n");
            }
            break;
        }

        if (option == 0) {
            printf("Hasta luego!\n");
            break;
        }

        if (option == 6) {
            if (!handle_poly_synth_demo(&file_counter, &eof)) {
                if (eof) {
                    printf("\nSaliendo...\n");
                }
                break;
            }
            continue;
        }

        OscWaveform waveform = (OscWaveform)(option - 1);
        double sample_rate = DEFAULT_SAMPLE_RATE;
        double frequency = DEFAULT_FREQUENCY;
        double amplitude = DEFAULT_AMPLITUDE;
        double duration = DEFAULT_DURATION;
        double duty_cycle = DEFAULT_DUTY_CYCLE;

        printf("\n--- Configuracion (%s) ---\n", oscillator_waveform_name(waveform));
        printf("(Presione Enter para usar el valor predeterminado)\n\n");

        if (!prompt_double_range("Frecuencia de muestreo en Hz (8000 - 192000)", DEFAULT_SAMPLE_RATE,
                                 MIN_SAMPLE_RATE, MAX_SAMPLE_RATE, true, true, &sample_rate, &eof)) {
            break;
        }

        double max_freq = sample_rate * 0.5;
        if (!prompt_double_range("Frecuencia en Hz", DEFAULT_FREQUENCY, 0.0, max_freq,
                                 false, true, &frequency, &eof)) {
            break;
        }

        if (!prompt_double_range("Amplitud (0.0 - 1.0)", DEFAULT_AMPLITUDE, 0.0, 1.0,
                                 true, true, &amplitude, &eof)) {
            break;
        }

        if (!prompt_double_range("Duracion en segundos (0.01 - 3600)", DEFAULT_DURATION, 0.01, MAX_DURATION_SEC,
                                 true, true, &duration, &eof)) {
            break;
        }

        if (waveform == OSC_WAVE_PULSE) {
            if (!prompt_double_range("Ancho de pulso / Duty cycle (0.01 - 0.99)", DEFAULT_DUTY_CYCLE,
                                     0.01, 0.99, true, true, &duty_cycle, &eof)) {
                break;
            }
        }

        Oscillator osc;
        if (!oscillator_init(&osc, sample_rate) ||
            !oscillator_set_waveform(&osc, waveform) ||
            !oscillator_set_frequency(&osc, frequency) ||
            !oscillator_set_amplitude(&osc, amplitude) ||
            !oscillator_set_duty_cycle(&osc, duty_cycle)) {
            fprintf(stderr, "Error: parametros invalidos al inicializar el oscilador.\n");
            continue;
        }

        char filepath[256];
        if (waveform == OSC_WAVE_PULSE) {
            int dc_pct = (int)llround(duty_cycle * 100.0);
            snprintf(filepath, sizeof(filepath), "output/%02d_%s_%dHz_dc%d.wav",
                     file_counter, oscillator_waveform_name(waveform), (int)llround(frequency), dc_pct);
        } else if (waveform == OSC_WAVE_NOISE) {
            snprintf(filepath, sizeof(filepath), "output/%02d_%s.wav",
                     file_counter, oscillator_waveform_name(waveform));
        } else {
            snprintf(filepath, sizeof(filepath), "output/%02d_%s_%dHz.wav",
                     file_counter, oscillator_waveform_name(waveform), (int)llround(frequency));
        }

        if (render_oscillator_to_wav(&osc, duration, filepath)) {
            printf("\nArchivo WAV generado correctamente: %s\n", filepath);
            file_counter++;
        }
    }

    return 0;
}
