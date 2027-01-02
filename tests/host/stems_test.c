/* SPDX-License-Identifier: GPL-3.0-only */
/* STEMS, the engine's side (n001se.h): the eight channels together are the mix, through everything that plays on
 * the whole of it (Chaos's glitches, LIVE's effect keys), each part is on its own channel and nowhere else, a
 * glitch is on the FX pair alone, and neither the Glue nor the standing filters are in the way. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n001se.h"

static float buf[NE_STEMS][NE_STEM_N];
static int32_t out[2 * NE_STEM_N];
static uint32_t blocks;
static double e[NE_STEMS], e_mix, e_err, e_side;
static float worst, peak[NE_STEMS];
static int fails;
static void got(uint32_t n) { blocks++; (void)n; }
static float ab(float x) { return x < 0 ? -x : x; }

static void clear(void)
{
    memset(e, 0, sizeof e);
    memset(peak, 0, sizeof peak);
    e_mix = e_err = e_side = 0;
    worst = 0;
}
/* seconds of it: each channel's energy, and the mix less their sum (both sides' mean: mono stems have no pan) */
static void play(float s)
{
    uint32_t b, n = (uint32_t)(s * 44100.0f / NE_STEM_N), i;
    int c;
    for (b = 0; b < n; b++) {
        ne_work();
        ne_render(out, NE_STEM_N, 4096);
        for (i = 0; i < NE_STEM_N; i++) {
            float m = 0.5f * ((float)out[2 * i] + (float)out[2 * i + 1]) / 8388607.0f, x = 0;
            for (c = 0; c < NE_STEMS; c++) {
                float y = buf[c][i];
                x += c >= NE_ST_T4L ? 0.5f * y : y;
                e[c] += y * y;
                if (ab(y) > peak[c]) peak[c] = ab(y);
            }
            e_side += (buf[NE_ST_T4L][i] - buf[NE_ST_T4R][i]) * (buf[NE_ST_T4L][i] - buf[NE_ST_T4R][i]);
            e_mix += m * m;
            e_err += (m - x) * (m - x);
            if (ab(m - x) > worst) worst = ab(m - x);
        }
    }
}
static void ok(int c, const char *what)
{
    printf("  %s %s\n", c ? "ok  " : "FAIL", what);
    fails += !c;
}
static int sums(void) { return e_mix > 1e-6 && e_err < e_mix * 1e-4; }   /* -40 dB: the soft clip, at a low level */
static void tell(const char *t)
{
    int c;
    printf("  %s: mix %.2e, off by %.1e (worst %.1e); channels", t, e_mix, e_err, worst);
    for (c = 0; c < NE_STEMS; c++) printf(" %.1e", e[c]);
    printf("\n");
}

