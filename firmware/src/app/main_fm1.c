/* SPDX-License-Identifier: GPL-3.0-only
 * Boot, audio ISR and main loop adapted from Felucca's main.c / audio.c, Copyright (C) 2026
 * Leo Kuroshita (@kurogedelic), Hugelton Instruments. */
/* n001se on the FM-1 (FiMba-1's, from FoMni's and X0X's): boot (WDT first, boot-loop guard, guards), LCD, input (TIMER5
 * 10 kHz), audio (ALNK0), USB; then the main loop: UI at ~60 frames/s, input polled in between. */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];

/* --------------------------------------------------------------- audio --- */
/* Felucca's 256-frame halves (5.8 ms): a hit played live wants the short latency */
#define HALF_FRAMES 256u                    /* I2S half buffer: 5.8 ms at 44.1 kHz */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define FS 44100u
#define REND_FRAMES 256u                    /* ne_render's frames per call */
#if FELUCCA_UAC
_Static_assert(REND_FRAMES == UA_HALF, "usb.c sizes the USB audio ring band for this block");
#endif
#include "../dsp/wild_stream.h"
static volatile uint8_t wild_rendering;
static uint8_t wild_started;
static uint32_t render_avg_q8, render_peak_pct, render_last_pct;
static uint32_t render_calls, render_blocks, ui_last_us, ui_peak_us;
static wild_stream wild_audio;                      /* (RAM: the pool keeps its 8 KB spare) */

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));

#define DBG_MAGIC 0x44424731u                       /* "DBG1": read with `fm1t memr` */
struct om_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots, stage;
    uint32_t crash_seen;                            /* the crash count already reported at a boot */
} om_dbg __attribute__((section(".noinit")));
static uint8_t safe_mode;                           /* two failed boots: no audio, USB on (safe_main) */

static uint32_t split_ticks(void) { return fm1_ticks(); }   /* Audio Load's split (ne_take_split) */

static void render_block(int32_t *o)                /* ALNK0: one half, measured */
{
    uint32_t t0 = fm1_ticks(), us, budget = HALF_FRAMES * 1000000u / FS;
    om_dbg.in_audio = 1;
#if FELUCCA_UAC
#if FELUCCA_UAC_STEMS
    if (usb_stems || ne_stem_buf)
        ne_stem_buf = uac_stems_clock(wild_audio.produced - wild_audio.consumed);
    else
#endif
    uac_render_start(ne_usb_audio);
#endif
    {
        uint32_t k;
        for (k = 0; k < HALF_FRAMES; k += REND_FRAMES) {
            if (!wild_consume(&wild_audio, o + 2u * k, master_q12))
                audio_xruns++;
#if FELUCCA_UAC
            if (!usb_stems)
                uac_tap(o + 2u * k, REND_FRAMES);   /* the USB audio input: the same master output */
#endif
        }
    }
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    om_dbg.cpu_q8 = (om_dbg.cpu_q8 * 15u + (us * 256u) / budget) / 16u;
    /* CPU display reports render IRQ load; output IRQ timing stays in om_dbg. */
    om_dbg.halves++;
    om_dbg.last_us = us;
    if (us > om_dbg.max_us)
        om_dbg.max_us = us;
    om_dbg.in_audio = 0;
}

/* Only the render IRQ owns the producer after startup priming. */
static int audio_service(void)
{
    uint32_t t0 = fm1_ticks(), ticks;
    int did;
    wild_rendering = 1;  /* USB MIDI polling defers; UAC still runs nested. */
    did = wild_produce(&wild_audio, ne_render);
    wild_rendering = 0;
    if (did) {
        ticks = fm1_ticks() - t0;
        wild_audio.last_ticks = ticks;
        if (ticks > wild_audio.peak_ticks) wild_audio.peak_ticks = ticks;
        render_last_pct = (ticks / FM1_TICKS_PER_US) * 100u / (WILD_QUANTUM * 1000000u / FS);
        if (render_last_pct > render_peak_pct) render_peak_pct = render_last_pct;
        render_avg_q8 = render_calls ? (render_avg_q8 * 31u + render_last_pct * 256u) / 32u : render_last_pct * 256u;
        ++render_calls;
        audio_cpu_pct = render_avg_q8 / 256u;
    }
    return did;
}

