/* SPDX-License-Identifier: GPL-3.0-only */
/* n001se: the instrument. Four FM percussion sounds (nfm), a random pattern sequencer over them (nseq),
 * an acid bass line with its own random sequencer (nacid, the fifth track) and effects that drift and
 * pick which hits they touch (nfx), behind one command queue.
 *
 *   SOUNDS    four slots, one per track: a 4-operator FM voice with noise, fold, crush and a resonator.
 *             Every hit varies a little around the slot's base patch (Deviance); a new sound is drawn
 *             from a kind (kick, snare, hat, perc, click, metal).
 *   PATTERN   each track loops over its own length, 1..8 bars of 16 steps, so tracks drift. A new
 *             pattern places a random number of hits (Hits low..high) where the kind likes them.
 *   FX        per sound: reverb and delay sends, the share of its hits in a moving filter, a warm drive
 *             (loudness matched). Globally: the reverb's and delay's returns, the filter's and drive's
 *             scale; Chaos how far the settings wander, Motion how fast. A modulation effect per sound
 *             (phaser, flanger, chorus, ring modulator, tremolo) on a share of its hits. Chaos also
 *             brings GLITCHES: a beat repeat, a stretch played backwards or a tape stop, mostly at the
 *             end of bars 4 and 8 of the phrase, elsewhere only an eighth long, off the beat. MUTATE, in
 *             the same bars, mutes and unmutes tracks by chance a quarter at a time, and always goes
 *             back to the mutes as set. A track with its DRIFT at Bypass goes past all three (Chaos,
 *             Motion, Mutate): its hits straight on to the master, its filter at rest, its mutes its own;
 *             its sends still reach the reverb and the delay, and Space moves those for everyone.
 *   MASTER    a filter (hi cut, lo cut, resonance), the GLUE (a light mastering chain: a compressor with
 *             a transient expander, mixed in parallel, an EQ that leans the mix towards a pink slope,
 *             an inflator, the width with the lows in mono; loudness matched) and a limiter at -0.3 dBFS
 *             (-1 dBFS with the Glue on). Track 1 and the acid line never lose a hit to the others.
 *
 * Threads: ne_render() runs in the audio interrupt. Everything else posts commands, which the render
 * drains at the start of a block. The pattern and the sounds are read by the UI through ne_seq() and
 * ne_fm() (bytes and floats: a display may see one step stale, never a torn value). ne_restore() writes
 * them directly while the render is held silent. Float only, no libm. */
#pragma once
#include <stdint.h>
#include "nfm.h"
#include "nseq.h"
#include "nfx.h"
#include "nacid.h"

#define NE_SR 44100.0f
#define NE_TRACKS NSEQ_TRACKS          /* 4 */
#define NE_BAR NSEQ_BAR                /* 16 steps */
#define NE_BARS NSEQ_MAX_BARS          /* 8 */
#define NE_STEPS NSEQ_MAX_STEPS        /* 128 */
#define NE_ACID NE_TRACKS              /* the acid line's track number: 4 (the fifth) */
#define NE_ASTEPS NACID_STEPS          /* 64: four bars */

