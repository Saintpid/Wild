/* SPDX-License-Identifier: GPL-3.0-only */
/* Single core: render-IRQ producer, higher-priority DMA consumer. Publish only complete
 * blocks. The consumer never touches the producer's uncommitted slot. */
#ifndef WILD_STREAM_H
#define WILD_STREAM_H
#include <stdint.h>
#define WILD_FRAMES 256u
#define WILD_AHEAD 3u    /* blocks rendered ahead at most, 17.4 ms: a render's peaks (several hits at once) are swallowed */
#define WILD_QUANTUM 64u
#define WILD_FENCE() __asm__ volatile("" ::: "memory")
typedef void (*wild_renderer)(int32_t *, uint32_t, uint32_t);
typedef struct {
    int32_t pcm[WILD_AHEAD][WILD_FRAMES * 2u];
    /* Each IRQ owns one cursor. The publication counters can wrap independently
     * of the three slots (2^32 is not a multiple of three). */
    uint8_t push, pop;
    volatile uint32_t written, read;
    uint32_t partial;
    volatile uint32_t produced, consumed, underruns, recoveries;
    volatile uint32_t last_ticks, peak_ticks;
    int32_t last[2];
    uint32_t gain, recovering;
} wild_stream;

/* One bounded quantum, with all synth state owned by the renderer. */
static inline int wild_produce(wild_stream *s, wild_renderer render)
{
    uint32_t w = s->written;
    if (w - s->read >= WILD_AHEAD) return 0;
    WILD_FENCE();
    render(s->pcm[s->push] + 2u * s->partial, WILD_QUANTUM, 4096u);
    s->partial += WILD_QUANTUM;
    s->produced += WILD_QUANTUM;
    if (s->partial == WILD_FRAMES) {
        s->partial = 0;
        if (++s->push == WILD_AHEAD) s->push = 0;
        WILD_FENCE();
        s->written = w + 1u;
    }
    return 1;
}

/* Exactly one DMA half. No synthesis, allocation, locks or waiting. */
static inline int wild_consume(wild_stream *s, int32_t *out, uint32_t gain)
{
    uint32_t r = s->read, i, c;
    int available = r != s->written;
    WILD_FENCE();
    if (gain > 4096u) gain = 4096u;
    if (!available) {
        ++s->underruns;
        for (i = 0; i < WILD_FRAMES; ++i)
            for (c = 0; c < 2u; ++c)
                out[2u*i+c] = i < 64u ? (int32_t)((int64_t)s->last[c] * (63u-i) / 64) : 0;
        s->last[0] = s->last[1] = 0;
        s->recovering = 1;
        return 0;
    }
    if (s->recovering) ++s->recoveries;
    const int32_t *pcm = s->pcm[s->pop];
    if (!s->recovering && gain == s->gain) {
        /* No ramp. At unity a copy is exact, otherwise keep the same Q12 rounding. */
        if (gain == 4096u)
            for (i = 0; i < 2u*WILD_FRAMES; ++i) out[i] = pcm[i];
        else
            for (i = 0; i < 2u*WILD_FRAMES; ++i) out[i] = (int32_t)((int64_t)pcm[i] * gain / 4096);
    } else for (i = 0; i < WILD_FRAMES; ++i) {
        /* A master change ramps across this half, independent of lookahead. */
        int32_t g = (int32_t)s->gain + ((int32_t)gain - (int32_t)s->gain) * (int32_t)(i+1u) / (int32_t)WILD_FRAMES;
        for (c = 0; c < 2u; ++c) {
            int32_t v = (int32_t)((int64_t)pcm[2u*i+c] * g / 4096);
            if (s->recovering && i < 64u) v = (int32_t)((int64_t)v * (i+1u) / 64);
            out[2u*i+c] = v;
        }
    }
    s->last[0] = out[2u*WILD_FRAMES-2u];
    s->last[1] = out[2u*WILD_FRAMES-1u];
    if (++s->pop == WILD_AHEAD) s->pop = 0;
    s->gain = gain;
    s->recovering = 0;
    s->consumed += WILD_FRAMES;
    WILD_FENCE();
    s->read = r + 1u;
    return 1;
}
#endif