void fm1_render_irq(void)
{
    unsigned i;
    fm1_render_ack();
    if (!wild_started || !ne_render_available()) return;
    ++render_blocks;
    /* At most two DMA halves per activation: bounded work, no ISR spin-to-full. The second only after
     * a peak, to win the lead back (one a wake would only keep the deficit). */
    for (i = 0; i < 2u * WILD_FRAMES / WILD_QUANTUM; ++i)
        if (!audio_service()) break;
}
extern void isr_render(void);


void fm1_alnk0_irq(void)                            /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half();
        render_block(&abuf[half * HALF_WORDS]);
        fm1_render_request();
        fm1_audio_ack_half();
        if (fm1_audio_free_half() != half) {
            om_dbg.late++;                         /* the DMA moved on while we rendered */
            audio_xruns++;
        }
    }
}
extern void isr_alnk0(void);

static void audio_init(void)
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}

static void audio_silence(void)                     /* IRQs off (flash erase): the DMA would loop stale audio */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}

/* ------------------------------------------------------------ timer --- */
static uint8_t usb_due;
void fm1_timer5_irq(void)
{
    static uint32_t sub;
    fm1_timer5_ack();
    om_dbg.timer_irqs++;
    if (om_dbg.in_audio || wild_rendering)
        om_dbg.nested++;
    fm1_input_tick();
    /* 2 kHz: all USB SIE traffic lives here. This ISR now nests into the audio render (so the key
     * matrix keeps its rhythm, below); USB shares the MIDI queues with the audio ISR, so a poll that
     * falls inside the render waits for the first tick outside it, as it did before the nesting. */
#if FELUCCA_UAC_STEMS
    if (usb_stems && sub % 5u)
        uac_service();                              /* (the stems' packets: each tick; the polls below have the fifth) */
#endif
    if (sub % 5u == 0u) {
        usb_due = 1;
#if FELUCCA_UAC
        /* the USB audio stream cannot wait for the render (one packet per 1 ms frame, a render takes
         * up to ~11.6 ms): it runs nested too. It touches only EP4 (INDEX is set on every access) and
         * the consumer side of its ring, and usb_poll never runs nested, so the two never interleave */
        if (om_dbg.in_audio || wild_rendering)
            uac_service();
#endif
    }
    if (usb_due && !om_dbg.in_audio && !wild_rendering) {
        usb_due = 0;
        usb_poll();
#if OM_TRS
        uart_midi_poll();                           /* the TRS jack: same context, same queue */
#endif
    }
    if (++sub == 10u)
        sub = 0;
    {
        static uint32_t last, acc;
        uint32_t now = fm1_ticks();
        acc += now - last;
        last = now;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
}
extern void isr_timer5(void);

/* usb_retry without its wait: powered on without a cable, usb.c's retry resets the controller once a
 * second and waits 25 ms in the main loop, a halt of the screen and the keys each second on battery.
 * Here the reset's 25 ms pass between two calls. (usb.c stays as it is: the update loader builds it too,
 * byte for byte Felucca's.) */
static void usb_retry_soft(uint32_t now_ms)
{
#ifdef USB_RETRY_MS
#define t usb_retry_ms                              /* usb_host.c sets it back when the port is a device again */
#else
    static uint32_t t;
#endif
    static uint8_t resetting;
#if FELUCCA_USB_HOST
    if (uh.on) {
        resetting = 0;
        return;
    }
#endif
    if (usb.up || usb.detached) {
        resetting = 0;
        return;
    }
    if (!resetting) {
        if (now_ms - t < 1000u)
            return;
        t = now_ms;
        usb.retries++;
        fm1_usb_reset();
        resetting = 1;
        return;
    }
    if (now_ms - t < 25u)
        return;
    resetting = 0;                                  /* usb_start after its fm1_delay_ms(25) */
    usb.timeouts = 0;
    fm1_usb_attach(ep0buf);
    sie_wr(S_POWER, 0x60);
    sie_wr(S_INTRUSBE, 0x07);
    sie_wr(S_INTRTX1E, 0x01);
    sie_wr(S_INTRTX2E, 0);
    sie_wr(S_INTRRX1E, 0);
    sie_wr(S_INTRRX2E, 0);
    fm1_usb_ep_enable(0x1Fu);
    usb.up = usb.timeouts < 3u;
#ifdef USB_RETRY_MS
#undef t
#endif
}

/* ------------------------------------------------------------- boot --- */
#define BOOTGUARD_MAGIC 0x42475244u
struct bootguard_s bootguard __attribute__((section(".noinit")));   /* declared in main.c (ota_commit) */

static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, RGB(160, 0, 0));
    draw_text_box(0, 8, 240, &FONT_S, "Wild CRASH", C_WHITE, 1);
    hexs(b, c->vec);
    draw_text_box(10, 40, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->pc);
    draw_text_box(10, 60, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->emu);
    draw_text_box(10, 84, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->dbg);
    draw_text_box(10, 102, 220, &FONT_S, b, C_WHITE, 0);
    hexs(b, c->rets);
    draw_text_box(10, 120, 220, &FONT_S, b, C_WHITE, 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

static void enter_uboot(const char *why)
{
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 110, 240, &FONT_S, why, C_WHITE, 1);
    fm1_delay_ms(20);
    usb_detach();
    fm1_delay_ms(30);
    bootguard.pending = 0;                          /* intentional reset: not a failed boot */
    fm1_enter_uboot();
}