/* global parameters, value ranges in ne_param_info() */
enum {
    G_TEMPO, G_SWING, G_LOOSE, G_POLY,
    G_CHAOS, G_MOTION, G_REVERB, G_DELAY,
    G_FILTER, G_DRIVE, G_LEVEL, G_MIDICH,
    G_HICUT, G_LOCUT, G_RESO,                        /* the master filter, on everything */
    G_GLUE,                                          /* the bus compressor's amount (a limiter after it) */
    G_PKNOB,                                         /* what the PRESETS encoder turns (ne_pknob_*) */
    G_USBAUDIO,                                      /* the USB port: the master output off / on (CPU), or the Fire's */
    G_MUTATE,                                        /* bars 4 and 8: tracks muted / unmuted by chance */
    G_SELMODE,                                       /* what SEL does (the UI's): NE_SEL_* */
    G_SPACE,                                         /* the reverb's room and the delay's time move */
    G_GMIX, G_GEQ, G_GCOLOR, G_GWIDTH,               /* the Glue's mastering: parallel mix, EQ, inflator, width */
    G_ACIDWAVES,                                     /* a new 303 sound's waves (the UI's): 0 the 303's own, 1 all */
    G_RUMBLE, G_RTONE, G_RLENGTH, G_RMOTION,         /* separate kick-driven bass/texture engine */
    G_SKNOB, G_AKNOB,                               /* 0 original; 1.. the PRESETS choices */
    G_SYNC,                                          /* a change of bank: every track in line with track 1 (the UI's) */
    G_SWITCH,                                        /* ...when it happens: NE_SWITCH_* (the UI's) */
    G_PFXREL,                                        /* a let-go effect key ends on the next NE_REL_* */
    G_OVERLAP,                                       /* per-bank bit mask, one bit per drum */
    G_CLOCK,                                         /* whose MIDI clock and Start / Stop it follows: NE_CLOCK_* (the UI's) */
    G_NPARAMS
};
enum { NE_SEL_CHANCE, NE_SEL_AB, NE_SEL_COPY, NE_SEL_MODES };
enum { NE_USB_FIRE = 2, NE_USB_STEMS = 3 };       /* G_USBAUDIO: the port as the host of an AKAI Fire (not kept at a start), eight channels in */
enum { NE_CLOCK_AUTO, NE_CLOCK_INT, NE_CLOCK_USB, NE_CLOCK_TRS };   /* the first that sends, none, the USB port, the TRS jack */
enum { NE_SWITCH_NOW, NE_SWITCH_1, NE_SWITCH_4, NE_SWITCH_8 };   /* at once, or on the 1 of the phrase's next 1 / 4 / 8 bars */
/* per-track parameters */
enum {
    T_BARS, T_RANDLEN, T_HITLESS, T_HITFILL,
    T_PITCH, T_EVOLVE, T_KIND, T_MUTE,
    T_DEV, T_STRESS, T_SPIKE, T_BLEED,
    T_FLUID, T_LEVEL,
    T_TUNE,                                          /* semitones on the sound (reset by a new sound) */
    T_REVERB, T_DELAY, T_FILTER, T_DRIVE,            /* its effects: sends, the filter's share, drive */
    T_MOD, T_MODAMT, T_MODRATE, T_MODCHANCE,         /* its modulation effect (NFM_MOD_*), on a share of hits */
    T_GRID,                                          /* its steps: 0 sixteenths, 1 eighth triplets (12 a bar) */
    T_DRIFT,                                         /* 1 in the Drift page's effects, 0 past them (Space stays) */
    T_DYN,                                           /* Dynamics: how soft a new pattern's hits may be (0: all full) */
    T_RLEVEL, T_RTAIL, T_RCOLOR, T_RDRIVE,
    T_RDUCK, T_RWIDTH, T_RMOTION, T_RSEED, T_RMUTE, /* kick child effect panel, no sequence */
    T_GCOMPLEX, T_GMOVE, T_GSPREAD, T_GNOISE,        /* a Gen track's (kind Gen: ngen, its steps as energy) */
    T_GINERTIA, T_GDECAY, T_GSEED,                   /* ...how slowly it follows, how long energy lasts, its DNA */
    T_LPF,                                           /* a soft low-pass on the track (0 open .. 100 ~140 Hz) */
    T_GCHORDS,                                       /* a Gen track's chords: Hold, Stab, Pop, Dub (NGEN_HOLD..) */
    T_ATTACK,                                        /* how slowly a hit swells in: 0 the sound's own, 1..100 1..400 ms */
    T_NPARAMS
};
/* the acid line's parameters */
enum {
    A_BARS, A_NOTES, A_SLIDES, A_ACCENTS,
    A_OCTAVES, A_SCALE, A_EVOLVE, A_MUTE,
    A_CUTOFF, A_RESO, A_ENVMOD, A_DECAY,
    A_ACCENT, A_WAVE, A_TUNE, A_LEVEL,
    A_REVERB, A_DELAY, A_FILTER, A_DRIVE,
    A_MOD, A_MODAMT, A_MODRATE, A_MODCHANCE,
    A_CHAOS,                                         /* the generator: by the rules (0) .. by chance (100) */
    A_DEV,                                           /* Deviance: cutoff, reso, env mod, decay follow the drums */
    A_GRID,                                          /* its steps: 0 sixteenths, 1 eighth triplets (12 a bar) */
    A_DRIFT,                                         /* as T_DRIFT */
    A_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} ne_param_t;
