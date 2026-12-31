/* SPDX-License-Identifier: GPL-3.0-only */
/* A Novation Launchpad on the USB port (Setup: USB = Pads), the first one (plain MIDI bytes, usb_host.c's
 * uh_bytes_dev) or one that speaks its protocol (Launchpad S, Mini): 8 x 8 pads in red / green, 8 round buttons on
 * top, 8 on the right. Part of ui.c's unity build, inside fire.c (its rows and fire_poll).
 *
 *   pads           two rows a track, four tracks (1-4, or 2-5 with the 303 at the bottom: up / down): the upper
 *                  row steps 1-8 of the bar shown, the lower 9-16, as white keys (as the Fire's pads)
 *   right, upper   the pair's track muted / on; a step held: its pitch up
 *   right, lower   the pair's track selected (the FM-1's knobs edit it); a step held: its pitch down
 *   up / down      tracks 1-4 / 2-5
 *   left / right   the bar shown (MIXER held: undo / redo)
 *   SESSION        PLAY (MIXER held: REC)
 *   USER 1         stop
 *   USER 2         a new pattern for the selected track (MIXER held: a new sound)
 *   MIXER held     + a pad of the top row, 1-8: that bank
 *
 * Lights: a step amber (bright strong, dim soft; red: muted), the playhead green, the selected track's empty
 * quarters faint red; right: green on / red muted, amber the selected track. Velocity = green << 4 | red | 12
 * (Novation's Launchpad programmer's reference). Not tried on a Launchpad yet. */
#define LP_KEYS 80                     /* 64 pads, 8 on the right, 8 on top */
enum { LP_UP, LP_DOWN, LP_LEFT, LP_RIGHT, LP_SESSION, LP_USER1, LP_USER2, LP_MIXER };
static struct {
    uint8_t mixer;                     /* held */
    int8_t pad_down[4];                /* the step held on each track's pair, -1 none */
    uint8_t sent[LP_KEYS];             /* the velocity sent: [row * 9 + col] (col 8 the right), then the top's 8; 0xFF not yet */
    uint32_t led_t;
} lp = {.pad_down = {-1, -1, -1, -1}};

static int lp_name_is(const char *n)                 /* "Launchpad", "Launchpad S", "Launchpad Mini" (not MK2 on) */
{
    static const char k[] = "launchpad";
    int i;
    for (i = 0; k[i]; i++)
        if ((n[i] | 0x20) != k[i])
            return 0;
    for (; n[i]; i++)
        if ((n[i] | 0x20) == 'k' || (n[i] | 0x20) == 'x' || (n[i] | 0x20) == 'p')
            return 0;                                /* MK2, MK3, X, Pro: other protocols */
    return 1;
}

static uint8_t lp_col(uint32_t r, uint32_t g) { return (uint8_t)(g << 4 | r | 12u); }

static uint8_t lp_pad_led(int row, int col)
{
    int t = fire_row_track(row / 2), bar = tbar(t), c = (row & 1) * 8 + col, b, s, on;
    if (c >= bar)
        return lp_col(0, 0);
    b = ui.bar_lock ? ui.view_bar : play_bar(t) >= 0 ? play_bar(t) : ui.view_bar;
    s = b * bar + c;
    if (s >= tlen(t))
        return lp_col(0, 0);
    on = step_on(t, s);
    if (play_step(t) == s)
        return lp_col(on ? 1 : 0, on ? 3 : 1);       /* the playhead */
    if (on && tmuted(t))
        return lp_col(2, 0);
    if (on)
        return t == NE_ACID ? ((ne_acid()->step[s].flags & NACID_ACCENT) ? lp_col(3, 3) : lp_col(1, 1))
                            : trk(t)->step[s].vel > NSEQ_VEL_SPLIT ? lp_col(3, 3) : lp_col(1, 1);
    return t == ui.track && !(c & 3) ? lp_col(1, 0) : lp_col(0, 0);
}

static uint8_t lp_led(int k)                         /* the key's light now (lp.sent's order) */
{
    int t, bar = shown_bar();
    if (k < 72) {
        if (k % 9 < 8)
            return lp_pad_led(k / 9, k % 9);
        t = fire_row_track(k / 18);
        if (!((k / 9) & 1))
            return tmuted(t) ? lp_col(3, 0) : lp_col(0, 2);
        return t == ui.track ? lp_col(3, 3) : lp_col(0, 0);
    }
    switch (k - 72) {
    case LP_UP: return fire.row0 ? lp_col(0, 2) : lp_col(0, 0);
    case LP_DOWN: return fire.row0 ? lp_col(0, 0) : lp_col(0, 2);
    case LP_LEFT: return bar > 0 ? lp_col(0, 2) : lp_col(0, 0);
    case LP_RIGHT: return bar + 1 < track_bars(ui.track) ? lp_col(0, 2) : lp_col(0, 0);
    case LP_SESSION: return playing() ? lp_col(0, 3) : lp_col(1, 1);
    case LP_USER1: return lp_col(1, 0);
    case LP_USER2: return lp_col(1, 1);
    default: return lp.mixer ? lp_col(3, 0) : ui.rec ? lp_col(2, 0) : lp_col(0, 0);
    }
}