/* SAFE MODE: the firmware crashed (or hung) twice while starting. Nothing that makes sound runs: no audio,
 * no engine, no UI; USB is on, so the web installer (this firmware, or the stock one) and M-UPGRADE can
 * reach it. PLAY tries again. The chip's own update mode stays the last resort (fm1_cstart). */
static void safe_main(void)
{
    char b[24];
    uint32_t t0, play;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 18, 240, &FONT_B, "Wild SAFE MODE", C_HI, 1);
    draw_text_box(0, 52, 240, &FONT_S, "IT CRASHED TWICE", C_WHITE, 1);
    draw_text_box(0, 72, 240, &FONT_S, "WHILE STARTING.", C_WHITE, 1);
    draw_text_box(0, 102, 240, &FONT_S, "NO SOUND. USB IS ON:", C_WHITE, 1);
    draw_text_box(0, 122, 240, &FONT_S, "REINSTALL FROM THE", C_WHITE, 1);
    draw_text_box(0, 142, 240, &FONT_S, "WEB INSTALLER.", C_WHITE, 1);
    draw_text_box(0, 172, 240, &FONT_S, "PLAY: TRY AGAIN", C_HI, 1);
    if (fm1_crash.magic == FM1_CRASH_MAGIC) {
        b[0] = 'P';
        b[1] = 'C';
        b[2] = ' ';
        hexs(b + 3, fm1_crash.pc);
        draw_text_box(0, 208, 240, &FONT_S, b, C_GRAY, 1);
    }
    fm1_input_init();
    panel_init();
    usb_start();
    fm1_timer5_start(isr_timer5, 1);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    play = 1u << panel.btn[B_PLAY];
    t0 = fm1_ms;
    for (;;) {
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        if (bootguard.pending && fm1_ms - t0 > 10000u)
            bootguard.pending = 0;                  /* safe mode itself is up: not another failed boot */
        if ((fm1_in.buttons & play) && fm1_ms - t0 > 500u) {
            bootguard.failed = 0;                   /* try again, from scratch */
            bootguard.pending = 0;
            draw_text_box(0, 172, 240, &FONT_S, "STARTING...", C_HI, 1);
            usb_detach();
            fm1_delay_ms(30);
            fm1_reboot();
        }
        ota_service();
        if (usb.ota_req) {
            usb.ota_req = 0;
            if (flash_ok)
                ota_session();                      /* an install commits and resets; else back here */
        }
        if (usb.uboot_req)
            enter_uboot("UBOOT (USB)");
    }
}

