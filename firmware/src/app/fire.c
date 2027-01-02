/* SPDX-License-Identifier: GPL-3.0-only */
/* An AKAI Fire on the USB port (Setup: USB = Fire; the FM-1 the host, the Fire on a powered hub). Part of ui.c's unity
 * build, after its helpers: the Fire works the FM-1's own controls, so what it does the panel does too.
 *
 *   pads           4 rows x 16: a row is a track (tracks 1-4, or 2-5 with the 303 at the bottom: PATTERN UP / DOWN),
 *                  a pad that track's step of the bar shown, as a white key: on (strong), a tap on a lit one takes
 *                  it down (strong, soft, off; the 303: accent, plain, off), held its KNOBs edit it. The row's track
 *                  becomes the selected one
 *   SOLO 1-4       the row's track muted / on (as black 5-9)
 *   4 knobs        KNOB 1-4 of the page shown; SELECT turned: SELECT (a step held: its pitch), pushed: the next page
 *   GRID < >       the bar shown (black 1 / 2); SHIFT + either: follow the playhead; ALT + < >: undo / redo
 *   PATTERN        a new pattern for the selected track (ALT: a new sound)
 *   BROWSER held   + a pad of the top row, 1-8: that bank (as SEL + a white key)
 *   PLAY STOP REC  as PLAY, stop, REC
 *
 * The lights follow Wild: a pad lit in its track's colour (bright strong, dim soft), the playhead's column white, a
 * muted track's row faint; the row LEDs green (red: muted, bright: the selected track); PLAY green while playing.
 * Pads go as SysEx (F0 47 7F 43 65 len pad r g b .. F7), only those that changed, as many as the MIDI ring has room
 * for. The protocol after SEGGER's "Decoding the Akai Fire MIDI implementation" (parts 1-3); not tried on a Fire yet.
 * Another USB-MIDI controller on the port plays as MIDI in (midi_pkt). */
#define FIRE_PADS 64
enum { FB_KNOBMODE = 0x1A, FB_PATUP = 0x1F, FB_PATDN = 0x20, FB_BROWSER = 0x21, FB_GRIDL = 0x22, FB_GRIDR = 0x23,
       FB_SOLO1 = 0x24, FB_ROWLED1 = 0x28, FB_STEP = 0x2C, FB_SHIFT = 0x30, FB_ALT = 0x31, FB_PATTERN = 0x32,
       FB_PLAY = 0x33, FB_STOP = 0x34, FB_REC = 0x35, FB_SELPUSH = 0x19, FB_PAD0 = 0x36, FB_KNOB1 = 0x10,
       FB_SELTURN = 0x76 };
#define FIRE_BTN_LEDS 20               /* the button LEDs it sets (fire_btn_led's order) */
static struct {
    uint8_t stems;                     /* ...as the stems' device (said on the screen; usb.c switches it) */
    uint8_t want;                      /* Setup asks for the port (G_USBAUDIO == NE_USB_FIRE) */
    uint8_t state;                     /* plat_usb_host_state, as last seen */
    uint8_t is_fire;                   /* the device running is a Fire (its name) */
    uint8_t is_lp;                     /* ... a Launchpad (launchpad.c) */
    uint8_t row0;                      /* the track on the top row: 0 or 1 */
    uint8_t shift, alt, browser;       /* held */
    int8_t pad_down[4];                /* the column held on each row, -1 none */
    uint8_t btn_sent[FIRE_BTN_LEDS];   /* 0xFF: not yet */
    uint32_t led_t;
} fire = {.pad_down = {-1, -1, -1, -1}};
static uint32_t fire_sent[FIRE_PADS];              /* the pads: r << 16 | g << 8 | b sent, 0xFFFFFFFF not yet */

/* the tracks' colours as the screen has them (TRACK_COL), 0..127 a channel */
static const uint8_t FIRE_COL[UI_TRACKS][3] = {{127, 50, 16}, {30, 90, 127}, {120, 100, 20}, {80, 55, 127},
                                               {40, 110, 45}};

static int fire_row_track(int r) { return fire.row0 + r; }

static int fire_name_is_fire(const char *n)          /* "FL STUDIO FIRE" */
{
    int i;
    for (i = 0; n[i]; i++)
        if ((n[i] == 'F' || n[i] == 'f') && (n[i + 1] == 'I' || n[i + 1] == 'i') &&
            (n[i + 2] == 'R' || n[i + 2] == 'r') && (n[i + 3] == 'E' || n[i + 3] == 'e'))
            return 1;
    return 0;
}

