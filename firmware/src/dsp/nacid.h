/* nacid: an acid bass line, the fifth track. One voice in the manner of a TB-303: an oscillator that
 * never stops, the 303's filter (a diode ladder whose stages load each other, the bottom one twice as
 * fast, with a high-pass in its resonance feedback: gentle under the cutoff, about 18 dB/oct above a
 * resonant peak, bass that stays when the resonance goes up), a decaying envelope on the cutoff, accent on the VCA and the cutoff
 * through a sweep capacitor that builds up over accents in a row, and the 303's slide: an RC on the
 * pitch (60 ms), the same speed whatever the interval, so a big slide may not get there before the next
 * note. Env Mod lowers where the sweep starts, as on a 303; a plain note's attack is soft, an accent's
 * sharp; an accent on a slid note takes the envelope as it is, so it is a weak one.
 *
 * The gate as a 303's: a note's gate is half a step; a step with SLIDE holds it to the next step, which
 * then glides to its note without a new attack (no VCA or filter envelope again), and a rest after it
 * closes the gate. The SLIDE flag sits on the note that slides on, into the next (also from the last
 * step into the first).
 *
 * Its own random sequencer: the rhythm first (likelier on the one, the beats and the offbeat eighths,
 * rests between), as a motif that repeats over the bars with variations; then the notes (the root and
 * the fifth most, small steps mostly, now and then a leap or a note outside the scale), the octaves,
 * accents where they push the rhythm, and slides where they move: most where the next note is another,
 * an octave above all. Chaos (0..1) moves every one of those chances towards none: at 1 the scale, the
 * beat and the motif are gone.
 *
 * The drums' sequencer clocks it (nacid_step, from nseq's step hook), so swing and tempo are shared.
 * In triplets (bar 12) its steps are eighth triplets: the owner steps it on three of a quarter's four
 * sixteenths, each a third of one later, steps 4/3 of a sixteenth long; the rules above count beats of
 * three.
 * Its sound goes through the drums' effects: nacid_render adds to the dry bus and to the reverb and
 * delay sends, with its own drive and the moving filter (by chance, a bar at a time: nacid_route).
 * The analogue in it: the saw's ramp bowed (a capacitor charging), the VCA rounding what goes through
 * it loud, and a slow drift of the pitch and the cutoff.
 * Besides a 303's saw and square (the saw clipped, as the 303 makes it): a narrow pulse, a triangle, a sine and two detuned saws.
 *
 * DEVIANCE plays the cutoff, the resonance, Env Mod and Decay as a hand on a 303 would, following the
 * drums (nacid_feel): slow ways of their own towards where the drums' intensity suggests, now and then
 * against it, quick turns there and back on the beat, a build over a phrase's last bars; after playing
 * hard a while, a rest of about eight bars.
 *
 * Portable C99 like nfm; no libc, no malloc. All calls belong to the audio thread or happen between
 * renders. */
#ifndef NACID_H
#define NACID_H

#include "nfm.h"

#define NACID_BAR 16
#define NACID_MAX_BARS 4
#define NACID_STEPS (NACID_BAR * NACID_MAX_BARS)
#define NACID_TBAR 12              /* a bar of triplets */
#define NACID_SCALES 7
enum { NACID_SAW, NACID_SQUARE, NACID_PULSE, NACID_TRI, NACID_SINE, NACID_DUO, NACID_WAVES };

enum { NACID_ON = 1, NACID_ACCENT = 2, NACID_SLIDE = 4 };

typedef struct {
    uint8_t flags;                 /* NACID_* */
    int8_t note;                   /* semitones from the root, -12..24 */
} nacid_note;

/* A musical instruction, independent of oscillator/filter implementation.
 * gate_samples < 0 holds into the next event; pitch is semitones above C2. */
typedef struct {
    float pitch, gate_samples;
    uint8_t on, accent;
} nacid_event;