static void splash(void)
{
    lcd_fill(0, 0, 240, 240, RGB(16, 16, 18));
    cv_begin(240, 84, RGB(16, 16, 18));
    do {
        int32_t w = text_w(&FONT_L, "Wild");
        cv_text((240 - w) / 2, 0, &FONT_L, "Wild", RGB(232, 232, 236));
        w = text_w(&FONT_S, "Generative buffered audio");
        cv_text((240 - w) / 2, 42, &FONT_S, "Generative buffered audio", RGB(229, 72, 77));
        w = text_w(&FONT_XS, OM_VERSION);              /* "DEV", or a release's "0.1.0 BETA" */
        cv_text((240 - w) / 2, 66, &FONT_XS, OM_VERSION, RGB(118, 118, 126));
    } while (cv_pass(0, 92));
    lcd_sync();
}

static void fm1_main(void)
{
    int32_t knob = 512 * 16;
    uint32_t last_frame = 0;
    {
        uint32_t f = irq_save();
        flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());   /* a known 1 MiB part, else RAM only */
        irq_restore(f);
        if (flash_ok)
            ota_boot_cleanup();
    }
    lcd_init();
    palette_set(1);
    splash();
    if (om_dbg.magic != DBG_MAGIC) {
        memset(&om_dbg, 0, sizeof om_dbg);
        om_dbg.magic = DBG_MAGIC;
    }
    if (safe_mode)
        safe_main();                                /* never returns */
    if (fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != om_dbg.crash_seen) {
        char b[16];                                 /* a crash since the last boot: say so, a moment */
        om_dbg.crash_seen = fm1_crash.count;
        b[0] = 'P';
        b[1] = 'C';
        b[2] = ' ';
        hexs(b + 3, fm1_crash.pc);
        draw_text_box(0, 176, 240, &FONT_S, "RESTARTED AFTER A CRASH", RGB(255, 80, 60), 1);
        draw_text_box(0, 196, 240, &FONT_S, b, C_GRAY, 1);
        fm1_wdt_feed();
        fm1_delay_ms(2500);
        fm1_wdt_feed();
    }
    om_dbg.boots++;
    om_dbg.max_us = 0;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    led_pos_init();
    ne_init();
    ne_set_clock(split_ticks);
    project_load();                                 /* defaults when nothing (or another format) is saved */
    project_apply();
#if FELUCCA_UAC_STEMS
    usb_stems = proj.g[G_USBAUDIO] == NE_USB_STEMS;
    ne_stem_out = uac_stems_put;
#endif
    usb_start();
#if OM_TRS
    uart_midi_init();                               /* before TIMER5: it read-modify-writes port H too */
