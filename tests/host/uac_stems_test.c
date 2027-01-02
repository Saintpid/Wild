/* SPDX-License-Identifier: GPL-3.0-only */
/* STEMS, the USB side (usb.c, FELUCCA_UAC_STEMS): a model of the FM-1's render (64-frame blocks, up to three DAC
 * halves ahead, late at times), its DAC clock and the host's. Each channel carries a count of its own; the host must
 * get every frame, in order, on its channel, with no gap, whatever the clocks. Then the descriptors, and the port
 * changing between the two devices. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define FELUCCA_UAC 1
#define FELUCCA_UAC_STEMS 1
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#include "usb.c"

static int fails;
static void ok(int c, const char *w) { printf("  %s %s\n", c ? "ok  " : "FAIL", w); fails += !c; }

/* frame f on channel c, as the engine has it (float) and as it must arrive */
static int16_t val(uint32_t f, uint32_t c) { return (int16_t)((f * 7u + c * 4001u) % 30000u - 15000u); }

static void stream(double dac_hz, double late, const char *what)
{
    double t_dac = 0, t_usb = 0.0003, t_render = 0, T = 30.0;
    uint32_t made = 768u, taken = 0, next = 0, bad = 0, got = 0, started = 0, under0 = 0, over0 = 0;
    uint32_t fmin = 9999, fmax = 0, sizes[64] = {0}, seed = 1, xruns = 0;
    float (*m)[US_BLK] = 0;
    memset(&uac, 0, sizeof uac);
    memset(&us, 0, sizeof us);
    memset(&usb, 0, sizeof usb);
    usb_stems = 1;
    ua_w = ua_r = 12345u;
    usb.config = 1;
    uac.alt = 1;
    uac.flowing = 1;
    while (t_usb < T) {
        if (t_render <= t_dac && t_render <= t_usb) {    /* a block, if there is room ahead */
            if (made - taken + 64u <= 768u) {
                if (m) {
                    uint32_t i, c;
                    for (i = 0; i < 64u; i++)
                        for (c = 0; c < US_NCH; c++)
                            m[c][i] = (float)val(made + i, c) / 16384.0f;
                    uac_stems_put(64u);
                }
                made += 64u;
                seed = seed * 1103515245u + 12345u;      /* 60 % of its time as a rule, now and then far more */
                t_render += 64.0 / 44100.0 * ((seed >> 16) % 100u < 2u ? late : 0.6);
            } else {
                t_render = t_dac + 1e-9;                 /* (it waits for the next half) */
            }
        } else if (t_dac <= t_usb) {
            m = uac_stems_clock(made - taken);
            if (made - taken >= 256u)
                taken += 256u;
            else
                xruns++;
            t_dac += 256.0 / dac_hz;
        } else {
            uint32_t d[US_PKW + 8], n, i, c;
            n = us_packet(d);
            sizes[n]++;
            if (t_usb > 2.0 && !under0 && !over0)
                under0 = uac.underruns + 1u, over0 = uac.overruns + 1u;
            if (uac.go && t_usb > 2.0) {
                uint32_t fill = ua_w - ua_r;
                if (fill < fmin) fmin = fill;
                if (fill > fmax) fmax = fill;
            }
            for (i = 0; i < n; i++) {
                int16_t *s = (int16_t *)&d[4u * i];
                if (!started) {
                    if (!s[0] && !s[1])
                        continue;
                    for (next = 0; next < 30000u && !(val(next, 0) == s[0] && val(next, 1) == s[1]); next++)
                        ;
                    started = 1;
                }
                for (c = 0; c < US_NCH; c++)
                    if (abs(s[c] - val(next, c)) > 1)
                        bad++;
                next++;
                got++;
            }
            t_usb += 0.001;
        }
    }
    printf("  DAC %.0f Hz, late x %.0f: %u frames, %u wrong, fill %u..%u of %u, behind the DAC %d, packets of 43..46: %u %u %u %u,"
           " short %u, full %u, DAC xruns %u\n", dac_hz, late, got, bad, fmin, fmax, US_N, us.off / 16, sizes[43], sizes[44],
           sizes[45], sizes[46], uac.underruns + 1u - under0, uac.overruns + 1u - over0, xruns);
    ok(started && !bad && got > 44000u * 27u && uac.underruns + 1u == under0 && uac.overruns + 1u == over0 && !xruns &&
       abs(us.off / 16 - US_MID) < 24, what);
}

static void descriptors(void)
{
    const uint8_t *d, *c;
    uint16_t l;
    uint32_t i, n = 0, ifs = 0, maxp = 0, nch = 0, ac = 0, actot = 0;
    usb_stems = 1;
    ok(get_desc(0x0100, &d, &l) && l == 18 && d[10] == 3 && d[12] != DEV_DESC[12], "a product id and a version of its own");
    ok(get_desc(0x0200, &c, &l) && (c[2] | c[3] << 8) == l, "the configuration's length");
    for (i = 0; i < l; i += c[i], n++) {
        if (!c[i]) break;
        if (c[i + 1] == 4 && c[i + 3] == 0) ifs++;
        if (c[i + 1] == 4) ac = c[i + 2] == 0;
        if (c[i + 1] == 0x24 && ac && c[i + 2] == 1) actot = c[i + 5] | c[i + 6] << 8;
        if (c[i + 1] == 0x24 && ac) ac += c[i];
        if (c[i + 1] == 5 && c[i + 2] == 0x84) maxp = c[i + 4] | c[i + 5] << 8;
        if (c[i + 1] == 0x24 && c[i + 2] == 2 && c[i] == 11) nch = c[i + 4];
    }
    ok(i == l && ifs == c[4], "its parts add up");
    ok(nch == 8 && maxp == 736 && actot == 31, "eight channels, 736 bytes a packet");
    ok(get_desc(0x0302, &d, &l) && l == d[0] && memcmp(d + 2, "W\0i\0l\0d\0 \0F\0M\0-\0" "1\0", 18) == 0, "the name still says FM-1");
    for (i = 4; i < 12; i++)
        if (!get_desc(0x0300 + i, &d, &l) || l != d[0] || l < 8 || d[1] != 3) break;
    ok(i == 12 && !get_desc(0x030C, &d, &l), "eight channel names, no ninth");
    usb_stems = 0;
    ok(get_desc(0x0100, &d, &l) && d == DEV_DESC && get_desc(0x0200, &d, &l) && d == CFG_DESC && !get_desc(0x0304, &d, &l),
       "the two-channel device as it was");
}

int main(void)
{
    stream(44145.0, 2.0, "every frame on its channel, the FM-1 fast");
    stream(44100.0, 2.0, "...on the same clock");
    stream(44060.0, 2.0, "...the FM-1 slow");
    stream(44145.0, 4.0, "...with the render late at times");
    descriptors();
    puts(fails ? "uac stems: FAILED" : "uac stems: ok");
    return fails != 0;
}