/* the settings, 0..1 unless said */
enum {
    NACID_P_DENSITY,               /* share of steps with a note */
    NACID_P_SLIDES, NACID_P_ACCENTS, NACID_P_OCTAVES,
    NACID_P_EVOLVE,                /* chance per loop that one step changes */
    NACID_P_CUTOFF, NACID_P_RESO, NACID_P_ENVMOD, NACID_P_DECAY, NACID_P_ACCENT,
    NACID_P_LEVEL,
    NACID_P_CHAOS,                 /* the generator: 0 by the rules, 1 by chance */
    NACID_P_DEVIANCE,              /* the four knobs played by a hand that follows the drums */
    NACID_PARAMS
};

typedef struct {
    float sr;
    uint32_t rng;
    /* the pattern */
    nacid_note step[NACID_STEPS];
    uint8_t length, pos, scale, wave, mute;   /* wave: NACID_* */
    uint8_t bar;                   /* steps in a bar: NACID_BAR, or NACID_TBAR in triplets */
    int16_t last;                  /* the step last played, -1 stopped (displays) */
    float p[NACID_PARAMS];
    float tune;                    /* semitones on the whole line */
    int8_t root;                   /* the sequencer's root (MIDI) */
    /* the step to come: its time and what it plays */
    uint32_t at;
    uint8_t pending;
    nacid_note next;
    uint8_t next_slide;            /* it slides on: its gate is held into the next step */
    float step_len;
    /* the voice */
    uint32_t now;
    float phase, phase2, freq;     /* the oscillator: it runs on, notes or not */
    float dh;                      /* its step at 2x: freq x wmul / 2 sr (pitch_step(), when either moves) */
    float cv, cv_to, glide;        /* the pitch in semitones over C2 and where it goes, the slide's RC */
    float env, env_rc, rc1, amp;   /* the cutoff envelope, it through its 3 ms RC (and that RC), the VCA's envelope */
    float acc_env, acc_cap;        /* the accent: its envelope (displays), its RC of 15 ms on the cutoff envelope */
    float gate;                    /* samples until the gate closes, < 0 held */
    uint8_t gate_on, accent, acc_gate, attack, sounding, acc_rel;
    float s[4], sf;                /* the ladder, the feedback's high-pass */
    /* Open303's filters round the ladder: the high-pass before it (at 2x), the de-clicker on the VCA,
     * the all-pass, high-pass and notch after it; their coefficients (nacid_init) and states */
    float hp_b0, hp_a1, ap_b0, hp2_b0, hp2_a1, nt_b0, nt_b1, nt_a1, nt_a2, dc_b0, dc_b1, dc_a1, dc_a2;
    float hp_x, hp_y, ap_x, ap_y, hp2_y, nt_x2, nt_y1, nt_y2, dc_x1, dc_x2, dc_y1, dc_y2;
    float hb_a[32], hb_b[8];       /* the halfband back from 2x: the samples on its taps (each twice, 16 on:
                                    * the taps in a row, no wrap), on its centre */
    uint8_t hb_i;
    float fbx;                     /* the feedback's high-pass: its last input (its output: sf) */
    float b0, k, g2;               /* Open303's TeeBeeFilter: the stages' gain, the feedback, the make-up */
    float d_b0, d_k, d_g2;         /* their steps a sample, towards the next control (every 8 samples) */
    float ga;                      /* the cutoff as a one-pole's gain (displays, tests) */
    float knee, knee_i;            /* the diodes' knee (DIODE_V, wider with the cutoff high) and 1 / it */
    float dk_env, dk_acc, rc2;
    uint8_t ctl;
    /* the effects: the filter faded in and out, the drive, sends, from nacid_route */
    float ins_f, ins_f_to;
    float send_rev, send_dly, rev_to, dly_to;
    float is1, is2;
    uint8_t still;           /* the moving filter at rest (out of the effects' drift) */
    nfm_sat sat;
    float drive_to;
    /* the modulation effect (nfm's), on a share of the notes: faded in and out note by note */
    nfm_mod mod;
    nfm_mod_state ms;              /* ms.line: set by the owner (NFM_MOD_LEN frames), else no flanger / chorus */
    float mod_mix, mod_to;
    uint16_t tail;                 /* samples the effects still run after the voice went quiet */
    float peak;                    /* the level now, for a meter */
    /* Deviance (nacid_feel): offsets on the cutoff, the resonance, Env Mod and Decay (in that order) */
    float dv[4];                   /* the offsets now, glided (dsm) */
    float dw[4], dw_to[4], dw_v[4];    /* each knob's slow way: where, where to, its speed (per 32 samples) */
    uint8_t dw_hold[4];            /* bars before a new way */
    float db_ph, db_inc, db_amp[4];    /* a quick turn: its phase (1: none), speed, size on each knob */
    uint8_t db_cyc, d_live, d_arc_on, dctl;
    float d_arc, d_mood, dsm;      /* the phrase's build (0..1), the drums' intensity glided */
    float d_hold;                  /* samples Deviance rests after a hand on its knobs (nacid_touch) */
    float d_energy;                /* the hand's energy (1 rested .. 0 spent) */
    uint8_t d_rest, d_woke;        /* bars of rest left (0: playing); a rest just ended */
    uint32_t drng;                 /* its own: at Deviance 0 nothing else changes */
    /* the ladder between two solves: each tick a step towards the next one (P, q), and k's */
    float wander;                  /* an analogue drift's depth (0, as Open303: none; 1 a few cents)  */
    float wd[2], wd_c[2], wmul;    /* its pitch and cutoff (two slow noises), the pitch as a ratio */
    uint32_t wrng;
} nacid;

