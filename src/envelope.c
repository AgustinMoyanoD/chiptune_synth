#include "envelope.h"

#include <math.h>
#include <stddef.h>

#define ENV_DEFAULT_ATTACK 0.01
#define ENV_DEFAULT_DECAY 0.10
#define ENV_DEFAULT_SUSTAIN 0.70
#define ENV_DEFAULT_RELEASE 0.20

static bool is_valid_nonneg(double v) {
    return isfinite(v) && v >= 0.0;
}

static bool is_valid_div(TempoDivision div) {
    return div >= TEMPO_DIV_1_32 && div < TEMPO_DIV_COUNT;
}

static double env_attack_sec(const Envelope *env) {
    return env->tempo_sync ? tempo_div_to_seconds(env->bpm, env->attack_div) : env->attack_sec;
}

static double env_decay_sec(const Envelope *env) {
    return env->tempo_sync ? tempo_div_to_seconds(env->bpm, env->decay_div) : env->decay_sec;
}

static double env_release_sec(const Envelope *env) {
    return env->tempo_sync ? tempo_div_to_seconds(env->bpm, env->release_div) : env->release_sec;
}

bool envelope_init(Envelope *env, double sample_rate) {
    if (env == NULL || !isfinite(sample_rate) || sample_rate <= 0.0) {
        return false;
    }

    env->sample_rate = sample_rate;
    env->attack_sec = ENV_DEFAULT_ATTACK;
    env->decay_sec = ENV_DEFAULT_DECAY;
    env->sustain_level = ENV_DEFAULT_SUSTAIN;
    env->release_sec = ENV_DEFAULT_RELEASE;

    env->tempo_sync = false;
    env->bpm = 120.0;
    env->attack_div = TEMPO_DIV_1_32;
    env->decay_div = TEMPO_DIV_1_8;
    env->release_div = TEMPO_DIV_1_4;

    env->stage = ENV_STAGE_IDLE;
    env->level = 0.0;
    env->release_start_level = 0.0;
    return true;
}

bool envelope_set_attack(Envelope *env, double attack_sec) {
    if (env == NULL || !is_valid_nonneg(attack_sec)) {
        return false;
    }
    env->attack_sec = attack_sec;
    return true;
}

bool envelope_set_decay(Envelope *env, double decay_sec) {
    if (env == NULL || !is_valid_nonneg(decay_sec)) {
        return false;
    }
    env->decay_sec = decay_sec;
    return true;
}

bool envelope_set_sustain(Envelope *env, double sustain_level) {
    if (env == NULL || !isfinite(sustain_level) || sustain_level < 0.0 || sustain_level > 1.0) {
        return false;
    }
    env->sustain_level = sustain_level;
    return true;
}

bool envelope_set_release(Envelope *env, double release_sec) {
    if (env == NULL || !is_valid_nonneg(release_sec)) {
        return false;
    }
    env->release_sec = release_sec;
    return true;
}

bool envelope_set_adsr(Envelope *env, double attack_sec, double decay_sec,
                       double sustain_level, double release_sec) {
    if (env == NULL || !is_valid_nonneg(attack_sec) || !is_valid_nonneg(decay_sec) ||
        !isfinite(sustain_level) || sustain_level < 0.0 || sustain_level > 1.0 ||
        !is_valid_nonneg(release_sec)) {
        return false;
    }

    env->attack_sec = attack_sec;
    env->decay_sec = decay_sec;
    env->sustain_level = sustain_level;
    env->release_sec = release_sec;
    return true;
}

bool envelope_set_bpm(Envelope *env, double bpm) {
    if (env == NULL || !isfinite(bpm) || bpm <= 0.0) {
        return false;
    }
    env->bpm = tempo_clamp_bpm(bpm);
    return true;
}

bool envelope_set_tempo_sync(Envelope *env, bool enabled, TempoDivision attack_div,
                             TempoDivision decay_div, TempoDivision release_div) {
    if (env == NULL || !is_valid_div(attack_div) || !is_valid_div(decay_div) ||
        !is_valid_div(release_div)) {
        return false;
    }
    env->tempo_sync = enabled;
    env->attack_div = attack_div;
    env->decay_div = decay_div;
    env->release_div = release_div;
    return true;
}

void envelope_note_on(Envelope *env) {
    if (env == NULL) {
        return;
    }

    double atk = env_attack_sec(env);
    double dec = env_decay_sec(env);
    if (atk <= 0.0) {
        env->level = 1.0;
        if (dec <= 0.0) {
            env->level = env->sustain_level;
            env->stage = ENV_STAGE_SUSTAIN;
        } else {
            env->stage = ENV_STAGE_DECAY;
        }
    } else {
        env->stage = ENV_STAGE_ATTACK;
    }
}

void envelope_note_off(Envelope *env) {
    if (env == NULL || env->stage == ENV_STAGE_IDLE) {
        return;
    }

    double rel = env_release_sec(env);
    if (rel <= 0.0 || env->level <= 0.0) {
        env->level = 0.0;
        env->stage = ENV_STAGE_IDLE;
    } else {
        env->release_start_level = env->level;
        env->stage = ENV_STAGE_RELEASE;
    }
}

void envelope_reset(Envelope *env) {
    if (env == NULL) {
        return;
    }
    env->stage = ENV_STAGE_IDLE;
    env->level = 0.0;
    env->release_start_level = 0.0;
}

float envelope_next_sample(Envelope *env) {
    if (env == NULL || env->sample_rate <= 0.0) {
        return 0.0f;
    }

    switch (env->stage) {
        case ENV_STAGE_IDLE:
            env->level = 0.0;
            break;

        case ENV_STAGE_ATTACK: {
            double atk = env_attack_sec(env);
            double step = (atk > 0.0) ? (1.0 / (atk * env->sample_rate)) : 1.0;
            env->level += step;
            if (env->level >= 1.0) {
                env->level = 1.0;
                if (env_decay_sec(env) <= 0.0) {
                    env->level = env->sustain_level;
                    env->stage = ENV_STAGE_SUSTAIN;
                } else {
                    env->stage = ENV_STAGE_DECAY;
                }
            }
            break;
        }

        case ENV_STAGE_DECAY: {
            double dec = env_decay_sec(env);
            double step = (dec > 0.0) ? ((1.0 - env->sustain_level) / (dec * env->sample_rate)) : 1.0;
            env->level -= step;
            if (env->level <= env->sustain_level) {
                env->level = env->sustain_level;
                env->stage = ENV_STAGE_SUSTAIN;
            }
            break;
        }

        case ENV_STAGE_SUSTAIN:
            env->level = env->sustain_level;
            break;

        case ENV_STAGE_RELEASE: {
            double rel = env_release_sec(env);
            double step = (rel > 0.0) ? (env->release_start_level / (rel * env->sample_rate)) : 1.0;
            env->level -= step;
            if (env->level <= 0.0) {
                env->level = 0.0;
                env->stage = ENV_STAGE_IDLE;
            }
            break;
        }

        default:
            env->level = 0.0;
            env->stage = ENV_STAGE_IDLE;
            break;
    }

    return (float)env->level;
}

bool envelope_is_active(const Envelope *env) {
    if (env == NULL) {
        return false;
    }
    return env->stage != ENV_STAGE_IDLE;
}