int main(void)
{
    int t, f, c;
    ne_init();
    ne_stem_buf = buf;
    ne_stem_out = got;
    ne_set(G_USBAUDIO, NE_USB_STEMS);
    ne_set(G_LEVEL, 8);                                  /* low: the sum's clip is straight there */
    ne_set(G_GLUE, 90);
    ne_set(G_HICUT, 20);                                 /* (both off in this mode) */
    ne_set(G_CHAOS, 0);
    ne_set(G_REVERB, 60);
    ne_set(G_DELAY, 60);
    ne_tset(0, T_RLEVEL, 70);
    for (t = 0; t < NE_TRACKS; t++) ne_generate(t);
    ne_play(1);
    play(0.5f);
    clear();
    play(8.0f);
    tell("plain");
    ok(blocks > 0 && sums(), "the channels add up to the mix (Glue 90 and Hi Cut 20 set: not in it)");
    for (f = 0, c = 0; c < NE_ST_T4R; c++) f += e[c] > 1e-7;
    ok(f >= 4, "the parts are there");

    ne_set(G_CHAOS, 100);
    {
        uint32_t g = ne_glitches;
        clear();
        play(40.0f);
        tell("Chaos 100");
        ok(ne_glitches > g + 5 && sums(), "with Chaos's glitches too");
    }
    ne_tset(1, T_DRIFT, 0);                              /* Bypass: past Chaos's glitches, on a bus of its own */
    clear();
    play(40.0f);
    tell("Chaos, track 2 at Bypass");
    ok(sums(), "with a track that the glitches pass by");
    ne_tset(1, T_DRIFT, 1);
    ne_set(G_CHAOS, 0);
    play(4.0f);

    for (f = 0; f < NE_PFX; f++) {
        char w[80];
        double rest;
        clear();
        ne_perf(f, 1);
        play(2.0f);
        ne_perf(f, 0);
        play(2.0f);
        sprintf(w, "LIVE %s: in and out, the sum holds", ne_perf_name(f));
        tell(ne_perf_name(f));
        ok(sums(), w);
        if (f == NE_PF_GATE || f == NE_PF_ECHO || f == NE_PF_WASH)
            continue;
        ne_perf(f, 1);
        play(1.5f);
        clear();
        play(0.5f);
        for (rest = 0, c = 0; c < NE_ST_FXL; c++) rest += e[c];
        sprintf(w, "LIVE %s held: on the FX pair alone", ne_perf_name(f));
        ok(rest == 0.0 && (f == NE_PF_TAPE || e[NE_ST_FXL] > 0.0), w);
        ne_perf(f, 0);
        play(1.5f);
    }

    ne_set(G_REVERB, 0);
    ne_set(G_DELAY, 0);
    for (t = 0; t < 5; t++) {                            /* one part at a time */
        static const int8_t AT[5] = {NE_ST_T1, NE_ST_T2, NE_ST_T3, NE_ST_T4L, NE_ST_303};
        double own, other = 0;
        char w[80];
        for (c = 0; c < NE_TRACKS; c++) ne_tset(c, T_MUTE, c != t);
        ne_aset(A_MUTE, t != 4);
        play(6.0f);
        clear();
        play(6.0f);
        for (c = 0; c < NE_ST_FXL; c++)
            if (c != AT[t] && !(t == 3 && c == NE_ST_T4R)) other += e[c];
        own = e[AT[t]];
        sprintf(w, "part %d alone: on its channel only", t + 1);
        tell("solo");
        ok(own > 1e-7 && other < own * 1e-6, w);
    }
    /* Gen on track 4: both its sides, as in the mix */
    for (c = 0; c < NE_TRACKS; c++) ne_tset(c, T_MUTE, c != 3);
    ne_aset(A_MUTE, 1);
    ne_tset(3, T_KIND, NFM_KIND_GEN);
    ne_new_sound(3, NFM_KIND_GEN);
    ne_generate(3);
    play(4.0f);
    clear();
    play(8.0f);
    tell("Gen");
    printf("  Gen's sides apart: %.1e\n", e_side);
    ok(sums() && e[NE_ST_T4L] > 1e-6 && e[NE_ST_T4R] > 1e-6 && e_side > 0.01 * e[NE_ST_T4L], "Gen on track 4: in stereo on 5-6");
    /* as loud as it gets: the 6 dB of room in the 16 bits (usb.c) is enough */
    ne_set(G_LEVEL, 100);
    ne_aset(A_MUTE, 0);
    for (c = 0; c < NE_TRACKS; c++) ne_tset(c, T_MUTE, 0), ne_tset(c, T_DRIVE, 100);
    clear();
    play(20.0f);
    printf("  peaks at full level:");
    for (f = 1, c = 0; c < NE_STEMS; c++) printf(" %.2f", peak[c]), f &= peak[c] < 2.0f;
    printf("\n");
    ok(f, "no channel clips at full level");
    ne_set(G_LEVEL, 5);
    ne_set(G_OVERLAP, 15);
    ne_set(G_TEMPO, 200);
    for (t = 0; t < NE_TRACKS; ++t) {
        ne_new_sound(t, NFM_KIND_RIDE);
        ne_tset(t, T_EVOLVE, 0);
        ne_tset(t, T_BARS, 1);
        for (int i = 0; i < 16; ++i) ne_step(t, i, 1, 120, 0);
    }
    ne_tset(1, T_DRIFT, 0);
    play(3.0f);
    clear();
    uint32_t reused = ne_fm()->tails_reused;
    play(3.0f);
    ok(ne_fm()->tails_reused > reused && sums(), "overlapping voices and tail releases sum to the stereo mix");
    puts(fails ? "stems: FAILED" : "stems: ok");
    return fails != 0;
}
