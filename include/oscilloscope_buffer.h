#ifndef CHIPTUNE_OSCILLOSCOPE_BUFFER_H
#define CHIPTUNE_OSCILLOSCOPE_BUFFER_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OSC_SCOPE_CAPACITY 2048u
#define OSC_SCOPE_MASK (OSC_SCOPE_CAPACITY - 1u)

/**
 * @brief Lock-free SPSC ring buffer for audio-to-UI oscilloscope capture.
 */
typedef struct {
    float samples[OSC_SCOPE_CAPACITY];
    atomic_uint write_pos;
} OscScopeBuffer;

static inline void osc_buffer_init(OscScopeBuffer *rb) {
    if (rb == NULL) {
        return;
    }
    for (size_t i = 0; i < OSC_SCOPE_CAPACITY; ++i) {
        rb->samples[i] = 0.0f;
    }
    atomic_store_explicit(&rb->write_pos, 0u, memory_order_relaxed);
}

static inline void osc_buffer_push(OscScopeBuffer *rb, const float *data, size_t count) {
    if (rb == NULL || data == NULL || count == 0u) {
        return;
    }
    unsigned int w = atomic_load_explicit(&rb->write_pos, memory_order_relaxed);
    for (size_t i = 0; i < count; ++i) {
        rb->samples[w & OSC_SCOPE_MASK] = data[i];
        w++;
    }
    atomic_store_explicit(&rb->write_pos, w, memory_order_release);
}

static inline void osc_buffer_read_latest(const OscScopeBuffer *rb, float *out, size_t count) {
    if (rb == NULL || out == NULL || count == 0u) {
        return;
    }
    if (count > OSC_SCOPE_CAPACITY) {
        count = OSC_SCOPE_CAPACITY;
    }
    unsigned int w = atomic_load_explicit(&rb->write_pos, memory_order_acquire);
    unsigned int start = w - (unsigned int)count;
    for (size_t i = 0; i < count; ++i) {
        out[i] = rb->samples[(start + (unsigned int)i) & OSC_SCOPE_MASK];
    }
}

/* ---------------- Lock-free UI -> Audio Parameter Queue ---------------- */

#define UI_PARAM_QUEUE_CAP 64u
#define UI_PARAM_QUEUE_MASK (UI_PARAM_QUEUE_CAP - 1u)

typedef struct {
    uint32_t param_id;
    double value;
} UiParamChange;

typedef struct {
    UiParamChange items[UI_PARAM_QUEUE_CAP];
    atomic_uint head;
    atomic_uint tail;
} UiParamQueue;

static inline void ui_param_queue_init(UiParamQueue *q) {
    atomic_store_explicit(&q->head, 0u, memory_order_relaxed);
    atomic_store_explicit(&q->tail, 0u, memory_order_relaxed);
}

static inline bool ui_param_queue_push(UiParamQueue *q, uint32_t param_id, double value) {
    unsigned int tail = atomic_load_explicit(&q->tail, memory_order_relaxed);
    unsigned int head = atomic_load_explicit(&q->head, memory_order_acquire);
    if ((tail - head) >= UI_PARAM_QUEUE_CAP) {
        return false;
    }
    q->items[tail & UI_PARAM_QUEUE_MASK].param_id = param_id;
    q->items[tail & UI_PARAM_QUEUE_MASK].value = value;
    atomic_store_explicit(&q->tail, tail + 1u, memory_order_release);
    return true;
}

static inline bool ui_param_queue_pop(UiParamQueue *q, UiParamChange *out) {
    unsigned int head = atomic_load_explicit(&q->head, memory_order_relaxed);
    unsigned int tail = atomic_load_explicit(&q->tail, memory_order_acquire);
    if (head == tail) {
        return false;
    }
    *out = q->items[head & UI_PARAM_QUEUE_MASK];
    atomic_store_explicit(&q->head, head + 1u, memory_order_release);
    return true;
}

#endif /* CHIPTUNE_OSCILLOSCOPE_BUFFER_H */