#endif
    /* above ALNK0 (3): the key / encoder / LED matrix is scanned one column per tick and must keep
     * its rhythm through a render (X0X's finding: below the audio, turns lost steps and LEDs flickered) */
    fm1_timer5_start(isr_timer5, 4);
    /* ALNK vector is registered below before locking the vector region. */
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u)
        panel_setup();                              /* OCT- + OCT+ held at power-on */
    fm1_delay_ms(400);
    ui_init();
    while (audio_service()) fm1_wdt_feed();
    render_calls = render_avg_q8 = render_peak_pct = render_last_pct = 0;
    wild_audio.peak_ticks = 0;
    om_dbg.late = om_dbg.max_us = 0;
    {
        uint32_t flags = irq_save();
        fm1_render_ack();
        fm1_irq_attach(FM1_IRQ_SOFT0, isr_render, 2);
        audio_init();
        wild_started = 1;
        fm1_guard_lock_top();
        irq_restore(flags);
    }

    for (;;) {
        fm1_wdt_feed();
#if FELUCCA_USB_HOST
        usb_host_task(fm1_ms);                      /* the Fire's port (Setup): finds and keeps it; a device else */
#endif
#if FELUCCA_UAC_STEMS
        usb_stems_want(proj.g[G_USBAUDIO] == NE_USB_STEMS, fm1_ms);           /* Setup's USB row: the port as two channels, or as the stems */
#endif
        usb_retry_soft(fm1_ms);
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {
            int32_t a = fm1_adc_read(FM1_ADC_MASTER);
            if (a >= 0) {
                uint32_t k10;
                knob += (a * 16 - knob) / 8;
                k10 = (uint32_t)(knob / 16);
                master_q12 = (k10 * k10) >> 8;           /* 0 .. ~4096 */
            }
        }
        batt_poll();
        {   /* OCT- + OCT+ held 5 s: update mode (Felucca's, unchanged) */
            static uint32_t t0, shown;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (shown)
                    ui_say("UPDATE MODE", "CANCELLED");
                shown = 0;
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != shown) {
                    char d[4] = {(char)('0' + left), '.', '.', 0};
                    ui_say("UPDATE MODE IN", d);
                    shown = left;
                }
            } else if (fm1_ms - t0 > 5000u) {
                enter_uboot("UBOOT");
            }
        }
        ota_service();                              /* M-UPGRADE handshake (other SysEx is dropped) */
        if (usb.ota_req) {
            usb.ota_req = 0;
            ne_panic();
            if (flash_ok)
                ota_session();                      /* returns only if nothing was committed */
            ui_init();
        }
        if (usb.uboot_req)
            enter_uboot("UBOOT (USB)");
#if OM_CDC
        cdc_task();
#endif
        if (fm1_ms - last_frame >= 33u) {           /* ~30 frames/s; input remains polled between frames */
            last_frame = fm1_ms;
            om_dbg.ui_frames++;
            uint32_t ui_t0 = fm1_ticks();
            ui_frame();
            ui_last_us = (fm1_ticks() - ui_t0) / FM1_TICKS_PER_US;
            if (ui_last_us > ui_peak_us) ui_peak_us = ui_last_us;
        } else {
            ui_input_only();
        }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 4u) {                   /* safe mode failed too: the chip's own update mode */
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    p3 |= (bootguard.failed >= 2u) << 8;            /* two failed boots: safe mode (kept past the .bss clear) */
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    safe_mode = (uint8_t)(p3 >> 8);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}

void plat_audio_diag_read(plat_audio_diag *d)
{
    uint32_t flags = irq_save();
    d->render_now = render_last_pct; d->render_avg = render_avg_q8 / 256u;
    d->render_peak = render_peak_pct;
    d->irq_us = om_dbg.last_us; d->irq_peak_us = om_dbg.max_us;
    d->ui_us = ui_last_us; d->ui_peak_us = ui_peak_us;
    d->ready = wild_audio.written - wild_audio.read; d->slots = WILD_AHEAD;
    d->underruns = wild_audio.underruns; d->late = om_dbg.late;
    d->recoveries = wild_audio.recoveries; d->render_blocks = render_blocks;
    d->ram_used = (uint32_t)((uintptr_t)_bss_end - (uintptr_t)_data_start);
    d->ram_total = 88u * 1024u;                     /* app.ld's RAM (the DSP's code has its own) */
    {
        uint32_t t[NE_SPLITS], f = ne_take_split(t), i;
        uint32_t budget = f / 441u * 10000u + f % 441u * 10000u / 441u;   /* us the frames allow (no 64-bit divide) */
        for (i = 0; i < NE_SPLITS; ++i) {
            uint32_t us = t[i] / FM1_TICKS_PER_US;
            d->split[i] = budget && us < 40000000u ? us * 100u / budget : 0u;   /* (the first read after long: 0) */
        }
    }
    d->pool_used = (uint32_t)((uintptr_t)_pool_end - (uintptr_t)_pool_start);
    d->pool_total = 344064u; d->hardware = 1;
    irq_restore(flags);
}