static void fire_cc(uint32_t cc, uint32_t v) { plat_midi_out(0x0Bu | 0xB0u << 8 | (cc & 0x7Fu) << 16 | (v & 0x7Fu) << 24); }

/* a pad's colour now */
static uint32_t fire_pad_rgb(int r, int c)
{
    int t = fire_row_track(r), bar = tbar(t), b, s, on, strong, head;
    uint32_t cr, cg, cb, k;
    if (c >= bar)
        return 0;                                    /* (triplets: 12 a bar) */
    if (ui.bar_lock)
        b = ui.view_bar;
    else
        b = play_bar(t) >= 0 ? play_bar(t) : ui.view_bar;
    s = b * bar + c;
    if (s >= tlen(t))
        return 0;
    on = step_on(t, s);
    strong = t == NE_ACID ? (ne_acid()->step[s].flags & NACID_ACCENT) != 0
                          : on && trk(t)->step[s].vel > NSEQ_VEL_SPLIT;
    head = play_step(t) == s;
    k = !on ? 0u : strong ? 8u : 3u;                 /* eighths of the colour */
    if (tmuted(t) && on)
        k = 1u;
    cr = FIRE_COL[t][0] * k / 8u;
    cg = FIRE_COL[t][1] * k / 8u;
    cb = FIRE_COL[t][2] * k / 8u;
    if (head) {                                      /* the playhead: white over it */
        uint32_t w = on ? 70u : 18u;
        cr = cr + w > 127u ? 127u : cr + w;
        cg = cg + w > 127u ? 127u : cg + w;
        cb = cb + w > 127u ? 127u : cb + w;
    } else if (!on && t == ui.track && !(c & 3)) {
        cr = cg = cb = 4u;                           /* the selected track's quarters, faint */
    }
    return cr << 16 | cg << 8 | cb;
}

/* the button LEDs: [i] = {cc, value} now */
static void fire_btn_led(uint8_t out[FIRE_BTN_LEDS][2])
{
    int r, n = 0, t = ui.track;
    for (r = 0; r < 4; r++) {                        /* the row LEDs: 1 dull red, 2 dull green, 3 high red, 4 high green */
        int rt = fire_row_track(r), sel = rt == t;
        out[n][0] = (uint8_t)(FB_ROWLED1 + r);
        out[n++][1] = (uint8_t)(tmuted(rt) ? (sel ? 3 : 1) : (sel ? 4 : 2));
    }
    for (r = 0; r < 4; r++) {                        /* SOLO: dull green, off when muted */
        out[n][0] = (uint8_t)(FB_SOLO1 + r);
        out[n++][1] = (uint8_t)(tmuted(fire_row_track(r)) ? 0 : 1);
    }
    out[n][0] = FB_PLAY, out[n++][1] = (uint8_t)(playing() ? 4 : 1);   /* high green / dull yellow */
    out[n][0] = FB_STOP, out[n++][1] = (uint8_t)(playing() ? 1 : 2);
    out[n][0] = FB_REC, out[n++][1] = (uint8_t)(ui.rec ? 2 : 1);
    out[n][0] = FB_PATUP, out[n++][1] = (uint8_t)(fire.row0 ? 1 : 0);
    out[n][0] = FB_PATDN, out[n++][1] = (uint8_t)(fire.row0 ? 0 : 1);
    out[n][0] = FB_GRIDL, out[n++][1] = (uint8_t)(shown_bar() > 0 ? 1 : 0);
    out[n][0] = FB_GRIDR, out[n++][1] = (uint8_t)(shown_bar() + 1 < track_bars(t) ? 1 : 0);
    out[n][0] = FB_PATTERN, out[n++][1] = 1;
    out[n][0] = FB_BROWSER, out[n++][1] = (uint8_t)(fire.browser ? 2 : 1);
    out[n][0] = FB_SHIFT, out[n++][1] = (uint8_t)(fire.shift ? 2 : 0);
    out[n][0] = FB_ALT, out[n++][1] = (uint8_t)(fire.alt ? 2 : 0);
    out[n][0] = FB_STEP, out[n++][1] = 3;            /* (Wild's: high yellow) */
}

