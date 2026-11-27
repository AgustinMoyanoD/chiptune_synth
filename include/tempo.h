#ifndef CHIPTUNE_TEMPO_H
#define CHIPTUNE_TEMPO_H

#include <math.h>
#include <stdbool.h>

/**
 * @brief Musical note subdivisions used for BPM-synchronized timing.
 */
typedef enum {
    TEMPO_DIV_1_32 = 0,
    TEMPO_DIV_1_16,
    TEMPO_DIV_1_8T,
    TEMPO_DIV_1_8,
    TEMPO_DIV_1_8D,
    TEMPO_DIV_1_4,
    TEMPO_DIV_1_2,
    TEMPO_DIV_1_1,
    TEMPO_DIV_COUNT
} TempoDivision;

static inline double tempo_clamp_bpm(double bpm) {
    if (!isfinite(bpm) || bpm <= 0.0) {
        return 120.0;
    }
    if (bpm < 20.0) {
        return 20.0;
    }
    if (bpm > 300.0) {
        return 300.0;
    }
    return bpm;
}

static inline double tempo_div_to_beats(TempoDivision div) {
    switch (div) {
        case TEMPO_DIV_1_32: return 0.125;
        case TEMPO_DIV_1_16: return 0.25;
        case TEMPO_DIV_1_8T: return 1.0 / 3.0;
        case TEMPO_DIV_1_8:  return 0.5;
        case TEMPO_DIV_1_8D: return 0.75;
        case TEMPO_DIV_1_4:  return 1.0;
        case TEMPO_DIV_1_2:  return 2.0;
        case TEMPO_DIV_1_1:  return 4.0;
        default:             return 1.0;
    }
}

static inline double tempo_div_to_seconds(double bpm, TempoDivision div) {
    double safe_bpm = tempo_clamp_bpm(bpm);
    return (60.0 / safe_bpm) * tempo_div_to_beats(div);
}

static inline const char *tempo_div_name(TempoDivision div) {
    switch (div) {
        case TEMPO_DIV_1_32: return "1/32";
        case TEMPO_DIV_1_16: return "1/16";
        case TEMPO_DIV_1_8T: return "1/8T";
        case TEMPO_DIV_1_8:  return "1/8";
        case TEMPO_DIV_1_8D: return "1/8.";
        case TEMPO_DIV_1_4:  return "1/4";
        case TEMPO_DIV_1_2:  return "1/2";
        case TEMPO_DIV_1_1:  return "1/1";
        default:             return "1/4";
    }
}

#endif /* CHIPTUNE_TEMPO_H */