static void lp_lights(void)                          /* what changed, as far as the MIDI ring has room */
{
    int k, room = plat_midi_out_room() - 4;
    if ((int32_t)(plat_ms() - lp.led_t) < 15)
        return;
    lp.led_t = plat_ms();
    for (k = 0; k < LP_KEYS && room > 0; k++) {
        uint8_t v = lp_led(k);
        if (v == lp.sent[k])
            continue;
        if (k < 72)                                  /* a pad or a right button: note row * 16 + col */
            plat_midi_out(0x09u | 0x90u << 8 | (uint32_t)((k / 9) * 16 + k % 9) << 16 | (uint32_t)v << 24);
        else                                         /* the top: CC 104-111 */
            plat_midi_out(0x0Bu | 0xB0u << 8 | (uint32_t)(104 + k - 72) << 16 | (uint32_t)v << 24);
        lp.sent[k] = v;
        room--;
    }
}

static void lp_fresh(void)                           /* a Launchpad found: reset (all off, X-Y layout), every light anew */
{
    int i;
    for (i = 0; i < LP_KEYS; i++)
        lp.sent[i] = 0xFFu;
    for (i = 0; i < 4; i++)
        lp.pad_down[i] = -1;
    lp.mixer = 0;
    plat_midi_out(0x0Bu | 0xB0u << 8);
}

static void lp_pad(int row, int col, int down)
{
    int p = row / 2, t = fire_row_track(p), c = (row & 1) * 8 + col;
    if (lp.mixer && down) {                          /* MIXER held: the top row's 1-8 are the banks */
        if (row == 0) {
            ui.list = L_NONE;
            if (col == proj.bank || proj_bank_has(col))
                bank_go(col, 0);
            else
                say_bank(0, col, "EMPTY");
        }
        return;
    }
    if (down) {
        if (lp.pad_down[p] >= 0)
            return;                                  /* (one held a track) */
        if (t != ui.track) {
            ui.held_step = -1;
            select_track(t);
        }
        lp.pad_down[p] = (int8_t)c;
        step_down(c);
    } else if (lp.pad_down[p] == c) {
        lp.pad_down[p] = -1;
        if (t == ui.track)
            step_up(c);
    }
    ui.act_t = plat_ms();
}

static void lp_right(int row)                        /* a right button pressed */
{
    int t = fire_row_track(row / 2);
    if (ui.held_step >= 0 && !ui.live) {             /* a step held: its pitch, up (upper) / down (lower) */
        knob_turned(ui.track == NE_ACID ? 0 : 1, row & 1 ? -1 : 1);
        return;
    }
    if (!(row & 1))
        mute_set(t, -1);
    else if (t != ui.track) {
        ui.held_step = -1;
        select_track(t);
    }
}

static void lp_top(int b, int down)
{
    if (b == LP_MIXER)
        lp.mixer = (uint8_t)down;
    if (!down)
        return;
    ui.act_t = plat_ms();
    if (b == LP_UP || b == LP_DOWN) {
        fire.row0 = b == LP_DOWN;
        say("PAD ROWS", fire.row0 ? "TRACKS 2-5" : "TRACKS 1-4");
    } else if (b == LP_LEFT || b == LP_RIGHT) {
        if (lp.mixer)
            undo_go(b == LP_LEFT ? -1 : 1);
        else
            black_down(b == LP_LEFT ? BK_BARDN : BK_BARUP);
    } else if (b == LP_SESSION)
        button(lp.mixer ? B_REC : B_PLAY);
    else if (b == LP_USER1) {
        ne_play(0);
        ui.bar_lock = 0;
    } else if (b == LP_USER2)
        black_down(lp.mixer ? BK_SOUND : BK_PATTERN);
}

/* the Launchpad's packets: notes (pads, the right's), CC 104-111 (the top's) */
static void lp_packet(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
    int down = d2 != 0;
    if (st == 0x80u)
        down = 0;
    if ((st == 0x90u || st == 0x80u) && (d1 >> 4) < 8u && (d1 & 15u) < 9u) {
        if ((d1 & 15u) < 8u)
            lp_pad((int)(d1 >> 4), (int)(d1 & 15u), down);
        else if (down)
            lp_right((int)(d1 >> 4));
    } else if (st == 0xB0u && d1 >= 104u && d1 < 112u)
        lp_top((int)(d1 - 104u), down);
}