void nacid_apply_event(nacid *a, const nacid_event *event);

void nacid_init(nacid *a, float sr, uint32_t seed);
void nacid_generate(nacid *a);
void nacid_set_length(nacid *a, int steps);
/* ...the same, but longer it repeats what it had into its new steps (1 bar to 2: bar 1 twice) */
void nacid_resize(nacid *a, int steps);
/* notes on or off (each rest keeps its pitch, accent and slide: it may sound again), by chance, until
 * `count` play within the length: weak places go first, strong ones come first; a bar's copies with it */
void nacid_fit(nacid *a, int count);
int nacid_notes(const nacid *a);
int nacid_pick(nacid *a, int add);  /* the step a note would come to (add) or go from, by chance; -1 none */   /* notes within the length */
void nacid_set_step(nacid *a, int step, int flags, int note);
/* Triplets (1) or sixteenths (0): the flag alone (nacid_set_grid), or the pattern moved along to the
 * nearest steps in time, the length the same time (nacid_regrid; as nseq_regrid). */
void nacid_set_grid(nacid *a, int triplet);
void nacid_regrid(nacid *a, int triplet);
void nacid_reset(nacid *a);        /* the sequencer starts: from the top */
void nacid_stop(nacid *a);         /* the gate closes */

/* The drums' sequencer's step: this one plays delay samples from now (swing, lateness), steps
 * step_len apart. */
void nacid_step(nacid *a, float delay, float step_len);
/* The effects from now: the moving filter in or out, the drive (0..1), the send levels. */
void nacid_route(nacid *a, int filter, float drive, float send_rev, float send_dly);
/* Deviance, at each of the drums' steps (after nacid_step): their intensity now (0 calm .. 1 hard) and
 * the step in the phrase of eight bars (0..127). */
void nacid_feel(nacid *a, float mood, int phrase_step);
/* A hand on the cutoff, resonance, Env Mod or Decay: Deviance lets go of them (they glide to where they
 * are set) and takes them up again, from there, 2 s after the last touch. */
void nacid_touch(nacid *a);
/* Play one note now, outside the pattern (accent: 0 / 1): a new attack, never a slide. */
void nacid_hit(nacid *a, int note, int accent);

/* Add n frames to the bus and the sends; the inserts take the engine's settings. */
void nacid_render(nacid *a, const nfm_engine *e, float *out_l, float *out_r, float *rev, float *dly, int n);

#endif