/* the lights that changed, as far as the MIDI ring has room (a pad SysEx of k pads: 8 + 4k bytes, 3 a packet) */
static void fire_lights(void)
{
    uint8_t want[FIRE_BTN_LEDS][2], buf[8 + 4 * FIRE_PADS];
    int i, n = 0, k = 0, room = plat_midi_out_room() - 4, len;
    if ((int32_t)(plat_ms() - fire.led_t) < 15)
        return;                                      /* ~60 Hz */
    fire.led_t = plat_ms();
    fire_btn_led(want);
    for (i = 0; i < FIRE_BTN_LEDS && room > 0; i++)
        if (fire.btn_sent[i] != want[i][1]) {
            fire_cc(want[i][0], want[i][1]);
            fire.btn_sent[i] = want[i][1];
            room--;
        }
    buf[n++] = 0xF0, buf[n++] = 0x47, buf[n++] = 0x7F, buf[n++] = 0x43, buf[n++] = 0x65;
    n += 2;                                          /* (the length, below) */
    for (i = 0; i < FIRE_PADS && (n + 5 + 2) / 3 <= room; i++) {
        uint32_t c = fire_pad_rgb(i / 16, i % 16);
        if (c == fire_sent[i])
            continue;
        buf[n++] = (uint8_t)i;
        buf[n++] = (uint8_t)(c >> 16);
        buf[n++] = (uint8_t)(c >> 8 & 0x7Fu);
        buf[n++] = (uint8_t)(c & 0x7Fu);
        fire_sent[i] = c;
        k++;
    }
    if (!k)
        return;
    len = 4 * k;
    buf[5] = (uint8_t)(len >> 7);
    buf[6] = (uint8_t)(len & 0x7F);
    buf[n++] = 0xF7;
    for (i = 0; i < n; i += 3) {                     /* USB-MIDI: CIN 4 three bytes on, 5 / 6 / 7 the last 1 / 2 / 3 */
        int left = n - i;
        uint32_t cin = left > 3 ? 4u : left == 1 ? 5u : left == 2 ? 6u : 7u, p = cin;
        p |= (uint32_t)buf[i] << 8;
        if (left > 1) p |= (uint32_t)buf[i + 1] << 16;
        if (left > 2) p |= (uint32_t)buf[i + 2] << 24;
        plat_midi_out(p);
    }
}

static void fire_fresh(void)                         /* a Fire found: every light sent anew */
{
    int i;
    for (i = 0; i < FIRE_PADS; i++)
        fire_sent[i] = 0xFFFFFFFFu;
    for (i = 0; i < FIRE_BTN_LEDS; i++)
        fire.btn_sent[i] = 0xFFu;
    for (i = 0; i < 4; i++)
        fire.pad_down[i] = -1;
    fire.shift = fire.alt = fire.browser = 0;
    fire_cc(0x7F, 0);                                /* all its lights off first */
}

static int32_t fire_rel(uint32_t v) { return v < 64u ? (int32_t)v : (int32_t)v - 128; }   /* the knobs: relative */

static void fire_pad(int r, int c, int down)
{
    int t = fire_row_track(r);
    if (fire.browser && down) {                      /* BROWSER held: the top row's 1-8 are the banks */
        if (r == 0 && c < 8) {
            ui.list = L_NONE;
            if (c == proj.bank || proj_bank_has(c))
                bank_go(c, 0);
            else
                say_bank(0, c, "EMPTY");
        }
        return;
    }
    if (down) {
        if (fire.pad_down[r] >= 0)
            return;                                  /* (one held a row) */
        if (t != ui.track) {
            ui.held_step = -1;
            select_track(t);
        }
        fire.pad_down[r] = (int8_t)c;
        step_down(c);
    } else if (fire.pad_down[r] == c) {
        fire.pad_down[r] = -1;
        if (t == ui.track)
            step_up(c);
    }
    ui.act_t = plat_ms();
}