const ne_param_t *ne_aparam_info(int i);             /* A_* */
void ne_aparam_text(int i, int v, char *buf);
const ne_param_t *ne_param_info(int i);              /* G_* */
const ne_param_t *ne_tparam_info(int i);             /* T_* (defaults: ne_tparam_def) */
int ne_tparam_def(int track, int i);
void ne_param_text(int i, int v, char *buf);         /* the value as the screen shows it (12 bytes) */
void ne_tparam_text(int i, int v, char *buf);
const char *ne_kind_name(int kind);                  /* "Kick" .. "Metal" */
/* the PRESETS encoder's choices (G_PKNOB): 0..NE_PKNOBS-1, each a G_* or, with NE_PK_TRACK, a T_* of
 * the selected track */
#define NE_PK_TRACK 0x80
#define NE_PK_ACID 0x40                              /* ...or an A_* of the acid line */
int ne_pknob_target(int v);

/* ---- commands (main loop -> render). The main loop is the only producer. */
void ne_init(void);
void ne_set(int param, int value);                   /* G_* */
void ne_tset(int track, int param, int value);       /* T_* */
/* the same, but the track keeps the length it has (T_BARS, T_RANDLEN after a restored pattern: noted
 * for its next new one) */
void ne_tset_keep(int track, int param, int value);
void ne_play(int on);
void ne_step(int track, int step, int on, int vel, int note);
void ne_generate(int track);                         /* a new pattern; -1: every unmuted track */
void ne_new_sound(int track, int kind);              /* a new base patch of that kind (-1: the track's own) */
void ne_hit(int track, int vel, int note);           /* play the sound now (vel 1..127, note in semitones) */
/* PERFORM: effects on the whole mix while a key is held (LIVE's white keys 6-16). Down: it starts (a
 * repeat, Roll and Reverse on the next sixteenth, the rest at once); up: it ends on the next sixteenth,
 * eighth, quarter or bar (G_PFXREL), at once when stopped. Repeat, Roll, Reverse and Tape stop play from
 * the glitches' ring, one at a time: the last key wins. Chaos plays them too (ne_perf_on shows all). */
enum { NE_PF_REP16, NE_PF_REP8, NE_PF_ROLL, NE_PF_REVERSE, NE_PF_TAPE,      /* from the ring */
       NE_PF_LOWPASS, NE_PF_HIGHPASS, NE_PF_GATE, NE_PF_CRUSH,             /* on the bus */
       NE_PF_ECHO, NE_PF_WASH,                                             /* into the delay / the reverb */
       NE_PFX };
enum { NE_REL_16TH, NE_REL_8TH, NE_REL_QUARTER, NE_REL_BAR };
void ne_perf(int fx, int on);
const char *ne_perf_name(int fx);
extern volatile uint16_t ne_perf_on;                 /* bits: the effects playing now (keys' and Chaos's) */
void ne_midi_note(int note, int vel);                /* nseq's map: C1.. new pattern, C2 all, C3..C5 root */
enum { NE_CLK_TICK, NE_CLK_START, NE_CLK_CONTINUE, NE_CLK_STOP, NE_CLK_SPP };
void ne_clock(int msg);                              /* MIDI clock in: ticks set the tempo and the phase, start / stop */
void ne_song_pos(int sixteenths);                    /* Song Position: where Continue starts */
void ne_voices(int limit);                           /* the CPU guard: new hits use this many voices */
void ne_panic(void);
void ne_space_shift(void);                           /* SPACE moves the room now, by its chance (SEL) */
void ne_aset(int param, int value);                  /* A_* */
void ne_astep(int step, int flags, int note);        /* NACID_* flags, note -12..24 */
/* A track (NE_ACID: the acid line) into triplets (1) or sixteenths (0), its pattern moved to the nearest
 * steps in time, bars staying bars. ne_tset(T_GRID) / ne_aset(A_GRID) set the grid alone (a restored
 * pattern is in it already). */
void ne_regrid(int track, int triplet);
void ne_clear(void);                                 /* every pattern empty, the 303's too (lengths stay) */
void ne_clear_track(int track);                      /* ...one track's (NE_ACID: the 303's) */
/* Fill (a drum track) or Notes (NE_ACID) turned to v: the pattern's hits follow, live (see density()) */
void ne_density(int track, int v);
/* the pattern's own % (its hits of its length) if no turn left it as it is (made anew, by hand, ...),
 * else -1: where the knob jumps to as a turn starts; read when ne_density_done() has taken every turn
 * sent (main loop) */
int ne_density_fresh(int track);
int ne_density_done(int track);
/* every track and the acid line back in line with track 1 from global step `at` (nseq_sync): track 1 goes
 * on, the others as if they had started with its current loop */