static void fire_button(uint32_t n, int down)
{
    if (n == FB_SHIFT) fire.shift = (uint8_t)down;
    else if (n == FB_ALT) fire.alt = (uint8_t)down;
    else if (n == FB_BROWSER) fire.browser = (uint8_t)down;
    if (!down)
        return;
    ui.act_t = plat_ms();
    if (n >= FB_SOLO1 && n < FB_SOLO1 + 4u)
        mute_set(fire_row_track((int)(n - FB_SOLO1)), -1);
    else if (n == FB_PLAY)
        button(B_PLAY);
    else if (n == FB_STOP) {
        ne_play(0);
        ui.bar_lock = 0;
    } else if (n == FB_REC)
        button(B_REC);
    else if (n == FB_PATUP || n == FB_PATDN) {
        fire.row0 = n == FB_PATDN;
        say("FIRE ROWS", fire.row0 ? "TRACKS 2-5" : "TRACKS 1-4");
    } else if (n == FB_GRIDL || n == FB_GRIDR) {
        if (fire.alt)
            undo_go(n == FB_GRIDL ? -1 : 1);
        else if (fire.shift) {
            ui.bar_lock = 0;
            say("FOLLOW", "PLAYHEAD");
        } else
            black_down(n == FB_GRIDL ? BK_BARDN : BK_BARUP);
    } else if (n == FB_PATTERN)
        black_down(fire.alt ? BK_SOUND : BK_PATTERN);
    else if (n == FB_SELPUSH || n == FB_KNOBMODE)
        algo_turned(1);
}

/* the Fire's packets: notes (pads, buttons; the knobs' touch), the knobs' and SELECT's turns */
static void fire_packet(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, type = st & 0xF0u;
    int down = type == 0x90u && d2;
    if (type == 0x90u || type == 0x80u) {
        if (d1 >= FB_PAD0 && d1 < FB_PAD0 + FIRE_PADS)
            fire_pad((int)(d1 - FB_PAD0) / 16, (int)(d1 - FB_PAD0) % 16, down);
        else if (d1 >= FB_KNOB1 && d1 < FB_KNOB1 + 4u)
            ;                                        /* (a knob touched) */
        else
            fire_button(d1, down);
    } else if (type == 0xB0u) {
        if (d1 >= FB_KNOB1 && d1 < FB_KNOB1 + 4u)
            knob_turned((int)(d1 - FB_KNOB1), fire_rel(d2));
        else if (d1 == FB_SELTURN && ui.held_step >= 0 && !ui.live)
            knob_turned(ui.track == NE_ACID ? 0 : 1, fire_rel(d2));   /* a step held: its pitch */
        else if (d1 == FB_SELTURN)
            select_turned(fire_rel(d2));
    }
}

#include "launchpad.c"

/* main loop, every input pass: the port as Setup asks, what came, the lights */
static void fire_poll(void)
{
    uint32_t pkt;
    int want = proj.g[G_USBAUDIO] == NE_USB_FIRE, st;
    if (want != fire.want) {
        fire.want = (uint8_t)want;
        plat_usb_host(want);
        say("USB PORT", want ? "PADS (POWERED HUB)" : "COMPUTER");
    }
    want = proj.g[G_USBAUDIO] == NE_USB_STEMS;
    if (want != fire.stems) {
        fire.stems = (uint8_t)want;
        say("USB PORT", want ? "STEMS (8 CHANNELS)" : "COMPUTER");
    }
    st = plat_usb_host_state();
    if (st != fire.state) {
        if (st == 2) {
            fire.is_fire = (uint8_t)fire_name_is_fire(plat_usb_host_name());
            fire.is_lp = (uint8_t)(!fire.is_fire && lp_name_is(plat_usb_host_name()));
            say(fire.is_fire ? "FIRE" : fire.is_lp ? "LAUNCHPAD" : "MIDI DEVICE",
                fire.is_fire || fire.is_lp ? "CONNECTED" : plat_usb_host_name());
            if (fire.is_fire)
                fire_fresh();
            else if (fire.is_lp)
                lp_fresh();
        } else if (fire.state == 2) {
            say("USB DEVICE", "GONE");
        }
        fire.state = (uint8_t)st;
    }
    while (plat_usb_host_in(&pkt)) {
        uint32_t cin = pkt & 15u;
        if (fire.is_fire)
            fire_packet(pkt);
        else if (fire.is_lp)
            lp_packet(pkt);
        else if (cin >= 8u || (cin == 0xFu && ((pkt >> 8) & 0xFFu) >= 0xF8u) || (cin == 3u && ((pkt >> 8) & 0xFFu) == 0xF2u))
            midi_pkt(pkt & ~0xF0u);                  /* (another controller: its channel and clock messages) */
    }
    if (st == 2 && fire.is_fire)
        fire_lights();
    else if (st == 2 && fire.is_lp)
        lp_lights();
}