void ne_sync(uint32_t at);
/* the Gen track's background work, a little at a time (the main loop, often): its material is made here */
void ne_work(void);
int ne_gen_track(void);                              /* the track playing Gen (kind Gen: only one), -1 none */
/* (ne_generate(NE_ACID): a new acid pattern; ne_generate(-1) includes it unless muted) */

/* ---- the whole state, for saving: the patterns, lengths and base patches (normalised x 65535) */
typedef struct {
    uint8_t len[NE_TRACKS];                          /* steps, 1..128 (in triplets 1..96: T_GRID) */
    uint16_t step[NE_TRACKS][NE_STEPS];              /* 0 off; else vel (1..127) | (note + 32) << 7 */
    uint16_t patch[NE_TRACKS][NFM_PARAMS];
    int8_t kind[NE_TRACKS];
} ne_state_t;
void ne_snapshot(ne_state_t *s);                     /* main loop: what plays now */
void ne_restore(const ne_state_t *s);                /* main loop: the render is silent meanwhile */
typedef struct {
    uint8_t len;                                     /* steps, 1..64 (in triplets 1..48: A_GRID) */
    uint8_t rsv[3];
    uint8_t flags[NE_ASTEPS];                        /* NACID_* */
    int8_t note[NE_ASTEPS];
} ne_acid_t;
void ne_acid_snapshot(ne_acid_t *s);
void ne_acid_restore(const ne_acid_t *s);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
/* Restore/snapshot owns state briefly; renderer must defer while unavailable. */
int ne_render_available(void);
/* Per-track maxima since the last read; brief ownership hold during read/reset. */
void ne_take_peaks(float out[NE_TRACKS + 1]);
/* Audio Load's split: with a tick counter set (the device's), the ticks spent since the last take on
 * NE_SPLIT_* and the frames rendered meanwhile. Off (NULL) costs nothing. */
enum { NE_SPLIT_DRUMS, NE_SPLIT_ACID, NE_SPLIT_FX, NE_SPLIT_MASTER, NE_SPLIT_GEN, NE_SPLITS };
void ne_set_clock(uint32_t (*ticks)(void));
uint32_t ne_take_split(uint32_t ticks[NE_SPLITS]);
void ne_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* state for the screen (UI) */
const nseq *ne_seq(void);
const nfm_engine *ne_fm(void);
const nacid *ne_acid(void);
extern volatile float ne_acid_level;
extern volatile uint32_t ne_glitches;                /* glitches played since boot */
extern volatile uint32_t ne_repeat_max;              /* frames: the longest beat repeat since boot */
extern volatile uint32_t ne_mutates;                 /* Mutate's quarters since boot */
extern volatile uint32_t ne_limited;                 /* frames the limiter took more than 1 dB off */
extern volatile float ne_glue_slew;                  /* the Glue compressor's largest gain change in a frame (a share) */
extern volatile float ne_track_level[NE_TRACKS];     /* each sound's level now, 0..~1 */
extern volatile float ne_out_level;                  /* the output's peak over the last block (tails too) */
extern volatile uint32_t ne_dropped;                 /* commands lost to a full queue */
extern volatile uint8_t ne_ext;
/* STEMS (G_USBAUDIO at NE_USB_STEMS): each track on a USB channel of its own, in this order. The Glue and
 * the standing Hi / Lo Cut are off. The glitches and the LIVE effects on the whole mix come out on the FX
 * pair, and the others are silent meanwhile. ne_stem_buf: where a block is mixed (the platform's, NE_STEMS x
 * NE_STEM_N frames; NULL: nobody records), ne_stem_out: called with each block, n frames of it. */
enum { NE_ST_T1, NE_ST_T2, NE_ST_T3, NE_ST_303, NE_ST_T4L, NE_ST_T4R, NE_ST_FXL, NE_ST_FXR, NE_STEMS };
#define NE_STEM_N 64
extern volatile uint8_t ne_stems;
extern float (*volatile ne_stem_buf)[NE_STEM_N];
extern void (*ne_stem_out)(uint32_t n);
extern volatile uint8_t ne_usb_audio;                /* G_USBAUDIO: the USB audio input is fed */                      /* following MIDI clock */
extern volatile uint16_t ne_bpm_x10;                 /* the tempo playing now (MIDI clock's, or G_TEMPO) */
