/* SPDX-License-Identifier: GPL-3.0-only */
/* n001se: the instrument (see n001se.h). A separate unit at -O2 (tools/build.py), with nfm.c, nseq.c,
 * nfx.c and nacid.c. */
#include "n001se.h"

#ifdef OM_HOST
#define NE_POOL
#else
#define NE_POOL __attribute__((section(".pool")))
#endif

static nfm_engine fm;
static nseq seq;
static nfx fx NE_POOL;                 /* the delay and reverb lines: 180 kB */
static nacid acid;
static void acid_route(int bar);
/* the modulation effects' delay lines (flanger, chorus): one per drum voice, one for the acid line */
static int16_t mod_lines[NFM_VOICES + 1][NFM_MOD_LEN] NE_POOL;

static volatile float mixer_peaks[NE_TRACKS + 1];
volatile float ne_track_level[NE_TRACKS];
volatile float ne_out_level;
volatile float ne_acid_level;
volatile uint32_t ne_glitches;
volatile uint32_t ne_mutates;
volatile uint32_t ne_limited;
volatile float ne_glue_slew;                     /* the Glue's largest gain step in a frame, a share (tests) */
volatile uint32_t ne_dropped;
volatile uint8_t ne_ext;
volatile uint8_t ne_usb_audio = 1;
volatile uint8_t ne_stems;
float (*volatile ne_stem_buf)[NE_STEM_N];
void (*ne_stem_out)(uint32_t n);
volatile uint16_t ne_bpm_x10 = 1120;

/* ------------------------------------------------------------ parameters --- */
static const ne_param_t GP[G_NPARAMS] = {
    [G_TEMPO] = {"Tempo", 60, 200, 112},
    [G_SWING] = {"Swing", 0, 100, 0},
    [G_LOOSE] = {"Loose", 0, 100, 15},
    [G_POLY] = {"Max hits", 1, 4, 4},
    [G_CHAOS] = {"Chaos", 0, 100, 40},
    [G_MOTION] = {"Motion", 0, 100, 30},
    [G_REVERB] = {"Reverb", 0, 100, 30},             /* the returns; the sends are per track */
    [G_DELAY] = {"Delay", 0, 100, 50},
    [G_FILTER] = {"Filter", 0, 100, 100},            /* scales the tracks' filter and drive */
    [G_DRIVE] = {"Drive", 0, 100, 100},
    [G_LEVEL] = {"Level", 0, 100, 80},
    [G_MIDICH] = {"MIDI ch", 0, 16, 0},
    [G_HICUT] = {"Hi cut", 0, 100, 100},
    [G_LOCUT] = {"Lo cut", 0, 100, 0},
    [G_RESO] = {"Reso", 0, 100, 0},
    [G_GLUE] = {"Glue", 0, 100, 30},
    [G_PKNOB] = {"Presets", 0, 0, 0},                 /* (hi: NE_PKNOBS - 1, below) */
    [G_USBAUDIO] = {"USB", 0, NE_USB_STEMS, 1},    /* audio off, on, the Fire's port (NE_USB_FIRE), stems */
    [G_MUTATE] = {"Mutate", 0, 100, 0},
    [G_SELMODE] = {"SEL mode", 0, NE_SEL_MODES - 1, NE_SEL_CHANCE},
    [G_SPACE] = {"Space", 0, 100, 0},
    [G_GMIX] = {"Glue mix", 0, 100, 50},             /* the Glue page: its mastering chain */
    [G_GEQ] = {"Glue EQ", 0, 100, 50},
    [G_GCOLOR] = {"Color", 0, 100, 50},
    [G_GWIDTH] = {"Width", 0, 100, 60},
    [G_ACIDWAVES] = {"303 waves", 0, 1, 0},
    [G_RUMBLE] = {"Rumble", 0, 100, 0},
    [G_RTONE] = {"Tonality", 0, 100, 65},
    [G_RLENGTH] = {"Tail", 0, 100, 50},
    [G_RMOTION] = {"Movement", 0, 100, 40},
    [G_SKNOB] = {"Select", 0, 0, 0},
    [G_AKNOB] = {"Algorithm", 0, 0, 0},
    [G_SYNC] = {"Sync", 0, 1, 1},
    [G_SWITCH] = {"Switch", 0, NE_SWITCH_8, NE_SWITCH_NOW},
    [G_OVERLAP] = {"Overlap", 0, (1 << NE_TRACKS) - 1, 0},
    [G_PFXREL] = {"FX release", 0, NE_REL_BAR, NE_REL_16TH},
    [G_CLOCK] = {"Clock", 0, NE_CLOCK_TRS, NE_CLOCK_AUTO},
};
static const ne_param_t TP[T_NPARAMS] = {
    [T_BARS] = {"Bars", 1, 8, 2},
    [T_RANDLEN] = {"Rnd len", 0, 100, 0},           /* % of new patterns with a length by chance */
    [T_HITLESS] = {"Less", 0, 100, 0},             /* (retired 0.3.54: Fill alone, live) */
    [T_HITFILL] = {"Fill", 0, 100, 13},
    [T_PITCH] = {"Pitch", 0, 24, 0},
    [T_EVOLVE] = {"Evolve", 0, 100, 10},
    [T_KIND] = {"Kind", 0, NFM_KINDS - 1, 0},
    [T_MUTE] = {"Mute", 0, 1, 0},
    [T_DEV] = {"Deviance", 0, 100, 40},
    [T_STRESS] = {"Length", 0, 100, 50},
    [T_SPIKE] = {"Edge", 0, 100, 50},
    [T_BLEED] = {"Ring", 0, 100, 50},
    [T_FLUID] = {"Ring tone", 0, 100, 50},
    [T_LEVEL] = {"Level", 0, 100, 80},
    [T_TUNE] = {"Tune", -24, 24, 0},
    [T_REVERB] = {"Reverb", 0, 100, 0},
    [T_DELAY] = {"Delay", 0, 100, 0},
    [T_FILTER] = {"Filter", 0, 100, 0},
    [T_DRIVE] = {"Drive", 0, 100, 0},
    [T_MOD] = {"Mod", 0, NFM_MODS - 1, 0},
    [T_MODAMT] = {"Amount", 0, 100, 50},
    [T_MODRATE] = {"Rate", 0, 100, 30},
    [T_MODCHANCE] = {"Chance", 0, 100, 60},
    [T_GRID] = {"Grid", 0, 1, 0},
    [T_DRIFT] = {"Drift", 0, 1, 1},
    [T_DYN] = {"Dynamics", 0, 100, 50},
    [T_RLEVEL] = {"Rumble", 0, 100, 0},
    [T_RTAIL] = {"Tail", 0, 100, 55},
    [T_RCOLOR] = {"Colour", 0, 100, 45},
    [T_RDRIVE] = {"Drive", 0, 100, 45},
    [T_RDUCK] = {"Duck", 0, 100, 100},
    [T_RWIDTH] = {"Width", 0, 100, 65},
    [T_RMOTION] = {"Movement", 0, 100, 25},
    [T_RSEED] = {"Shape", 0, 127, 0},
    [T_RMUTE] = {"Mute", 0, 1, 0},
    [T_GCOMPLEX] = {"Complex", 0, 100, 70},
    [T_GMOVE] = {"Movement", 0, 100, 60},
    [T_GSPREAD] = {"Spread", 0, 100, 75},
    [T_GNOISE] = {"Noise", 0, 100, 50},
    [T_GINERTIA] = {"Inertia", 0, 100, 40},
    [T_GDECAY] = {"Decay", 0, 100, 10},
    [T_GSEED] = {"DNA", 0, 255, 0},
    [T_LPF] = {"Low-pass", 0, 100, 0},
    [T_GCHORDS] = {"Chords", 0, 3, 1},
    [T_ATTACK] = {"Attack", 0, 100, 0},
};
static const ne_param_t AP[A_NPARAMS] = {
    [A_BARS] = {"Bars", 1, 4, 1},
    [A_NOTES] = {"Notes", 0, 100, 60},
    [A_SLIDES] = {"Slides", 0, 100, 20},
    [A_ACCENTS] = {"Accents", 0, 100, 25},
    [A_OCTAVES] = {"Octaves", 0, 100, 30},
    [A_SCALE] = {"Scale", 0, NACID_SCALES - 1, 0},
    [A_EVOLVE] = {"Evolve", 0, 100, 15},
    [A_MUTE] = {"Mute", 0, 1, 0},
    [A_CUTOFF] = {"Cutoff", 0, 100, 30},
    [A_RESO] = {"Reso", 0, 100, 70},
    [A_ENVMOD] = {"Env mod", 0, 100, 60},
    [A_DECAY] = {"Decay", 0, 100, 40},
    [A_ACCENT] = {"Accent", 0, 100, 60},
    [A_WAVE] = {"Wave", 0, NACID_WAVES - 1, 0},
    [A_TUNE] = {"Tune", -24, 24, 0},
    [A_LEVEL] = {"Level", 0, 100, 70},
    [A_REVERB] = {"Reverb", 0, 100, 10},
    [A_DELAY] = {"Delay", 0, 100, 25},
    [A_FILTER] = {"Filter", 0, 100, 0},
    [A_DRIVE] = {"Drive", 0, 100, 35},
    [A_MOD] = {"Mod", 0, NFM_MODS - 1, 0},
    [A_MODAMT] = {"Amount", 0, 100, 50},
    [A_MODRATE] = {"Rate", 0, 100, 30},
    [A_MODCHANCE] = {"Chance", 0, 100, 60},
    [A_CHAOS] = {"Chaos", 0, 100, 25},
    [A_DEV] = {"Deviance", 0, 100, 0},
    [A_GRID] = {"Grid", 0, 1, 0},
    [A_DRIFT] = {"Drift", 0, 1, 1},
};
const ne_param_t *ne_aparam_info(int i) { return &AP[(unsigned)i < A_NPARAMS ? i : 0]; }

/* the starting set: kick, snare, hat, perc; kick and snare 2 bars, hat 1, perc 2 */
static const int8_t T_DEF[NE_TRACKS][T_NPARAMS] = {
    {2, 0, 0, 13, 0, 10, NFM_KIND_KICK, 0, 40, 50, 50, 50, 50, 80, 0, 0, 0, 0, 25, 0, 50, 30, 60, 0, 1, 50},
    {2, 0, 0, 11, 0, 0, NFM_KIND_SNARE, 0, 40, 50, 50, 50, 50, 75, 0, 25, 10, 20, 20, 0, 50, 30, 60, 0, 1, 50},
    {1, 0, 0, 28, 0, 20, NFM_KIND_HAT, 0, 40, 50, 50, 50, 50, 70, 0, 10, 30, 30, 0, 0, 50, 30, 60, 0, 1, 50},
    {2, 0, 0, 11, 5, 25, NFM_KIND_PERC, 0, 40, 50, 50, 50, 50, 75, 0, 30, 35, 40, 10, 0, 50, 30, 60, 0, 1, 50},
};

/* the PRESETS encoder: any knob's value (Glue first, the default) */
static const uint8_t PKNOB[] = {
    G_GLUE, G_TEMPO, G_SWING, G_LOOSE, G_POLY, G_CHAOS, G_MOTION, G_MUTATE, G_REVERB, G_DELAY, G_FILTER, G_DRIVE, G_LEVEL,
    G_HICUT, G_LOCUT, G_RESO,
    NE_PK_ACID | A_NOTES, NE_PK_TRACK | T_HITFILL,     /* (Notes in Less's old place) */ NE_PK_TRACK | T_PITCH, NE_PK_TRACK | T_EVOLVE,
    NE_PK_TRACK | T_DEV, NE_PK_TRACK | T_STRESS, NE_PK_TRACK | T_SPIKE, NE_PK_TRACK | T_BLEED,
    NE_PK_TRACK | T_FLUID, NE_PK_TRACK | T_LEVEL, NE_PK_TRACK | T_TUNE,
    NE_PK_TRACK | T_MODAMT, NE_PK_TRACK | T_MODRATE, NE_PK_TRACK | T_MODCHANCE,
    NE_PK_ACID | A_CUTOFF, NE_PK_ACID | A_RESO, NE_PK_ACID | A_ENVMOD, NE_PK_ACID | A_DECAY,
    NE_PK_ACID | A_ACCENT, NE_PK_ACID | A_TUNE, NE_PK_ACID | A_LEVEL,
    NE_PK_ACID | A_MODAMT, NE_PK_ACID | A_MODRATE,
    NE_PK_ACID | A_DEV,
    NE_PK_TRACK | T_RLEVEL, NE_PK_TRACK | T_RCOLOR, NE_PK_TRACK | T_RTAIL, NE_PK_TRACK | T_RMOTION,
    NE_PK_TRACK | T_RDRIVE, NE_PK_TRACK | T_RDUCK, NE_PK_TRACK | T_RWIDTH, NE_PK_TRACK | T_RMUTE, NE_PK_TRACK | T_RSEED,
    NE_PK_TRACK | T_ATTACK,                          /* (appended: a saved choice keeps its place) */
};
#define NE_PKNOBS ((int)sizeof PKNOB)
int ne_pknob_target(int v) { return PKNOB[(unsigned)v < (unsigned)NE_PKNOBS ? v : 0]; }

const ne_param_t *ne_param_info(int i)
{
    static ne_param_t pk;                        /* G_PKNOB's range is the table's */
    if (i == G_PKNOB || i == G_SKNOB || i == G_AKNOB) {
        pk = GP[i];
        pk.hi = i == G_PKNOB ? NE_PKNOBS - 1 : NE_PKNOBS;
        return &pk;
    }
    return &GP[(unsigned)i < G_NPARAMS ? i : 0];
}
const ne_param_t *ne_tparam_info(int i) { return &TP[(unsigned)i < T_NPARAMS ? i : 0]; }
int ne_tparam_def(int t, int i) { return i >= T_RLEVEL && i < T_NPARAMS ? TP[i].def : T_DEF[t & 3][(unsigned)i < T_NPARAMS ? i : 0]; }

static const char *const KIND_NAME[NFM_KINDS] = {"Kick", "Snare", "Hat", "Perc", "Click", "Metal", "Clap", "Rumble", "Gen", "Ride", "Wind"};
const char *ne_kind_name(int k) { return (unsigned)k < NFM_KINDS ? KIND_NAME[k] : "?"; }

static void itoa_s(int v, char *b)
{
    char t[12];
    int n = 0;
    unsigned u = (unsigned)(v < 0 ? -v : v);
    if (v < 0)
        *b++ = '-';
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    while (n)
        *b++ = t[--n];
    *b = 0;
}
static void cpy(char *d, const char *s)
{
    while ((*d++ = *s++))
        ;
}
static const char *const MOD_NAME[NFM_MODS] = {"Off", "Phaser", "Flanger", "Chorus", "Ringmod", "Tremolo"};

void ne_param_text(int i, int v, char *b)
{
    switch (i) {
    case G_TEMPO: case G_POLY: itoa_s(v, b); return;
    case G_MIDICH: if (v) itoa_s(v, b); else cpy(b, "All"); return;
    case G_SYNC: cpy(b, v ? "On" : "Off"); return;
    case G_CLOCK: cpy(b, v == NE_CLOCK_INT ? "Internal" : v == NE_CLOCK_USB ? "USB" : v == NE_CLOCK_TRS ? "TRS jack" : "Auto"); return;
    case G_USBAUDIO: cpy(b, v == NE_USB_STEMS ? "Stems" : v == NE_USB_FIRE ? "Pads" : v ? "Audio on" : "Audio off"); return;
    case G_SWITCH: cpy(b, v == NE_SWITCH_1 ? "1 bar" : v == NE_SWITCH_4 ? "4 bars" : v == NE_SWITCH_8 ? "8 bars" : "Now"); return;
    case G_ACIDWAVES: cpy(b, v ? "All" : "Original"); return;
    case G_PFXREL: cpy(b, v == NE_REL_8TH ? "1/8" : v == NE_REL_QUARTER ? "1/4" : v == NE_REL_BAR ? "Bar" : "1/16"); return;
    case G_SELMODE: cpy(b, v == NE_SEL_AB ? "A/B" : v == NE_SEL_COPY ? "Copy" : "Chance"); return;
    case G_PKNOB: case G_SKNOB: case G_AKNOB: {
        if (i != G_PKNOB) {
            if (!v) { cpy(b, i == G_SKNOB ? "Track" : "Page"); return; }
            --v;
        }
        int k = ne_pknob_target(v);
        if (k & NE_PK_ACID) {                    /* "303 Cutoff" */
            cpy(b, "303 ");
            cpy(b + 4, AP[k & ~NE_PK_ACID].name);
        } else {
            if ((k & NE_PK_TRACK) && (k & ~NE_PK_TRACK)>T_RLEVEL) {
                cpy(b,"R "); cpy(b+2,TP[k & ~NE_PK_TRACK].name);
            } else cpy(b, k & NE_PK_TRACK ? TP[k & ~NE_PK_TRACK].name : GP[k].name);
        }
        return;
    }
    case G_HICUT: if (v == 100) { cpy(b, "Open"); return; } break;
    case G_LOCUT: if (!v) { cpy(b, "Open"); return; } break;
    case G_GWIDTH: if (!v) { cpy(b, "Mono"); return; } break;
    case G_RUMBLE: case G_REVERB: case G_DELAY: case G_FILTER: case G_DRIVE: case G_GLUE: case G_MUTATE: case G_GEQ: case G_GCOLOR: if (!v) { cpy(b, "Off"); return; } break;
    }
    itoa_s(v, b);
}

void ne_tparam_text(int i, int v, char *b)
{
    switch (i) {
    case T_HITLESS: case T_HITFILL: case T_RANDLEN:
        itoa_s(v, b);
        while (*b) b++;
        cpy(b, "%");
        return;
    case T_KIND: cpy(b, ne_kind_name(v)); return;
    case T_MUTE: case T_RMUTE: cpy(b, v ? "Muted" : "On"); return;
    case T_RLEVEL: if (!v) { cpy(b, "Off"); return; } break;
    case T_PITCH: if (v) { b[0] = '+'; b[1] = '-'; itoa_s(v, b + 2); } else cpy(b, "Root"); return;
    case T_TUNE: if (v > 0) { b[0] = '+'; itoa_s(v, b + 1); } else itoa_s(v, b); return;
    case T_MOD: cpy(b, MOD_NAME[(unsigned)v < NFM_MODS ? v : 0]); return;
    case T_GRID: cpy(b, v ? "Triplets" : "16ths"); return;
    case T_DRIFT: cpy(b, v ? "In" : "Bypass"); return;
    case T_GCHORDS: cpy(b, v == 1 ? "Stab" : v == 2 ? "Pop" : v == 3 ? "Dub" : "Hold"); return;
    case T_ATTACK:                             /* "Own", "3 ms" .. "400 ms" */
        if (!v) { cpy(b, "Own"); return; }
        itoa_s((int)(nfm_attack_secs((float)v * 0.01f) * 1000.0f + 0.5f), b);
        while (*b) b++;
        cpy(b, " ms");
        return;
    }
    itoa_s(v, b);
}

void ne_aparam_text(int i, int v, char *b)
{
    static const char *const SCALE[NACID_SCALES] = {"Minor", "Phrygian", "Dorian", "Penta", "Blues", "Harm min", "Major"};
    switch (i) {
    case A_NOTES: case A_SLIDES: case A_ACCENTS:
        itoa_s(v, b);
        while (*b) ++b;
        cpy(b, "%");
        return;
    case A_SCALE: cpy(b, SCALE[(unsigned)v < NACID_SCALES ? v : 0]); return;
    case A_MUTE: cpy(b, v ? "Muted" : "On"); return;
    case A_WAVE: {
        static const char *const WAVE[NACID_WAVES] = {"Saw", "Square", "Pulse", "Tri", "Sine", "Duo"};
        cpy(b, WAVE[(unsigned)v < NACID_WAVES ? v : 0]);
        return;
    }
    case A_TUNE: if (v > 0) { b[0] = '+'; itoa_s(v, b + 1); } else itoa_s(v, b); return;
    case A_MOD: cpy(b, MOD_NAME[(unsigned)v < NFM_MODS ? v : 0]); return;
    case A_GRID: cpy(b, v ? "Triplets" : "16ths"); return;
    case A_DRIFT: cpy(b, v ? "In" : "Bypass"); return;
    }
    itoa_s(v, b);
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_TSET, C_PLAY, C_STEP, C_GEN, C_SOUND, C_HIT, C_NOTE, C_CLOCK, C_VOICES, C_PANIC, C_ASET, C_ASTEP, C_SPACE, C_REGRID, C_CLEAR, C_SYNC, C_DENS, C_PERF };
typedef struct {
    uint8_t op;
    int8_t t;
    int16_t a, b, c, d;
} cmd_t;
#define QN 256u                        /* a project_apply() posts ~120 before the audio starts */
static cmd_t q[QN];
static volatile uint32_t q_w, q_r;
static volatile uint8_t hold;          /* ne_restore() is writing: the render stays silent */

static void post(int op, int t, int a, int b, int c, int d)
{
    uint32_t w = q_w;
    if (w - q_r >= QN) {
        ne_dropped++;
        return;
    }
    q[w % QN] = (cmd_t){(uint8_t)op, (int8_t)t, (int16_t)a, (int16_t)b, (int16_t)c, (int16_t)d};
    __asm__ volatile("" ::: "memory");
    q_w = w + 1u;
}

void ne_set(int p, int v) { post(C_SET, 0, p, v, 0, 0); }
void ne_tset(int t, int p, int v) { post(C_TSET, t, p, v, 0, 0); }
void ne_tset_keep(int t, int p, int v) { post(C_TSET, t, p, v, 1, 0); }
void ne_play(int on) { post(C_PLAY, 0, on, 0, 0, 0); }
void ne_step(int t, int s, int on, int vel, int note) { post(C_STEP, t, s, on, vel, note); }
void ne_generate(int t) { post(C_GEN, t, 0, 0, 0, 0); }
void ne_new_sound(int t, int kind) { post(C_SOUND, t, kind, 0, 0, 0); }
void ne_hit(int t, int vel, int note) { post(C_HIT, t, vel, note, 0, 0); }
void ne_perf(int f, int on) { post(C_PERF, 0, f, on, 0, 0); }
void ne_midi_note(int note, int vel) { post(C_NOTE, 0, note, vel, 0, 0); }
void ne_clock(int m) { post(C_CLOCK, 0, m, 0, 0, 0); }
void ne_song_pos(int sixteenths) { post(C_CLOCK, 0, NE_CLK_SPP, sixteenths, 0, 0); }
void ne_voices(int n) { post(C_VOICES, 0, n, 0, 0, 0); }
void ne_panic(void) { post(C_PANIC, 0, 0, 0, 0, 0); }
void ne_space_shift(void) { post(C_SPACE, 0, 0, 0, 0, 0); }
void ne_aset(int p, int v) { post(C_ASET, 0, p, v, 0, 0); }
void ne_astep(int s, int flags, int note) { post(C_ASTEP, 0, s, flags, note, 0); }
void ne_regrid(int t, int on) { post(C_REGRID, t, on, 0, 0, 0); }
void ne_clear(void) { post(C_CLEAR, -1, 0, 0, 0, 0); }
void ne_density(int t, int v) { post(C_DENS, t, v, 0, 0, 0); }
void ne_clear_track(int t) { post(C_CLEAR, t, 0, 0, 0, 0); }
void ne_sync(uint32_t at) { post(C_SYNC, 0, (int16_t)(at & 0xffffu), (int16_t)(at >> 16), 0, 0); }

/* ------------------------------------------------------------ the state --- */
static int16_t gpar[G_NPARAMS], tpar[NE_TRACKS][T_NPARAMS];
static float lvl_base[NE_TRACKS];      /* each sound's own level (its recipe's): Level trims it */

static float pct(int v) { return (float)v * 0.01f; }

static void apply_level(int t)
{
    nfm_set_param(&fm, t, NFM_LEVEL, lvl_base[t] * pct(tpar[t][T_LEVEL]) * 1.25f);
}

static void apply_fx(int p, int v)
{
    static const int8_t FX_OF[G_NPARAMS] = {[G_REVERB] = NFX_REVERB + 1, [G_DELAY] = NFX_DELAY + 1,
                                            [G_FILTER] = NFX_FILTER + 1, [G_DRIVE] = NFX_DRIVE + 1};
    int e = FX_OF[p] - 1;
    nfx_set_on(&fx, e, v > 0);
    nfx_set_amount(&fx, e, pct(v));
}

/* the master filter: a resonant low-pass (Hi cut, 100 Hz..20 kHz) and a high-pass (Lo cut, 20 Hz..
 * 2 kHz), TPT state variable filters, per channel. Both open: not run. */
static float mf_g[2], mf_k, mf_s[2][2][2];       /* [lp, hp][channel][state] */
static float mf_kg[2], mf_h[2];                  /* each one's g + k and 1 / (1 + g (g + k)): no divide a frame */
static uint8_t mf_on[2];
NFM_HOT static float exp2_(float x)                      /* (nfx.c's) */
{
    union { float f; uint32_t u; } v;
    int i;
    float f, p;
    if (x < -126.0f)
        return 0.0f;
    if (x > 126.0f)
        x = 126.0f;
    i = (int)x;
    if ((float)i > x)
        --i;
    f = x - (float)i;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    v.u = (uint32_t)(i + 127) << 23;
    return v.f * p;
}
#include "nrumble.h"
static nrumble rumble[NE_TRACKS];
static float rumble_input[NE_TRACKS][64];
/* GEN: one track (the first of kind Gen) plays ngen instead of an FM voice, its steps as energy. Its
 * tables and state in the pool (33 kB); its material made in the main loop (ne_work). */
#include "ngen.h"
static ngen gen NE_POOL;
static int16_t gen_mem[NGEN_MEM_WORDS] NE_POOL;
static volatile int8_t gen_t = -1;               /* the track playing it, -1 none */
static float gen_buf[2][64], gen_gain, gen_peak;
/* LOW-PASS per track (T_LPF): two soft poles, 0 open .. 100 at ~140 Hz, gliding; open, out of the way.
 * The drums' in each voice (nfm_engine.lp_k), the Gen track's after everything (tones and noise). */
static float lp_x[NE_TRACKS] = {0.3f, 0.3f, 0.3f, 0.3f}, gen_lp[2][2];
static float tan_pi(float x);
static void lp_follow(void)
{
    int t;
    for (t = 0; t < NE_TRACKS; t++) {
        int v = tpar[t][T_LPF];
        float xt = v ? 13000.0f / NE_SR * exp2_(-6.5f * pct(v)) : 0.3f, w;
        lp_x[t] += (xt - lp_x[t]) * 0.1f;           /* (a block of 256: ~25 ms) */
        if (!v && lp_x[t] > 0.295f)
            lp_x[t] = 0.3f;
        w = tan_pi(lp_x[t]);
        fm.lp_k[t] = lp_x[t] < 0.3f ? w / (1.0f + w) : 0.0f;
    }
}
static float tan_pi(float x);
#define GEN_LEVEL 2.5f                           /* ngen's level to a drum's */
static void rumble_stop(void)                    /* (the tails: the rumbles and the Gen track, which rings out) */
{
    for (int t=0;t<NE_TRACKS;++t) nr_stop(&rumble[t]);
    ngen_release(&gen);
}
int ne_gen_track(void) { return gen_t; }
void ne_work(void)
{
    int i;
    if (gen_t < 0)
        return;
    for (i = 0; i < 4 && ngen_work(&gen); i++)
        ;
}
static uint32_t gen_seed(int v) { return 0x9e3779b9u * (uint32_t)(v + 1) ^ 0x67656e21u; }
/* its way out, frozen when its track goes (another bank, another kind): level, sends, low-pass, bus */
static struct { float lvl, rev, dly, lpk; uint8_t dir, on; } gen_out;
/* the 303's scales as sets of the twelve (nacid's order) */
static const uint16_t gen_masks[NACID_SCALES] = {0x5ADu, 0x5ABu, 0x6ADu, 0x4A9u, 0x4E9u, 0x9ADu, 0xAB5u};
/* each block: which track, its knobs, the 303's key (its root, Tune, its scale) */
static void gen_follow(void)
{
    int t, g = -1;
    if (gen_t >= 0 && fm.slot[gen_t].kind == NFM_KIND_GEN)
        g = gen_t;                               /* (it stays where it is; the UI allows one) */
    for (t = 0; t < NE_TRACKS && g < 0; t++)
        if (fm.slot[t].kind == NFM_KIND_GEN)
            g = t;
    if (g != gen_t) {                            /* gone: it rings out as it was; another: it plays on */
        if (g < 0)
            ngen_release(&gen);
        gen_t = (int8_t)g;
    }
    if (g < 0)
        return;
    gen_out.on = 1;
    gen_out.lvl = GEN_LEVEL * pct(tpar[g][T_LEVEL]);
    gen_out.rev = pct(tpar[g][T_REVERB]) * 0.5f;
    gen_out.dly = pct(tpar[g][T_DELAY]) * 0.5f;
    gen_out.lpk = fm.lp_k[g];
    gen_out.dir = (uint8_t)(fm.direct >> g & 1u);
    ngen_set_param(&gen, NGEN_COMPLEXITY, tpar[g][T_GCOMPLEX]);
    ngen_set_param(&gen, NGEN_MOVEMENT, tpar[g][T_GMOVE]);
    ngen_set_param(&gen, NGEN_SPREAD, tpar[g][T_GSPREAD]);
    ngen_set_param(&gen, NGEN_NOISE, tpar[g][T_GNOISE]);
    ngen_set_param(&gen, NGEN_INERTIA, tpar[g][T_GINERTIA]);
    ngen_set_param(&gen, NGEN_DECAY, tpar[g][T_GDECAY]);
    ngen_set_param(&gen, NGEN_DEVIANCE, tpar[g][T_DEV]);
    ngen_set_param(&gen, NGEN_CHORDS, tpar[g][T_GCHORDS]);
    ngen_new_sound(&gen, gen_seed(tpar[g][T_GSEED]));
    {
        float tu = acid.tune;
        int k = 36 + seq.root + (int)(tu < 0.0f ? tu - 0.5f : tu + 0.5f);
        ngen_set_key(&gen, k, gen_masks[acid.scale < NACID_SCALES ? acid.scale : 0]);
    }
}
/* at each of its steps: the pattern as it is now (replanned if it moved), then the step's energy */
static void gen_step(uint32_t step, float step_len)
{
    nseq_track *tr;
    int i, ch;
    if (gen_t < 0)
        return;
    tr = &seq.track[gen_t];
    if ((tr->triplet && step % 4u == 3u) || tr->last < 0 || !tr->length)
        return;
    ch = tr->length != gen.len;
    for (i = 0; i < tr->length; i++) {
        uint8_t v = tr->step[i].on ? tr->step[i].vel : 0u;
        if (gen.vel[i] != v) {
            gen.vel[i] = v;
            ch = 1;
        }
    }
    if (ch)
        ngen_pattern(&gen, gen.vel, tr->length);
    if (!tr->mute)
        ngen_step(&gen, tr->last, (uint32_t)(tr->triplet ? step_len * (4.0f / 3.0f) : step_len));
}
/* into the effects' source: its level, its sends; the direct bus at Bypass. Muted it rings out (~0.4 s
 * down, a fifth of that up again); its track gone (another bank, another kind) it lets go as after its
 * last step, on the level and sends it had. */
#define GEN_DOWN 0.0036f                         /* (1 - e^(-64 / (0.4 s))) */
#define GEN_UP 0.018f
static void gen_render(float *l, float *r, float *rev, float *dly, int n)
{
    int t = gen_t, i;
    float to, g, dg, *ol = l, *or_ = r, pk = 0.0f;
    if (!gen_out.on || n > 64)
        return;
    to = t < 0 || !seq.track[t].mute ? gen_out.lvl * fm.master : 0.0f;   /* (gone: its own release) */
    if (t < 0 && !ngen_active(&gen)) {           /* rung out: away */
        ngen_stop(&gen);
        gen_out.on = 0;
        gen_gain = 0.0f;
        return;
    }
    if (to <= 0.0f && (gen_gain < 1e-4f || !ngen_active(&gen))) {
        gen_gain = 0.0f;
        gen_peak *= 0.9f;
        if (!ngen_active(&gen))
            return;
    }
    nfm_zero(gen_buf, sizeof gen_buf);
    ngen_render(&gen, gen_buf[0], gen_buf[1], n);
    g = gen_gain;
    dg = (to - g) * (to > g ? GEN_UP : GEN_DOWN) * (float)n * (1.0f / 64.0f);
    dg /= (float)n;
    if (fm.dir_l && gen_out.dir) {
        ol = fm.dir_l;
        or_ = fm.dir_r;
    }
    if (gen_out.lpk > 0.0f) {                        /* (the trapezoid's one-poles, twice) */
        float k = gen_out.lpk;
        int c;
        for (c = 0; c < 2; c++)
            for (i = 0; i < n; i++) {
                float x = gen_buf[c][i], y;
                y = (x - gen_lp[c][0]) * k;
                x = y + gen_lp[c][0];
                gen_lp[c][0] = x + y;
                y = (x - gen_lp[c][1]) * k;
                x = y + gen_lp[c][1];
                gen_lp[c][1] = x + y;
                gen_buf[c][i] = x;
            }
    } else {                                         /* open: the poles follow, so closing it is smooth */
        gen_lp[0][0] = gen_lp[0][1] = gen_buf[0][n - 1];
        gen_lp[1][0] = gen_lp[1][1] = gen_buf[1][n - 1];
    }
    for (i = 0; i < n; i++) {
        float a, b;
        g += dg;
        a = gen_buf[0][i] * g;
        b = gen_buf[1][i] * g;
        ol[i] += a;
        or_[i] += b;
        if (rev) rev[i] += (a + b) * gen_out.rev;
        if (dly) dly[i] += (a + b) * gen_out.dly;
        a = a < 0.0f ? -a : a;
        b = b < 0.0f ? -b : b;
        if (a > pk) pk = a;
        if (b > pk) pk = b;
    }
    gen_gain = g < 0.0f ? 0.0f : g;
    gen_peak = pk > gen_peak ? pk : gen_peak * 0.9f;
}
static void rumble_hit(int slot, float velocity)
{
    if (fm.slot[slot].kind==NFM_KIND_KICK && !tpar[slot][T_MUTE] &&
        !tpar[slot][T_RMUTE] && tpar[slot][T_LEVEL]>0 && velocity>0.0f) {
        rumble[slot].amount=pct(tpar[slot][T_RLEVEL]);
        nr_kick(&rumble[slot],NE_SR*60.0f/seq.bpm);
    }
}
/* THE STEMS (ne_stem_buf): each part as it goes into the mix, before the sum's soft clip and the limiter. What
 * plays straight into the mix (the 303, Rumble, Gen) is taken as the mix after it less the mix before. None of
 * it is NFM_HOT: it only runs while a computer records, and the RAM's code space is nearly full. */
static float (*st)[NE_STEM_N];                   /* this block's (NULL: none) */
static float st_mf;                              /* the master filter's share (LIVE Low- and High-pass), gliding */
static int st_gen;                               /* the track Gen plays on, or rings out on */
#define STEM_OF(t) ((t) < 3 ? NE_ST_T1 + (t) : NE_ST_T4L)
/* a voice's frames: mono the mean of both sides, so a hit in the middle is as loud as in the mix */
__attribute__((noinline)) static void stem_voice(int slot, const float *mono, float gain, int offset, int n)
{
    float *a = st[STEM_OF(slot)] + fm.stem_at + offset, *b = slot == 3 ? st[NE_ST_T4R] + fm.stem_at + offset : 0;
    float gr = fm.tap_r * fm.master, g = gain * fm.master;
    int i;
    if (b)
        g = 2.0f * g - gr;                       /* (its left) */
    for (i = 0; i < n; i++) {
        a[i] += mono[i] * g;
        if (b)
            b[i] += mono[i] * gr;
    }
}
NFM_HOT static void rumble_tap(int slot, const float *mono, float gain, int offset, int n)
{
    if (st) stem_voice(slot, mono, gain, offset, n);
    if (fm.slot[slot].kind!=NFM_KIND_KICK || !tpar[slot][T_RLEVEL] ||
        tpar[slot][T_MUTE] || tpar[slot][T_RMUTE]) return;
    for (int i=0;i<n && offset+i<64;++i) rumble_input[slot][offset+i]+=mono[i]*gain;
}
static float tan_pi(float x)                     /* tan(pi x), up to x 0.3 (13 kHz): nfx.c's */
{
    float t, t2;
    if (x > 0.3f)
        x = 0.3f;
    t = x * 3.14159265f;
    t2 = t * t;
    return t * (1.0f + t2 * (0.33333333f + t2 * (0.13333333f + t2 * (0.05396825f + t2 * 0.02186949f))));
}
static void master_filter(void)
{
    int i;
    float hc = 100.0f * exp2_(7.6438562f * pct(gpar[G_HICUT])), lc = 20.0f * exp2_(6.6438562f * pct(gpar[G_LOCUT]));
    mf_on[0] = gpar[G_HICUT] < 100 && !ne_stems;
    mf_on[1] = gpar[G_LOCUT] > 0 && !ne_stems;
    mf_g[0] = tan_pi(hc / NE_SR);
    mf_g[1] = tan_pi(lc / NE_SR);
    mf_k = 2.0f - 1.9f * pct(gpar[G_RESO]);       /* 2: no peak .. 0.1: a sharp one */
    for (i = 0; i < 2; i++) {
        float k = i ? 2.0f - 0.6f * (2.0f - mf_k) : mf_k;   /* (the high-pass: a gentler peak) */
        mf_kg[i] = mf_g[i] + k;
        mf_h[i] = 1.0f / (1.0f + mf_g[i] * (mf_g[i] + k));
    }
}
/* log2(x), x > 0; to about 1e-4, and continuous where the exponent steps (the polynomial was ln's up to
 * 0.3.2: the Glue's level read up to 1.8 dB low, then jumped back at each power of 2, a click in its gain) */
NFM_HOT static float log2_(float x)
{
    union { float f; uint32_t u; } v;
    float e, m;
    v.f = x;
    e = (float)((int)(v.u >> 23 & 255u) - 127);
    v.u = (v.u & 0x7FFFFFu) | 0x3F800000u;
    m = v.f;
    return e - 2.5128774f + (4.070135f + (-2.1206994f + (0.64514372f - 0.081614486f * m) * m) * m) * m;
}

/* GLUE: a light mastering chain, all of it off at 0 (Glue's amount, the Master page; the rest on the Glue
 * page):
 *   COMPRESSOR  both channels together (the louder one leads). Attack 25 ms, release 120 ms; the amount
 *               lowers the threshold (-8 .. -28 dB) and raises the ratio (2:1 .. 6:1). A transient
 *               EXPANDER in it (a fast level over a slow one, up to +1.2 dB on a hit at 100, in over
 *               1.5 ms) gives back the punch. Glue mix: how much of it, in parallel with what goes in (100: all of it).
 *               Over 60 it also warms (nfm_sat, more towards 100: over the top).
 *   EQ          five bands that sum back to the signal (one-pole splits at 90, 700, 2000, 9000 Hz). The
 *               mix's balance over and under 700 Hz is followed (~1.5 s) and leaned towards a slope of
 *               -4.5 dB an octave ("pinky": a share of the way, up to 3 dB each side); a little more
 *               foundation (under 90 Hz), less box (90 .. 700), more air (over 9 kHz); de-harsh: 2 .. 9 kHz
 *               turned down while it stands out (followed ~15 ms in, 100 ms out). Glue EQ: 50 is the set
 *               it was tuned to (pinky 54 %, air +2 dB, foundation +1.1, box -0.8, de-harsh 12 %), 100
 *               twice that, 0 flat.
 *   WIDTH       the sides (the difference) under 120 Hz taken out, the lows in mono; Width scales the rest
 *               (0 mono, 50 as it was, 100 twice as wide).
 *   COLOR       an inflator (its curve 0: a little louder at low levels, denser near the top), blended in.
 * The loudness of it all is matched to what goes in (both followed over ~300 ms): it glues and colours,
 * the volume stays (that is the MASTER's).
 * Then the LIMITER, always on: it takes any peak over the ceiling (-0.3 dBFS; -1 dBFS with the Glue on,
 * room for what a DAC makes between samples) at once and lets go over 60 ms, so the output never passes
 * 0 dBFS. (Levels in log2.) */
#define GL_ATT 0.000907f                         /* 1 - exp(-1 / (0.025 s * 44100)) */
#define GL_REL 0.000189f                         /* 120 ms */
#define GL_FATT 0.0443f                          /* the expander's fast level: 0.5 ms in, 20 ms out */
#define GL_FREL 0.00113f
#define GL_SATT 0.00113f                         /* ...its slow level: 20 ms in, 200 ms out */
#define GL_SREL 0.000113f
#define GL_MATCH 0.0048f                         /* per 64-frame block: ~300 ms */
#define GQ_TILT 0.00097f                         /* per block: 1.5 s */
#define GQ_HATT 0.092f                           /* per block: 15 ms, 100 ms */
#define GQ_HREL 0.0144f
#define GQ_PINK 0.29f                            /* energy over / under 700 Hz at -4.5 dB an octave */
#define GQ_HARSH 0.11f                           /* 2 .. 9 kHz's share of it: twice the slope's */
#define GW_LOW 0.01695f                          /* the sides' lows: 120 Hz */
#define LIM_REL 0.99962f                         /* 60 ms */
static float gl_env, gl_thr, gl_slope, gl_mix, gl_xamt, lim_env, lim_ceil = 0.966f;   /* -0.3 dBFS */
static float gl_ein, gl_eout, gl_mk = 1.0f, gl_mk_to = 1.0f;   /* the loudness match */
static float gl_fast, gl_slow;
static nfm_sat gl_sat[2];
static uint8_t gl_on;
NFM_HOT_DATA static const float GQ_C[4] = {0.01274f, 0.09492f, 0.24795f, 0.72260f};   /* 90, 700, 2000, 9000 Hz */
static float gq_lp[2][4], gq_g[5] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f}, gq_dg[5];
static float gq_set[5], gq_pink, gq_harsh;       /* the static bands (log2), the pinky's and de-harsh's amounts */
static float gq_elo = 1e-6f, gq_ehi = 0.29e-6f, gq_eh = 1e-9f, gq_e = 1e-8f;   /* followed */
static float gw_side, gw_lp[2], gc_wet;
static uint8_t gq_on;
/* the Glue's warmth to a new amount, going on from where it is (nfm_sat_set starts it over: its DC, its
 * loudness match and its last input reset at each turn of a Glue knob, a click) */
static void glue_sat(nfm_sat *s, float amount)
{
    nfm_sat k = *s;
    if (amount == k.amount && k.pre > 0.0f)
        return;
    nfm_sat_set(s, amount);
    if (k.pre <= 0.0f)                           /* (the first time) */
        return;
    s->u1 = (k.u1 - k.bias) * (s->pre / k.pre) + s->bias;
    s->dc = k.dc;
    s->x1 = k.x1;
    s->ein = k.ein;
    s->eout = k.eout;
    s->adapt = k.adapt;
    s->gain = k.gain;
}
static void glue_set(void)
{
    float a = pct(gpar[G_GLUE]), ratio = 2.0f + 4.0f * a * a, q = pct(gpar[G_GEQ]) * 2.0f;
    gl_on = gpar[G_GLUE] > 0 && !ne_stems;
    gl_thr = (-8.0f - 20.0f * a) * (1.0f / 6.0206f);
    gl_slope = 1.0f - 1.0f / ratio;
    gl_mix = pct(gpar[G_GMIX]);
    gl_xamt = 0.1f * a;                          /* log2 per octave of transient: 0.2 at most (+1.2 dB) */
    glue_sat(&gl_sat[0], a > 0.6f ? (a - 0.6f) * 2.0f : 0.0f);   /* 0 .. 0.8 */
    glue_sat(&gl_sat[1], gl_sat[0].amount);
    gq_on = gpar[G_GEQ] > 0;
    gq_set[0] = 0.18f * q;                       /* foundation +1.1 dB (log2 x 6.02) */
    gq_set[1] = -0.13f * q;                      /* box -0.8 dB */
    gq_set[2] = gq_set[3] = 0.0f;
    gq_set[4] = 0.33f * q;                       /* air +2 dB */
    gq_pink = 0.54f * q;
    gq_harsh = 0.24f * q;
    if (gq_pink > 1.0f)
        gq_pink = 1.0f;
    gw_side = pct(gpar[G_GWIDTH]) * 2.0f;
    gc_wet = pct(gpar[G_GCOLOR]);
    lim_ceil = gl_on ? 0.891f : 0.966f;          /* -1 / -0.3 dBFS */
}
NFM_HOT static inline float absf(float x) { return x < 0.0f ? -x : x; }
/* the compressor's gain for one frame: the levels followed every frame, the gain worked out every 8th
 * (log and exp are dear in the audio interrupt) and slid to between them */
static float gl_g = 1.0f, gl_dg, gl_x;            /* gl_x: the expander's lift (log2), glided in (~1.5 ms) */
static uint8_t gl_ctl;
NFM_HOT static inline float glue_gain(float a, float b)
{
    float x = absf(a) > absf(b) ? absf(a) : absf(b);
    gl_env += (x > gl_env ? GL_ATT : GL_REL) * (x - gl_env);
    gl_fast += (x > gl_fast ? GL_FATT : GL_FREL) * (x - gl_fast);
    gl_slow += (x > gl_slow ? GL_SATT : GL_SREL) * (x - gl_slow);
    if (gl_ctl == 0u) {
        float over = gl_env > 1e-6f ? log2_(gl_env) - gl_thr : -1.0f, l = over > 0.0f ? -over * gl_slope : 0.0f;
        float to, x = 0.0f;
        if (gl_slow > 1e-5f && gl_fast > gl_slow) {   /* a hit: up by how far it stands over the slow level */
            float t = log2_(gl_fast) - log2_(gl_slow);
            x = gl_xamt * (t > 2.0f ? 2.0f : t);
        }
        gl_x += 0.114f * (x - gl_x);             /* (at once it was a dB in 8 frames: a tick on a hit) */
        l += gl_x;
        to = l != 0.0f ? exp2_(l) : 1.0f;
        to = 1.0f - gl_mix + gl_mix * to;
        gl_dg = (to - gl_g) * 0.125f;
        if (absf(gl_dg) > ne_glue_slew * gl_g)
            ne_glue_slew = absf(gl_dg) / gl_g;
        gl_ctl = 8u;
    }
    gl_ctl--;
    gl_g += gl_dg;
    return gl_g;
}
/* the EQ's band gains for the next block, from the levels followed (before it: no loop), slid to */
NFM_HOT static void glue_eq_block(float elo, float ehi, float eh, float e, uint32_t k)
{
    float l[5], r;
    int i;
    gq_elo += GQ_TILT * (elo - gq_elo);
    gq_ehi += GQ_TILT * (ehi - gq_ehi);
    gq_e += (e > gq_e ? GQ_HATT : GQ_HREL) * (e - gq_e);
    gq_eh += (eh > gq_eh ? GQ_HATT : GQ_HREL) * (eh - gq_eh);
    for (i = 0; i < 5; i++)
        l[i] = gq_set[i];
    if (gq_elo > 1e-7f && gq_ehi > 1e-9f) {      /* pinky: a quarter of the energy's log2 each side */
        float t = 0.25f * gq_pink * (log2_(GQ_PINK * gq_elo) - log2_(gq_ehi));
        t = t < -0.5f ? -0.5f : t > 0.5f ? 0.5f : t;
        l[0] -= t;
        l[1] -= t;
        l[2] += t;
        l[3] += t;
        l[4] += t;
    }
    r = gq_e > 1e-8f ? gq_eh / gq_e : 0.0f;
    if (r > GQ_HARSH) {                          /* de-harsh: towards the share, down 6 dB at most */
        float t = 0.5f * gq_harsh * (log2_(r) - log2_(GQ_HARSH));
        l[3] -= t > 1.0f ? 1.0f : t;
    }
    for (i = 0; i < 5; i++)
        gq_dg[i] = ((l[i] != 0.0f ? exp2_(l[i]) : 1.0f) - gq_g[i]) / (float)k;
}
/* the EQ, one channel: the bands (what lies between the splits) each at its gain */
NFM_HOT static inline float glue_eq(float x, float *s, float *elo, float *ehi, float *eh)
{
    float b0, b1, b2, b3;
    s[0] += GQ_C[0] * (x - s[0]);
    s[1] += GQ_C[1] * (x - s[1]);
    s[2] += GQ_C[2] * (x - s[2]);
    s[3] += GQ_C[3] * (x - s[3]);
    b0 = s[0];
    b1 = s[1] - s[0];
    b2 = s[2] - s[1];
    b3 = s[3] - s[2];
    *elo += s[1] * s[1];
    *ehi += (x - s[1]) * (x - s[1]);
    *eh += b3 * b3;
    return gq_g[0] * b0 + gq_g[1] * b1 + gq_g[2] * b2 + gq_g[3] * b3 + gq_g[4] * (x - s[3]);
}
/* the inflator (its curve 0: 1.5 s - 0.5 s^3 - (s^2 - 2 s^3 + s^4) / 16 on s = |x| up to 1, flat at 1), its 1
 * at the limiter's ceiling, blended in by Color; as a gain on x, so no sign to carry */
#define GC_IN 1.122f                             /* 1 / the ceiling with the Glue on (-1 dBFS) */
NFM_HOT static inline float inflate(float x)
{
    float s = absf(x) * GC_IN;
    if (s > 1.0f) {
        x = x < 0.0f ? -0.891f : 0.891f;
        s = 1.0f;
    }
    return x * (1.0f + gc_wet * (0.5f - s * (0.0625f + s * (0.375f + s * 0.0625f))));
}
/* a block's energy in and out (out as if before the makeup): the makeup that brings it back (-12 .. +12 dB) */
NFM_HOT static void glue_match(float ein, float eout)
{
    float want, r = gl_mk_to;
    gl_ein += GL_MATCH * (ein - gl_ein);
    gl_eout += GL_MATCH * (eout - gl_eout);
    if (gl_ein < 1e-8f || gl_eout < 1e-9f)
        return;
    want = gl_ein / gl_eout;
    want = want < 0.0625f ? 0.0625f : want > 16.0f ? 16.0f : want;
    r = 0.5f * (r + want / r);                   /* sqrt, from the last value */
    gl_mk_to = 0.5f * (r + want / r);
}
static void glue_reset(void)                     /* all of it from rest (a start: the same sound each time) */
{
    int i;
    gl_env = gl_ein = gl_eout = gl_fast = gl_slow = gl_dg = gl_x = lim_env = 0.0f;
    gl_mk = gl_mk_to = gl_g = 1.0f;
    gl_ctl = 0u;
    gl_sat[0].pre = gl_sat[1].pre = 0.0f;       /* (glue_sat then sets it from nothing) */
    for (i = 0; i < 8; i++)
        gq_lp[i >> 2][i & 3] = 0.0f;
    for (i = 0; i < 5; i++) {
        gq_g[i] = 1.0f;
        gq_dg[i] = 0.0f;
    }
    gq_elo = 1e-6f;
    gq_ehi = 0.29e-6f;
    gq_eh = 1e-9f;
    gq_e = 1e-8f;
    gw_lp[0] = gw_lp[1] = 0.0f;
}
NFM_HOT static inline float lim_gain(float a, float b)   /* the limiter's gain for one frame */
{
    float y = absf(a) > absf(b) ? absf(a) : absf(b);
    lim_env = y > lim_env ? y : lim_env * LIM_REL;
    return lim_env > lim_ceil ? lim_ceil / lim_env : 1.0f;
}

/* GLITCHES, by Chaos: a beat repeat (the last sixteenth, eighth or thirty-second again and again), a
 * stretch played backwards, or a TAPE STOP (the mix slowing down to nothing). In the phrase's bars 4 and
 * 8 they come on the beat, and most in its last quarter, the way into the next bar: never past the bar's
 * end. Elsewhere only now and then, on an eighth off the beat (the "and"), an eighth long.
 * The mix goes into a ring of 16384 frames (int16, 0.37 s: an eighth down to 41 BPM, a beat down to 82;
 * longer ones are shortened), which stops taking while a repeat or a reverse plays from it (a tape stop
 * goes on recording: it plays what is coming, slower and slower).
 * Chances, Chaos squared x: 0.9 each eighth of bar 4's and 8's last quarter, 0.3 each eighth of their
 * third quarter, 0.15 each of their first two beats, 0.08 each offbeat eighth elsewhere (40: one fill
 * in three, elsewhere one in about three phrases).
 * A beat repeat is an eighth long at most, and an eighth goes by before the next glitch: a repeat, a
 * pause, a repeat. With swing its sixteenths and thirty-seconds come on the swung grid (long, short):
 * it repeats the sixteenth before the last, from its start, for each of them. */
#define GX_LEN 16384u
#define GX_FADE 96u                              /* frames: a repeat's round into the next, a reverse's ends */
#define GX_XF 256u                               /* frames (5.8 ms): from the mix into a glitch and back out */
enum { GX_REPEAT, GX_REVERSE, GX_TAPE, GX_RSTREAM };   /* (RSTREAM: a held Reverse, piece by piece, recording on) */
#define GX_HELD 0x40000000u                      /* a held one's length, until its key's end is known */
static int16_t gx_buf[GX_LEN][2] NE_POOL;
static uint32_t gx_w;                            /* the next frame written (counts on) */
static uint32_t gx_at, gx_start, gx_t, gx_len, gx_slice;   /* when, from where, how far, how long */
static uint8_t gx_pending, gx_on, gx_mode;
static uint32_t gx_seg[4], gx_nseg, gx_si, gx_p, gx_back;  /* a repeat: its pieces' lengths, where it is, how far back it reads */
static uint32_t gx_quiet;                        /* the step from which a glitch may come again */
static uint8_t gx_hand, gx_all, gx_pf;           /* a key's (not Chaos's); on everything (the direct bus too); its NE_PF_ */
static float gx_sd[2];                           /* a gap in the ring: the jump across it, eased away (below) */
static uint32_t gx_sn;                           /* ...frames of it left */
static int8_t gx_nf = -1;                        /* a key's next, set up as it starts (the one before plays out first) */
static float gx_nlen;                            /* ...the sixteenth's length then */
static uint32_t gx_nend;                         /* ...its length (GX_HELD: until its key's end is known) */
static void perf_apply(int f, float step_len);
volatile uint32_t ne_repeat_max;                 /* frames: the longest repeat (tests) */
static float gx_rp, gx_dr;                       /* the tape: how far it has played, its slowing per frame */
static uint32_t gx_rng = 0x676c6974u;
static float gx_rnd(void)
{
    gx_rng ^= gx_rng << 13;
    gx_rng ^= gx_rng >> 17;
    gx_rng ^= gx_rng << 5;
    return (float)(gx_rng >> 8) * (1.0f / 16777216.0f);
}
static float gx_m, gx_wet[2];                    /* this frame's share of the glitch, and the glitch itself (the stems) */
static uint32_t gx_clock;                        /* frames, in step with the sequencer's clock */
/* a repeat of k sixteenths (0.5, 1, 2), from the one before: its pieces; 0 if they will not do */
static int gx_repeat(float k, float step_len)
{
    float sw = seq.swing * 0.5f * step_len;      /* (as nseq: the off-beat sixteenths this much later) */
    uint32_t i;
    if (k < 2.0f && sw >= 1.0f && 2.0f * step_len <= (float)(GX_LEN - 2u * GX_FADE)) {
        float l1 = step_len + sw, l2 = step_len - sw;   /* the swung pair: long, short */
        gx_back = (uint32_t)(2.0f * step_len);
        if (k < 1.0f) {
            gx_seg[0] = gx_seg[1] = (uint32_t)(l1 * 0.5f);
            gx_seg[2] = gx_seg[3] = (uint32_t)(l2 * 0.5f);
            gx_nseg = 4u;
        } else {
            gx_seg[0] = (uint32_t)l1;
            gx_seg[1] = (uint32_t)l2;
            gx_nseg = 2u;
        }
    } else {
        gx_back = gx_seg[0] = (uint32_t)(step_len * k);
        gx_nseg = 1u;
    }
    for (i = 0; i < gx_nseg; i++)
        if (gx_seg[i] < 4u * GX_FADE)
            return 0;
    gx_si = gx_p = 0;
    return 1;
}
static void glitch_step(uint32_t step, float delay, float step_len)
{
    float c = pct(gpar[G_CHAOS]), chance, r;
    uint32_t ps = step % (8u * NE_BAR), pos = ps % NE_BAR, left = NE_BAR - pos, n, sl, len;
    int fill = ps / NE_BAR == 3u || ps / NE_BAR == 7u;
    if (gx_on || gx_pending || (int32_t)(step - gx_quiet) < 0)
        return;
    if (fill)                                    /* bars 4 and 8: on the beat, the second half by eighths */
        chance = pos & 1u ? 0.0f : pos >= 12u ? 0.9f : pos >= 8u ? 0.3f : pos & 3u ? 0.0f : 0.15f;
    else                                         /* elsewhere: the eighth off the beat */
        chance = pos % 4u == 2u ? 0.08f : 0.0f;
    if (chance <= 0.0f || gx_rnd() >= c * c * chance)
        return;
    n = fill ? (left < 4u ? left : 4u) : 2u;     /* its length in steps: to the bar's end at most */
    if (fill && left > 4u && gx_rnd() < 0.4f)
        n = left < 8u ? left : 8u;
    r = gx_rnd();
    gx_mode = r < 0.3f ? GX_REVERSE : r < 0.55f ? GX_TAPE : GX_REPEAT;
    if (gx_mode == GX_REPEAT && n > 2u)          /* a repeat: an eighth at most */
        n = 2u;
    len = (uint32_t)(step_len * (float)n);
    if (gx_mode == GX_REVERSE) {                 /* the last stretch as long as it, backwards */
        while (len > GX_LEN - 2u * GX_FADE && n > 1u)
            len = (uint32_t)(step_len * (float)(n >>= 1));
        sl = len;
    } else if (gx_mode == GX_TAPE) {             /* it falls behind by half its length: within the ring */
        while (len / 2u > GX_LEN - 4u * GX_FADE && n > 1u)
            len = (uint32_t)(step_len * (float)(n >>= 1));
        sl = len;
        gx_rp = 0.0f;
        gx_dr = 1.0f / (float)len;
    } else {                                     /* a sixteenth or an eighth; at the end of a fill a 32nd */
        float k = fill && pos >= 12u && gx_rnd() < 0.5f ? 0.5f : gx_rnd() < 0.5f || !fill ? 1.0f : 2.0f;
        if (!gx_repeat(k, step_len))
            return;
        sl = gx_back;
        gx_quiet = step + n + 2u;                /* an eighth without */
    }
    gx_hand = gx_all = 0;
    gx_pf = gx_mode == GX_REVERSE ? NE_PF_REVERSE : gx_mode == GX_TAPE ? NE_PF_TAPE :   /* (its key lights) */
            gx_nseg == 4u || gx_back < (uint32_t)(step_len * 0.75f) ? NE_PF_ROLL :
            gx_nseg == 1u && gx_back > (uint32_t)(step_len * 1.5f) ? NE_PF_REP8 : NE_PF_REP16;
    if (sl < 4u * GX_FADE || sl > GX_LEN - 2u * GX_FADE || len < 4u * GX_FADE || len < 2u * GX_XF)
        return;
    if (gx_mode == GX_REPEAT && len > ne_repeat_max)
        ne_repeat_max = len;
    gx_slice = sl;
    gx_len = len;
    gx_at = seq.now + (uint32_t)delay;
    gx_nf = -1;
    gx_pending = 1;
}
NFM_HOT static inline void gx_put(float a, float b)
{
    uint32_t i = gx_w++ & (GX_LEN - 1u);
    float x = a * 16384.0f, y = b * 16384.0f;
    if (gx_sn) {                                 /* after a gap (a repeat or a reverse stopped it): from where
                                                  * it stopped, so a later glitch reading across it hears no jump */
        float k = (float)--gx_sn * (1.0f / GX_XF);
        if (gx_sn == GX_XF - 1u) {
            uint32_t j = (i - 1u) & (GX_LEN - 1u);
            gx_sd[0] = (float)gx_buf[j][0] - x;
            gx_sd[1] = (float)gx_buf[j][1] - y;
        }
        x += gx_sd[0] * k;
        y += gx_sd[1] * k;
    }
    gx_buf[i][0] = (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
    gx_buf[i][1] = (int16_t)(y > 32767.0f ? 32767.0f : y < -32768.0f ? -32768.0f : y);
}
/* one frame through: recorded, or replaced by the glitch */
NFM_HOT static inline void glitch(float *a, float *b)
{
    uint32_t i;
    float w, x, y;
    if (gx_pending && (int32_t)(gx_clock - gx_at) >= 0) {
        if (gx_nf >= 0) {                        /* a key's: its pieces now, the one before ended */
            perf_apply(gx_nf, gx_nlen);
            gx_nf = -1;
        }
        gx_pending = 0;
        gx_on = 1;
        gx_t = 0;
        ne_glitches++;
        gx_start = gx_w;                         /* the glitch reads what came before this frame */
    }
    gx_clock++;
    if (!gx_on) {
        gx_m = 0.0f;
        gx_put(*a, *b);
        return;
    }
    if (gx_mode == GX_TAPE) {                    /* the speed falls from 1 to 0: read behind, in between */
        float sp = 1.0f - (float)gx_t * gx_dr, f;
        if (sp < 0.0f)                           /* (held: stopped, until its key's end) */
            sp = 0.0f;
        uint32_t j;
        gx_put(*a, *b);
        i = (uint32_t)gx_rp;
        f = gx_rp - (float)i;
        j = (gx_start + i + 1u) & (GX_LEN - 1u);
        i = (gx_start + i) & (GX_LEN - 1u);
        w = (1.0f / 16384.0f) * (sp < 0.25f ? sp * 4.0f : 1.0f);   /* quieter as it stops */
        x = ((float)gx_buf[i][0] + ((float)gx_buf[j][0] - (float)gx_buf[i][0]) * f) * w;
        y = ((float)gx_buf[i][1] + ((float)gx_buf[j][1] - (float)gx_buf[i][1]) * f) * w;
        gx_rp += sp;
    } else if (gx_mode == GX_RSTREAM) {          /* each piece the one that just went by, backwards */
        uint32_t p = gx_t % gx_slice;
        if (!p)
            gx_start = gx_w;
        i = (gx_start - 1u - p) & (GX_LEN - 1u);
        x = (float)gx_buf[i][0];
        y = (float)gx_buf[i][1];
        if (p < GX_FADE && gx_t >= gx_slice) {   /* out of the piece before (read on past its end), no gap */
            uint32_t j = (gx_start - 2u * gx_slice - 1u - p) & (GX_LEN - 1u);
            w = (float)p * (1.0f / GX_FADE);
            x = (float)gx_buf[j][0] + (x - (float)gx_buf[j][0]) * w;
            y = (float)gx_buf[j][1] + (y - (float)gx_buf[j][1]) * w;
        }
        x *= 1.0f / 16384.0f;
        y *= 1.0f / 16384.0f;
        gx_put(*a, *b);
    } else if (gx_mode == GX_REPEAT) {           /* round and round; a round's end runs into what came just
                                                  * before its start, so the next round follows on, no gap */
        uint32_t sg = gx_seg[gx_si], p = gx_p, base = gx_start - gx_back;
        i = (base + p) & (GX_LEN - 1u);
        x = (float)gx_buf[i][0];
        y = (float)gx_buf[i][1];
        if (p + GX_FADE > sg) {
            uint32_t j = (base + p - sg) & (GX_LEN - 1u);
            w = (float)(p + GX_FADE - sg) * (1.0f / GX_FADE);
            x += ((float)gx_buf[j][0] - x) * w;
            y += ((float)gx_buf[j][1] - y) * w;
        }
        x *= 1.0f / 16384.0f;
        y *= 1.0f / 16384.0f;
        if (++gx_p >= sg) {                      /* the next piece, from the start */
            gx_p = 0;
            gx_si = (gx_si + 1u) % gx_nseg;
        }
    } else {                                     /* (Chaos's reverse) backwards: whole, faded only at its ends */
        i = (gx_start - 1u - gx_t) & (GX_LEN - 1u);
        w = gx_t < GX_FADE ? (float)gx_t / GX_FADE : gx_len - gx_t < GX_FADE ? (float)(gx_len - gx_t) / GX_FADE : 1.0f;
        x = (float)gx_buf[i][0] * (1.0f / 16384.0f) * w;
        y = (float)gx_buf[i][1] * (1.0f / 16384.0f) * w;
    }
    {   /* in and out: from the mix to the glitch and back */
        float m = gx_t < GX_XF ? (float)gx_t / GX_XF : gx_len - gx_t < GX_XF ? (float)(gx_len - gx_t) / GX_XF : 1.0f;
        *a += (x - *a) * m;
        *b += (y - *b) * m;
        gx_m = m;
        gx_wet[0] = x;
        gx_wet[1] = y;
    }
    if (++gx_t >= gx_len) {
        gx_on = 0;
        if (gx_mode == GX_REPEAT || gx_mode == GX_REVERSE)
            gx_sn = GX_XF;                       /* (it was not taking: a gap) */
    }
}

/* PERFORM (ne_perf): the LIVE page's effect keys, and Chaos's picks of the bus effects.
 * Repeat 1/16, 1/8, Roll (1/32), Reverse and Tape stop play from the glitches' ring (above), held: a
 * repeat goes round until the end, Reverse plays each piece that went by backwards (an eighth, or a
 * sixteenth when two eighths are more than the ring), Tape stop slows to nothing over half a bar (as
 * much as the ring holds) and stays quiet. They take in the direct bus too, Chaos's do not.
 * On the bus, after the glitches: Low-pass and High-pass move the master filter (a beat to close, back
 * in 30 ms), Gate cuts each sixteenth's second half, Crush (11 kHz, 5-6 bits). Echo and Wash throw the
 * whole mix into the delay (its feedback up) or the reverb (four times as long), and their tails ring
 * out: the returns stay up for a while after.
 * A key's effect ends on the next sixteenth, eighth, quarter or bar after its key is let go (G_PFXREL);
 * Chaos's last to the bar's end, from the third or the fourth beat of bars 4 and 8, and pass the tracks
 * at Drift Bypass by (with one there, no Low-pass or High-pass: the master filter is on everything). */
#define PF_RING ((1u << NE_PF_REP16) | (1u << NE_PF_REP8) | (1u << NE_PF_ROLL) | (1u << NE_PF_REVERSE) | (1u << NE_PF_TAPE))
volatile uint16_t ne_perf_on;
static uint16_t pf_held, pf_rel, pf_open, pf_key;   /* keys down; let go, waiting for the grid; no end yet; a key's (not Chaos's) */
static uint8_t pf_all;                           /* a key's bus effect is on: on everything (the direct bus too) */
static uint32_t pf_from[NE_PFX], pf_to[NE_PFX];  /* the bus effects': when on, when off (frames) */
static int8_t pf_ring = -1;                      /* the ring effect a key asks for, to start on the next step */
static float pf_lp, pf_hp, pf_gd, pf_cm, pf_ds, pf_rs, pf_dk, pf_rk;   /* each one's amount, gliding */
static float pf_ph = 2.0f, pf_dph, pf_g = 1.0f, pf_ca, pf_cb;           /* Gate's phase, its gain; Crush's held frame */
static float pf_tg = 1.0f;                       /* Gate's gain on this frame (1: open) */
static uint32_t pf_sync, pf_cn;                  /* Gate: the next step's frame; Crush's count */
static float pf_in[2];                           /* the master filter's last input: Low-pass starts from it */
static const char *const PF_NAME[NE_PFX] = {"REPEAT 1/16", "REPEAT 1/8", "ROLL 1/32", "REVERSE", "TAPE STOP",
                                            "LOW-PASS", "HIGH-PASS", "GATE", "CRUSH", "ECHO", "WASH"};
const char *ne_perf_name(int f) { return (unsigned)f < NE_PFX ? PF_NAME[f] : ""; }
static int pf_live(int f, uint32_t now)          /* a bus effect: on at frame now */
{
    return (int32_t)(now - pf_from[f]) >= 0 && ((pf_open >> f & 1u) || (int32_t)(now - pf_to[f]) < 0);
}
static void perf_key(int f, int on)
{
    uint16_t b;
    if ((unsigned)f >= NE_PFX)
        return;
    b = (uint16_t)(1u << f);
    if (on) {
        pf_held |= b;
        pf_rel &= (uint16_t)~b;
        if (b & PF_RING)
            pf_ring = (int8_t)f;                 /* (the last pressed wins) */
        else {
            if (!pf_live(f, seq.now))
                pf_from[f] = seq.now;
            pf_open |= b;
            pf_key |= b;
        }
        return;
    }
    if (!(pf_held & b))
        return;
    pf_held &= (uint16_t)~b;
    if (!seq.playing) {                          /* stopped: no grid to wait for */
        pf_open &= (uint16_t)~b;
        pf_to[f] = seq.now;
        if (pf_ring == f)
            pf_ring = -1;
        return;
    }
    pf_rel |= b;
}
/* a key's ring effect: its pieces in the ring as long as it will hold (as it starts: glitch()) */
__attribute__((noinline)) static void perf_apply(int f, float step_len)
{
    float k = f == NE_PF_ROLL ? 0.5f : f == NE_PF_REP8 ? 2.0f : 1.0f;
    if (f == NE_PF_REVERSE) {
        float sl = 2.0f * step_len;
        while (2.0f * sl > (float)(GX_LEN - 4u * GX_FADE) && sl > 8.0f * GX_FADE)
            sl *= 0.5f;
        gx_mode = GX_RSTREAM;
        gx_slice = (uint32_t)sl;
    } else if (f == NE_PF_TAPE) {
        float l = 8.0f * step_len;
        if (l > 2.0f * (float)(GX_LEN - 4u * GX_FADE))
            l = 2.0f * (float)(GX_LEN - 4u * GX_FADE);
        gx_mode = GX_TAPE;
        gx_rp = 0.0f;
        gx_dr = 1.0f / l;
    } else {
        while (k * step_len > (float)(GX_LEN - 2u * GX_FADE) && k > 0.5f)
            k *= 0.5f;
        if (!gx_repeat(k, step_len)) {           /* (not in the ring: as good as gone) */
            gx_back = gx_seg[0] = 4u * GX_FADE;
            gx_nseg = 1u;
            gx_si = gx_p = 0;
        }
        gx_mode = GX_REPEAT;
    }
    gx_hand = gx_all = 1;                        /* (from the mix as it is: no jump) */
    gx_pf = (uint8_t)f;
    gx_len = gx_nend;
}
/* ...from frame at; one playing (a key's or Chaos's) fades out first, ending there (or as soon as its
 * way out allows), and the new one fades in from the mix as it ends: never a jump */
static void perf_ring(int f, uint32_t at, float step_len)
{
    if (gx_on) {
        uint32_t len = at - gx_at, min = gx_t + GX_XF;
        gx_len = len > min ? len : min;
        at = gx_at + gx_len;
    }
    gx_nf = (int8_t)f;
    gx_nlen = step_len;
    gx_nend = GX_HELD;
    gx_pf = (uint8_t)f;                          /* (its key lit from now) */
    gx_hand = 1;
    gx_at = at;
    gx_pending = 1;
}
/* each step (from on_step): keys' effects start and end on the grid, Chaos picks, Gate keeps time */
static void perf_step(uint32_t step, float delay, float step_len)
{
    static const uint8_t DIV[4] = {1, 2, 4, 16};
    uint32_t at = seq.now + (uint32_t)delay, ps = step % (8u * NE_BAR), pos = ps % NE_BAR;
    int g = gpar[G_PFXREL], f;
    uint32_t div = DIV[(unsigned)g < 4u ? g : 0];
    pf_sync = at;
    pf_dph = 1.0f / step_len;
    if (pf_ring >= 0) {
        if (!(gx_hand && (gx_on || gx_pending) && gx_pf == pf_ring))
            perf_ring(pf_ring, at, step_len);    /* (else: playing already, its key down again) */
        pf_ring = -1;
    }
    if (step % div == 0u && pf_rel)
        for (f = 0; f < NE_PFX; f++)
            if (pf_rel >> f & 1u) {
                if ((1u << f) & PF_RING) {
                    if (gx_hand && gx_pf == f && (gx_on || gx_pending)) {
                        uint32_t len, now;
                        if ((int32_t)(at - gx_at) <= 0)   /* (it starts here or later: it ends on the next) */
                            continue;
                        len = at - gx_at;
                        now = gx_on ? gx_t + GX_XF : 2u * GX_XF;
                        if (gx_pending && gx_nf >= 0)     /* (not started yet: when it does) */
                            gx_nend = len > now ? len : now;
                        else
                            gx_len = len > now ? len : now;
                    }
                } else {
                    pf_to[f] = at;
                    pf_open &= (uint16_t)~(1u << f);
                }
                pf_rel &= (uint16_t)~(1u << f);
            }
    if ((ps / NE_BAR == 3u || ps / NE_BAR == 7u) && (pos == 8u || pos == 12u)) {   /* Chaos: one now and then */
        float c = pct(gpar[G_CHAOS]);
        if (c > 0.0f && gx_rnd() < c * c * (pos == 8u ? 0.2f : 0.3f)) {
            int lo = fm.direct || acid.still ? NE_PF_GATE : NE_PF_LOWPASS;   /* (the master filter is on everything) */
            f = lo + (int)(gx_rnd() * (float)((pos == 8u ? NE_PF_ECHO : NE_PFX) - lo));
            if (f >= NE_PFX)
                f = NE_PFX - 1;
            if (!pf_live(f, at) && !(pf_held >> f & 1u)) {
                pf_key &= (uint16_t)~(1u << f);
                pf_from[f] = at;
                pf_to[f] = at + (uint32_t)(step_len * (float)(NE_BAR - pos));
            }
        }
    }
}
/* each block, before it: the bus effects' amounts glide (in a beat, out in 30 ms) and the master filter
 * follows them; the throws' returns stay up while their tails ring */
static void perf_follow(uint32_t now, uint32_t n)
{
    float beat = 60.0f / seq.bpm * NE_SR, up = (float)n / (beat > 1.0f ? beat : 1.0f), fast = (float)n / (0.03f * NE_SR),
          ten = (float)n / (0.01f * NE_SR), was_lp = pf_lp, was_hp = pf_hp;
    uint16_t on = 0;
    int f;
    for (f = NE_PF_LOWPASS; f < NE_PFX; f++)
        if (pf_live(f, now))
            on |= (uint16_t)(1u << f);
    if (!gx_on && !gx_pending)
        gx_hand = gx_all = 0;
    if (gx_on || gx_pending)
        on |= (uint16_t)(1u << gx_pf);
    ne_perf_on = on;
    pf_all = (uint8_t)((on & pf_key) != 0);
    if (!seq.playing)                            /* (Gate, stopped: sixteenths of the tempo) */
        pf_dph = 4.0f / beat;
#define PF_GO(x, bit, a, b) (x) = (on >> (bit) & 1u) ? ((x) + (a) > 1.0f ? 1.0f : (x) + (a)) : ((x) - (b) < 0.0f ? 0.0f : (x) - (b))
    PF_GO(pf_lp, NE_PF_LOWPASS, up, fast);
    PF_GO(pf_hp, NE_PF_HIGHPASS, up, fast);
    PF_GO(pf_gd, NE_PF_GATE, ten, ten);
    PF_GO(pf_cm, NE_PF_CRUSH, ten, ten);
    PF_GO(pf_ds, NE_PF_ECHO, ten, ten);
    PF_GO(pf_rs, NE_PF_WASH, ten, ten);
#undef PF_GO
    /* the returns: up with the throw, down over 2 s after (the tails heard out) */
    pf_dk = pf_ds > pf_dk ? pf_ds : pf_dk - (float)n / (2.0f * NE_SR);
    pf_rk = pf_rs > pf_rk ? pf_rs : pf_rk - (float)n / (2.0f * NE_SR);
    if (pf_dk < 0.0f) pf_dk = 0.0f;
    if (pf_rk < 0.0f) pf_rk = 0.0f;
    fx.x_dret = 0.8f * pf_dk;
    fx.x_fb = 0.3f * pf_dk;
    fx.x_rret = 0.9f * pf_rk;
    fx.x_t60 = 3.0f * pf_rk;
    if (was_lp + was_hp > 0.0f || pf_lp + pf_hp > 0.0f) {   /* the master filter, closed this far further */
        int i, user_lp = gpar[G_HICUT] < 100 && !ne_stems, user_hp = gpar[G_LOCUT] > 0 && !ne_stems;
        master_filter();
        if (pf_lp > 0.0f) {
            float hc = 20000.0f * exp2_(-6.3f * pf_lp), uc = 100.0f * exp2_(7.6438562f * pct(gpar[G_HICUT]));
            if (!user_lp && was_lp <= 0.0f) {     /* (it was not running: as if it had, on what came last) */
                mf_s[0][0][0] = mf_s[0][1][0] = 0.0f;
                mf_s[0][0][1] = pf_in[0];
                mf_s[0][1][1] = pf_in[1];
            }
            mf_on[0] = 1;
            mf_g[0] = tan_pi((hc < uc ? hc : uc) / NE_SR);
        }
        if (pf_hp > 0.0f) {
            float lc = 20.0f * exp2_(5.6f * pf_hp), uc = 20.0f * exp2_(6.6438562f * pct(gpar[G_LOCUT]));
            if (!user_hp && was_hp <= 0.0f)
                mf_s[1][0][0] = mf_s[1][0][1] = mf_s[1][1][0] = mf_s[1][1][1] = 0.0f;
            mf_on[1] = 1;
            mf_g[1] = tan_pi((lc > uc ? lc : uc) / NE_SR);
        }
        {
            float k0 = 2.0f - 0.8f * (pf_lp > pf_hp ? pf_lp : pf_hp);   /* a soft peak as it moves */
            if (k0 < mf_k)
                mf_k = k0;
        }
        for (i = 0; i < 2; i++) {
            float k = i ? 2.0f - 0.6f * (2.0f - mf_k) : mf_k;
            mf_kg[i] = mf_g[i] + k;
            mf_h[i] = 1.0f / (1.0f + mf_g[i] * (mf_g[i] + k));
        }
    }
}
/* one frame: Gate, then Crush (only while either is up) */
NFM_HOT static inline void perf_bus(float *a, float *b, uint32_t now)
{
    pf_tg = 1.0f;
    if (pf_gd > 0.0f) {
        float tg;
        if (now == pf_sync)
            pf_ph = 0.0f;
        tg = pf_ph < 0.5f ? 1.0f : 0.0f;
        pf_ph += pf_dph;
        if (!seq.playing && pf_ph >= 1.0f)
            pf_ph -= 1.0f;
        pf_g += (tg - pf_g) * 0.008f;            /* (~3 ms each way: no click on a bass) */
        tg = 1.0f - pf_gd * (1.0f - pf_g);
        *a *= tg;
        *b *= tg;
        pf_tg = tg;
    }
    if (pf_cm > 0.0f) {
        if (++pf_cn >= 4u) {
            pf_cn = 0;
            pf_ca = (float)((int)(*a * 24.0f + 64.5f) - 64) * (1.0f / 24.0f);
            pf_cb = (float)((int)(*b * 24.0f + 64.5f) - 64) * (1.0f / 24.0f);
        }
        *a += (pf_ca - *a) * pf_cm;
        *b += (pf_cb - *b) * pf_cm;
    }
}

NFM_HOT static inline float svf(float x, int f, float *s, int hp)
{
    float g = mf_g[f], hpo = (x - mf_kg[f] * s[0] - s[1]) * mf_h[f];
    float bp = g * hpo + s[0], lp;
    s[0] = g * hpo + bp;
    lp = g * bp + s[1];
    s[1] = g * bp + lp;
    return hp ? hpo : lp;
}

static void gset(int p, int v)
{
    if ((unsigned)p >= G_NPARAMS)
        return;
    {
        const ne_param_t *info = ne_param_info(p);
        v = v < info->lo ? info->lo : v > info->hi ? info->hi : v;
    }
    gpar[p] = (int16_t)v;
    switch (p) {
    case G_TEMPO: if (!ne_ext) { seq.bpm = (float)v; ne_bpm_x10 = (uint16_t)(v * 10); } break;
    case G_SWING: seq.swing = pct(v); break;
    case G_LOOSE: seq.loose = pct(v); break;
    case G_POLY: seq.max_poly = (uint8_t)v; break;
    case G_OVERLAP:
        for (int t = 0; t < NE_TRACKS; ++t) nfm_set_choke(&fm, t, !(v & (1 << t)));
        break;
    case G_CHAOS: nfx_set_chaos(&fx, pct(v)); break;
    case G_MOTION: nfx_set_motion(&fx, pct(v)); break;
    case G_SPACE: nfx_set_space(&fx, pct(v)); break;
    case G_REVERB: case G_DELAY: case G_FILTER: case G_DRIVE: apply_fx(p, v); acid_route(0); break;
    case G_LEVEL: fm.master = pct(v); break;
    case G_HICUT: case G_LOCUT: case G_RESO: master_filter(); break;
    case G_GLUE: case G_GMIX: case G_GEQ: case G_GCOLOR: case G_GWIDTH: glue_set(); break;
    case G_USBAUDIO:
        ne_usb_audio = v == 1;                   /* (the Fire's port has no computer to send to) */
        if (ne_stems != (v == NE_USB_STEMS)) {
            ne_stems = v == NE_USB_STEMS;
            master_filter();                     /* (the stems go without it and the Glue) */
            glue_set();
        }
        break;
    case G_MUTATE: break;                        /* (read at the quarters) */
    case G_RUMBLE: case G_RTONE: case G_RLENGTH: case G_RMOTION: break; /* retired 873 controls */
    case G_SELMODE: case G_ACIDWAVES: case G_SYNC: case G_SWITCH: break;     /* (the UI's) */
    }
}

static void tset_k(int t, int p, int v, int keep)
{
    nseq_track *tr;
    if ((unsigned)t >= NE_TRACKS || (unsigned)p >= T_NPARAMS)
        return;
    v = v < TP[p].lo ? TP[p].lo : v > TP[p].hi ? TP[p].hi : v;
    tpar[t][p] = (int16_t)v;
    tr = &seq.track[t];
    switch (p) {
    case T_BARS: if (!keep) nseq_resize(&seq, t, v * nseq_bar(tr)); break;   /* (now: longer repeats it) */
    case T_RANDLEN:                    /* back to 0: the length is Bars again, not the last draw */
        nseq_set_flag(&seq, t, NSEQ_FLAG_LEN_RANDOM, v);
        if (!v && !keep) nseq_resize(&seq, t, tpar[t][T_BARS] * nseq_bar(tr));
        break;
    case T_HITFILL: nseq_set_fill(&seq, t, v); break;   /* (a new pattern's; turned: ne_density) */
    case T_HITLESS: break;             /* retired: kept in projects */
    case T_PITCH: nseq_set_flag(&seq, t, NSEQ_FLAG_PITCH_RANGE, v); break;
    case T_EVOLVE: nseq_set_flag(&seq, t, NSEQ_FLAG_EVOLVE, v); break;
    case T_MUTE: nseq_set_flag(&seq, t, NSEQ_FLAG_MUTE, v); break;
    case T_DEV: nfm_set_macro(&fm, t, NFM_DEVIANCE, pct(v)); break;
    case T_STRESS: nfm_set_macro(&fm, t, NFM_STRESS, pct(v)); break;
    case T_SPIKE: nfm_set_macro(&fm, t, NFM_SPIKE, pct(v)); break;
    case T_BLEED: nfm_set_macro(&fm, t, NFM_BLEED, pct(v)); break;
    case T_FLUID: nfm_set_macro(&fm, t, NFM_FLUID, pct(v)); break;
    case T_ATTACK: nfm_set_attack(&fm, t, pct(v)); break;
    case T_LEVEL: apply_level(t); break;
    case T_TUNE: fm.slot[t].tune = (float)v; break;
    case T_REVERB: nfx_set_slot(&fx, t, NFX_REVERB, pct(v)); break;
    case T_DELAY: nfx_set_slot(&fx, t, NFX_DELAY, pct(v)); break;
    case T_FILTER: nfx_set_slot(&fx, t, NFX_FILTER, pct(v)); break;
    case T_DRIVE: nfx_set_slot(&fx, t, NFX_DRIVE, pct(v)); break;
    case T_MOD: fm.mod[t].type = (uint8_t)v; break;
    case T_MODAMT: fm.mod[t].amount = pct(v); break;
    case T_MODRATE: fm.mod[t].rate = pct(v); break;
    case T_MODCHANCE: fm.mod[t].chance = pct(v); break;
    case T_DRIFT: fm.direct = (uint8_t)(v ? fm.direct & ~(1u << t) : fm.direct | 1u << t); break;
    case T_KIND: break;                /* takes effect with the next new sound */
    case T_GRID: nseq_set_flag(&seq, t, NSEQ_FLAG_TRIPLET, v); break;
    case T_DYN: nseq_set_flag(&seq, t, NSEQ_FLAG_DYN, v); break;
    case T_RTAIL: rumble[t].tail=pct(v); break;
    case T_RCOLOR: rumble[t].colour=pct(v); break;
    case T_RDRIVE: rumble[t].drive=pct(v); break;
    case T_RDUCK: rumble[t].duck_amount=pct(v); break;
    case T_RWIDTH: rumble[t].width=pct(v); break;
    case T_RMOTION: rumble[t].motion=pct(v); break;
    case T_RSEED: rumble[t].requested_seed=(uint8_t)v; break;
    case T_RLEVEL: rumble[t].amount=pct(v); break;
    case T_RMUTE: if (v) nr_stop(&rumble[t]); break;
    }
    (void)tr;
}
static void tset(int t, int p, int v) { tset_k(t, p, v, 0); }

/* A new pattern for a drum track: its Bars, whatever length an undo, a scene or an earlier random draw
 * left it at, unless Rnd len's chance draws one (nseq_generate) */
static void generate(int t)
{
    nseq_set_length(&seq, t, tpar[t][T_BARS] * nseq_bar(&seq.track[t]));
    nseq_generate(&seq, t);
}

/* ------------------------------------------------------------ the acid line --- */
static int16_t apar[A_NPARAMS];

static void aset(int p, int v)
{
    if ((unsigned)p >= A_NPARAMS)
        return;
    v = v < AP[p].lo ? AP[p].lo : v > AP[p].hi ? AP[p].hi : v;
    apar[p] = (int16_t)v;
    switch (p) {
    case A_BARS: nacid_resize(&acid, v * acid.bar); break;
    case A_NOTES: acid.p[NACID_P_DENSITY] = pct(v); break;
    case A_SLIDES: acid.p[NACID_P_SLIDES] = pct(v); break;
    case A_ACCENTS: acid.p[NACID_P_ACCENTS] = pct(v); break;
    case A_OCTAVES: acid.p[NACID_P_OCTAVES] = pct(v); break;
    case A_SCALE: acid.scale = (uint8_t)v; break;
    case A_EVOLVE: acid.p[NACID_P_EVOLVE] = pct(v); break;
    case A_MUTE: acid.mute = (uint8_t)v; break;
    case A_CUTOFF: acid.p[NACID_P_CUTOFF] = pct(v); nacid_touch(&acid); break;
    case A_RESO: acid.p[NACID_P_RESO] = pct(v); nacid_touch(&acid); break;
    case A_ENVMOD: acid.p[NACID_P_ENVMOD] = pct(v); nacid_touch(&acid); break;
    case A_DECAY: acid.p[NACID_P_DECAY] = pct(v); nacid_touch(&acid); break;
    case A_ACCENT: acid.p[NACID_P_ACCENT] = pct(v); break;
    case A_WAVE: acid.wave = (uint8_t)v; break;
    case A_TUNE: acid.tune = (float)v; break;
    case A_LEVEL: acid.p[NACID_P_LEVEL] = pct(v); break;
    case A_REVERB: case A_DELAY: case A_FILTER: case A_DRIVE: acid_route(0); break;
    case A_MOD: acid.mod.type = (uint8_t)v; break;
    case A_MODAMT: acid.mod.amount = pct(v); break;
    case A_MODRATE: acid.mod.rate = pct(v); break;
    case A_MODCHANCE: acid.mod.chance = pct(v); break;
    case A_CHAOS: acid.p[NACID_P_CHAOS] = pct(v); break;
    case A_DEV: acid.p[NACID_P_DEVIANCE] = pct(v); break;
    case A_GRID: nacid_set_grid(&acid, v); break;
    case A_DRIFT: acid.still = (uint8_t)!v; break;
    }
}

/* the acid line's effects: its drive as set, its sends by chance step by step (up to the levels set),
 * the moving filter by chance a bar at a time (bar: a new chance for the filter, else it stays) */
static void acid_route(int bar)
{
    float amt[NFX_EFFECTS], drive, send[2];
    int filter;
    amt[NFX_FILTER] = pct(apar[A_FILTER]);
    amt[NFX_DRIVE] = pct(apar[A_DRIVE]);
    amt[NFX_DELAY] = pct(apar[A_DELAY]);
    amt[NFX_REVERB] = pct(apar[A_REVERB]);
    nfx_route(&fx, amt, &filter, &drive, send);
    nacid_route(&acid, bar ? filter : acid.ins_f_to > 0.5f && amt[NFX_FILTER] > 0.0f, drive, send[1], send[0]);
}

/* MUTATE: in the phrase's bars 4 and 8, a quarter at a time, by chance a different set of tracks plays:
 * each track's mute flipped with a chance of 0.45 (at least one changes, at least one plays). At the
 * next quarter it is back to the mutes as set (tpar, apar), or another set. A quarter's chance: Mutate
 * x 0.4, the last quarter x 0.8. Decided at the step before (the sequencer has picked a step's hits by
 * the time it tells us of it). A track with its Drift at Bypass keeps its mute as set. */
static uint8_t mx_on;
static float gx_rnd(void);
static void mute_set(int t, int m)
{
    if (t == NE_ACID)
        acid.mute = (uint8_t)m;
    else
        nseq_set_flag(&seq, t, NSEQ_FLAG_MUTE, m);
}
static void mutate_step(uint32_t step)
{
    uint32_t ps = (step + 1u) % (8u * NE_BAR), pos = ps % NE_BAR;
    float m = pct(gpar[G_MUTATE]);
    int t, flip = 0, plays = 0, n = 0;
    uint8_t mu[NE_TRACKS + 1], in[NE_TRACKS + 1];
    if (pos % 4u)
        return;
    if (mx_on) {                                 /* back to the mutes as set */
        for (t = 0; t < NE_TRACKS; t++)
            mute_set(t, tpar[t][T_MUTE]);
        mute_set(NE_ACID, apar[A_MUTE]);
        mx_on = 0;
    }
    if ((ps / NE_BAR != 3u && ps / NE_BAR != 7u) || m <= 0.0f || gx_rnd() >= m * (pos == 12u ? 0.8f : 0.4f))
        return;
    for (t = 0; t <= NE_TRACKS; t++) {
        mu[t] = (uint8_t)(t == NE_ACID ? apar[A_MUTE] : tpar[t][T_MUTE]);
        if (t == NE_ACID ? acid.still : fm.direct >> t & 1)
            continue;                            /* (past it) */
        in[n++] = (uint8_t)t;
        if (gx_rnd() < 0.45f) {
            mu[t] ^= 1u;
            flip = 1;
        }
    }
    if (!n)                                      /* every track past it */
        return;
    if (!flip) {
        t = in[(int)(gx_rnd() * (float)n) % n];
        mu[t] ^= 1u;
    }
    for (t = 0; t <= NE_TRACKS; t++)
        plays += !mu[t];
    if (!plays)                                  /* never silence: one plays */
        mu[in[(int)(gx_rnd() * (float)n) % n]] = 0;
    for (t = 0; t <= NE_TRACKS; t++)
        mute_set(t, mu[t]);
    mx_on = 1;
    ne_mutates++;
}

/* the drums' intensity, for the acid line's Deviance (a quarter at a time): how busy the playing tracks
 * are (their hits in a bar's worth, by velocity, the ones off the eighths more) and how hard they sound
 * (Edge, Drive, by their levels); the effects' Chaos a little. 0 calm .. 1 hard; nothing playing, 0. */
static float acid_mood;
static float drum_mood(void)
{
    float hits = 0.0f, snd = 0.0f, w = 0.0f, m;
    int t, s;
    for (t = 0; t < NE_TRACKS; t++) {
        const nseq_track *tr = &seq.track[t];
        float h = 0.0f, lv = pct(tpar[t][T_LEVEL]);
        if (tr->mute || !tr->length)
            continue;
        for (s = 0; s < tr->length; s++)                    /* (off the eighths; in triplets off the beats) */
            if (tr->step[s].on)
                h += (float)tr->step[s].vel * ((tr->triplet ? s % 3 : s % 2) ? 1.3f / 127.0f : 1.0f / 127.0f);
        hits += h * (float)nseq_bar(tr) / (float)tr->length;
        snd += lv * (0.6f * pct(tpar[t][T_SPIKE]) + 0.8f * pct(tpar[t][T_DRIVE]) * pct(gpar[G_DRIVE]));
        w += lv;
    }
    if (w <= 0.0f)
        return 0.0f;
    hits = (hits * 0.85f - 3.0f) * (1.0f / 18.0f);   /* (0.85: velocities lean high since 0.3.7, read as before) */
    snd /= w;
    m = 0.55f * (hits < 0.0f ? 0.0f : hits > 1.0f ? 1.0f : hits) + 0.45f * (snd > 1.0f ? 1.0f : snd) +
        0.15f * pct(gpar[G_CHAOS]);
    return m > 1.0f ? 1.0f : m;
}

/* Deviance 90..100: the sound itself wanders, a step at each sixteenth (so as fast however many hits it
 * plays), each hit from where the one before left off, never back. Spread after n bars: 0.3 (normalised:
 * gone from its kind) in 128 bars at 90, in 8 at 100. Below 90 nothing of this; the per-hit variation
 * is as it was at every value. Not the 303 (its own Deviance), not a muted track. */
static const float WANDER[11] = {0.00663f, 0.00761f, 0.00874f, 0.01004f, 0.01154f, 0.01325f,
                                 0.01522f, 0.01748f, 0.02008f, 0.02307f, 0.0265f};
static void wander_step(void)
{
    int t;
    for (t = 0; t < NE_TRACKS; t++)
        if (tpar[t][T_DEV] >= 90 && !seq.track[t].mute)
            nfm_wander(&fm, t, WANDER[tpar[t][T_DEV] - 90]);
}

/* the drums' clock steps the acid line (and the glitches: below) */
static void glitch_step(uint32_t step, float delay, float step_len);
static void on_step(void *ctx, uint32_t step, float delay, float step_len)
{
    (void)ctx;
    if (step == 0u)
        nacid_reset(&acid);
    acid.root = seq.root;
    if (acid.length && (acid.bar != NACID_TBAR || step % 4u != 3u))   /* its place from the drums' clock too */
        acid.pos = (uint8_t)(nseq_elapsed(&seq, step, acid.bar == NACID_TBAR) % acid.length);
    if (acid.bar != NACID_TBAR) {
        acid_route(acid.pos % NACID_BAR == 0 || acid.pos >= acid.length);
        nacid_step(&acid, delay, step_len);
    } else if (step % 4u != 3u) {                /* triplets: as nseq's, not swung */
        acid_route(acid.pos % NACID_TBAR == 0 || acid.pos >= acid.length);
        nacid_step(&acid, (float)(step % 4u) * step_len * (1.0f / 3.0f), step_len * (4.0f / 3.0f));
    }
    if (apar[A_DEV] > 0 && step % 4u == 0u)
        acid_mood = drum_mood();
    nacid_feel(&acid, acid_mood, (int)(step % (8u * NE_BAR)));
    gen_step(step, step_len);
    perf_step(step, delay, step_len);
    glitch_step(step, delay, step_len);
    mutate_step(step);
    wander_step();
    if (step % NE_BAR == 0u)
        nfx_bar(&fx, step_len * (float)NE_BAR);
}
static uint32_t sp_acid, sp_gen, sp_seq, sp_all, sp_frames;   /* Audio Load's split (ne_take_split) */
__attribute__((noinline)) static void stem_block(int k)   /* a block begins: silence, where the returns go */
{
    int c;
    fm.stem_fx[0] = st ? st[NE_ST_FXL] : 0;
    fm.stem_fx[1] = st ? st[NE_ST_FXR] : 0;
    fm.stem_at = 0;
    if (st)
        for (c = 0; c < NE_STEMS; c++)
            nfm_zero(st[c], (unsigned)k * 4u);
}
/* k (-1, then 1) x the mix into a part's stem: what was added in between */
__attribute__((noinline)) static void stem_take(int c, int dir, const float *l, const float *r, int n, float k)
{
    float *a = st[c] + fm.stem_at, *b = c == NE_ST_T4L ? st[NE_ST_T4R] + fm.stem_at : 0;
    int i;
    if (dir && fm.dir_l) {                       /* (Drift at Bypass: the direct bus) */
        l = fm.dir_l;
        r = fm.dir_r;
    }
    for (i = 0; i < n; i++)
        if (b) {
            a[i] += k * l[i];
            b[i] += k * r[i];
        } else {
            a[i] += 0.5f * k * (l[i] + r[i]);
        }
}
__attribute__((noinline)) static void stem_rumble(int t, const float *l, const float *r, int n, float k)
{
    static uint8_t on;                           /* (one that is silent: nothing to take) */
    if (k < 0.0f)
        on = (uint8_t)(rumble[t].dirty || rumble[t].remaining);
    if (on)
        stem_take(STEM_OF(t), 0, l, r, n, k);
}
/* a frame of an effect on the whole mix: w of it (a, b) on the FX pair, everything's own sound down by as much.
 * all: the tracks at Drift Bypass too (Chaos's pass them by) */
__attribute__((noinline)) static void stem_duck(uint32_t j, float w, float a, float b, int all)
{
    float k = 1.0f - w;
    int c;
    for (c = 0; c < NE_ST_FXL; c++) {
        int past = c == NE_ST_303 ? acid.still : fm.direct >> (c < NE_ST_303 ? c : 3) & 1;
        if (all || !past)
            st[c][j] *= k;
    }
    st[NE_ST_FXL][j] = st[NE_ST_FXL][j] * k + a * w;
    st[NE_ST_FXR][j] = st[NE_ST_FXR][j] * k + b * w;
}
/* ...the glitches and LIVE's effects in the mix's order: glitch, Gate (a gain: on each where it is), Crush */
__attribute__((noinline)) static void stem_perf(uint32_t j)
{
    int all = gx_all | pf_all;
    if (gx_m > 0.0f)
        stem_duck(j, gx_m, gx_wet[0], gx_wet[1], all);
    if (pf_tg < 1.0f)
        stem_duck(j, 1.0f - pf_tg, 0.0f, 0.0f, all);
    if (pf_cm > 0.0f)
        stem_duck(j, pf_cm, pf_ca, pf_cb, all);
}
/* ...then the master filter's, faded in and out (6 ms) */
__attribute__((noinline)) static void stem_filter(uint32_t j, float a, float b)
{
    st_mf += (mf_on[0] | mf_on[1]) ? 1.0f / 256.0f : -1.0f / 256.0f;
    st_mf = st_mf > 1.0f ? 1.0f : st_mf < 0.0f ? 0.0f : st_mf;
    if (st_mf > 0.0f)
        stem_duck(j, st_mf, a, b, 1);
}

NFM_HOT static void acid_render(void *ctx, float *l, float *r, float *rev, float *dly, int n)
{
    uint32_t t0 = nfm_clock ? nfm_clock() : 0u;
    (void)ctx;
    if (st) stem_take(NE_ST_303, acid.still, l, r, n, -1.0f);
    if (acid.still && fm.dir_l)                  /* Drift at Bypass: the direct bus (this chunk's) */
        nacid_render(&acid, &fm, fm.dir_l, fm.dir_r, rev, dly, n);
    else
        nacid_render(&acid, &fm, l, r, rev, dly, n);
    if (st) stem_take(NE_ST_303, acid.still, l, r, n, 1.0f);
    if (nfm_clock) sp_acid += nfm_clock() - t0;
    /* Its own dry return; Audio Load attributes this work to FX. */
    for (int t=0;t<NE_TRACKS;++t) {
        int enabled=fm.slot[t].kind==NFM_KIND_KICK && !tpar[t][T_MUTE] && !tpar[t][T_RMUTE];
        rumble[t].amount=enabled ? pct(tpar[t][T_RLEVEL]) : 0.0f;
        if (!enabled) nr_stop(&rumble[t]);
        float *ol=l, *or_=r;
        if (fm.dir_l && (fm.direct>>t&1u)) { ol=fm.dir_l; or_=fm.dir_r; }
        if (st) stem_rumble(t,ol,or_,n,-1.0f);
        nr_render(&rumble[t],rumble_input[t],ol,or_,n,fm.master*pct(tpar[t][T_LEVEL]));
        if (st) stem_rumble(t,ol,or_,n,1.0f);
        nfm_zero(rumble_input[t],sizeof rumble_input[t]);
    }
    t0 = nfm_clock ? nfm_clock() : 0u;
    if (gen_t >= 0) st_gen = gen_t;
    if (st) stem_take(STEM_OF(st_gen), gen_out.dir, l, r, n, -1.0f);
    gen_render(l, r, rev, dly, n);
    if (st) stem_take(STEM_OF(st_gen), gen_out.dir, l, r, n, 1.0f);
    if (nfm_clock) sp_gen += nfm_clock() - t0;
    if (pf_ds > 0.0f || pf_rs > 0.0f) {          /* Echo, Wash: the whole mix thrown in */
        float d = 0.7f * pf_ds, v = 0.6f * pf_rs;
        int i;
        for (i = 0; i < n; i++) {
            float x = 0.5f * (l[i] + r[i] + (fm.dir_l && pf_all ? fm.dir_l[i] + fm.dir_r[i] : 0.0f));
            dly[i] += x * d;
            rev[i] += x * v;
        }
    }
}

/* a wind is a note: drawn onto the nearest note of the 303's key (its root and Tune; the steps' notes
 * from there, as Pitch has them) */
static void wind_key(int t)
{
    float tu = acid.tune, hz = nfm_pitch_hz(&fm, t);
    int k = 36 + seq.root + (int)(tu < 0.0f ? tu - 0.5f : tu + 0.5f), d;
    float semi = 12.0f * log2_(hz * (1.0f / 65.406f));  /* from C2 (MIDI 36) */
    int n = (int)(semi + 0.5f) + 36;
    d = (k - n) % 12;
    if (d > 6)
        d -= 12;
    if (d < -6)
        d += 12;
    nfm_retune(&fm, t, (float)(n + d - 36) - semi);
}

static void new_sound(int t, int kind)
{
    if ((unsigned)t >= NE_TRACKS)
        return;
    if (kind < 0)
        kind = tpar[t][T_KIND];
    tpar[t][T_KIND] = (int16_t)kind;
    tset(t, T_TUNE, 0);                          /* a new sound starts at its own pitch */
    nfm_randomize(&fm, t, kind);
    if (kind == NFM_KIND_WIND)
        wind_key(t);
    lvl_base[t] = nfm_get_param(&fm, t, NFM_LEVEL);
    apply_level(t);
    /* the macros are the track's, not the sound's */
    tset(t, T_DEV, tpar[t][T_DEV]);
    tset(t, T_STRESS, tpar[t][T_STRESS]);
    tset(t, T_SPIKE, tpar[t][T_SPIKE]);
    tset(t, T_BLEED, tpar[t][T_BLEED]);
    tset(t, T_FLUID, tpar[t][T_FLUID]);
    tset(t, T_ATTACK, tpar[t][T_ATTACK]);
}

void ne_init(void)
{
    int t, p;
    nfm_init(&fm, NE_SR, 0x6e303031u);
    nfx_init(&fx, NE_SR, 0x6e736521u);
    for (int t=0;t<NE_TRACKS;++t) nr_init(&rumble[t]);
    nfm_zero(rumble_input,sizeof rumble_input);
    ngen_init(&gen, gen_mem, NE_SR, gen_seed(0));
    gen_t = -1;
    gen_gain = gen_peak = 0.0f;
    gen_out.on = 0;
    for (t = 0; t < NE_TRACKS; t++) {
        lp_x[t] = 0.3f;
        fm.lp_k[t] = 0.0f;
    }
    fx.on_hit = rumble_hit;
    fm.tap = rumble_tap;
    nseq_init(&seq, &fm, 0x73657121u);
    nseq_set_fx(&seq, &fx);
    nacid_init(&acid, NE_SR, 0x61636964u);
    nfm_set_mod_lines(&fm, mod_lines[0]);
    acid.ms.line = mod_lines[NFM_VOICES];
    nfm_mod_reset(&acid.ms);
    seq.on_step = on_step;
    fm.priority_slot = 0;                        /* track 1: never a hit lost (nseq keeps it too) */
    nfx_set_source(&fx, acid_render, 0);
    for (p = 0; p < A_NPARAMS; p++)
        aset(p, AP[p].def);
    nacid_generate(&acid);
    glue_reset();
    gx_on = gx_pending = mx_on = 0;              /* no glitch or Mutate's quarter from before (tests) */
    gx_quiet = gx_w = 0;
    gx_hand = gx_all = 0;
    gx_nf = -1;
    nfm_zero(gx_buf, sizeof gx_buf);
    pf_held = pf_rel = pf_open = 0;              /* no effect from before (tests) */
    pf_ring = -1;
    pf_lp = pf_hp = pf_gd = pf_cm = pf_ds = pf_rs = pf_dk = pf_rk = 0.0f;
    for (p = 0; p < NE_PFX; p++)
        pf_from[p] = pf_to[p] = 0;
    for (p = 0; p < G_NPARAMS; p++)
        gset(p, GP[p].def);
    for (t = 0; t < NE_TRACKS; t++) {
        for (p = 0; p < T_NPARAMS; p++)
            tset(t, p, ne_tparam_def(t,p));
        new_sound(t, T_DEF[t][T_KIND]);
        nseq_generate(&seq, t);
    }
    ne_ext = 0;
    for (t = 0; t <= NE_TRACKS; ++t) mixer_peaks[t] = 0.0f;
    q_r = q_w = 0;
}

/* ------------------------------------------------------------ save, load --- */
static uint16_t u16(float x) { return (uint16_t)(x <= 0.0f ? 0 : x >= 1.0f ? 65535 : (int)(x * 65535.0f + 0.5f)); }

/* ---------------------------------------------- Fill and Notes, turned: the intensity, live --- */
/* The knob moves the hits there are, towards its % of the length, by chance. A pattern that does not
 * match the knob (made by hand, or the knob turned meanwhile; a knob turned on the panel first jumps to its
 * %, ne_density_fresh, so this is for the rest: PRESETS, MIDI) counts as if it did: from where it stands
 * the knob's way away from the pattern's own % moves it at once, in proportion (4 hits of 16 at 80:
 * turned up, 81..100 fill the other 12 step by step), its way towards that % does nothing until it gets
 * there (turned down, nothing goes before 25). Each track keeps that point (its anchor: the knob and the
 * hits) and an order of its steps for as long as the pattern is the one it left: the pattern's own
 * first, the hits it gains after them in the order they came, so a count is always the order's first so
 * many. Turned back, it is where it was: up then down the hits that came go again, last first; down then
 * up the ones that went come back. Drawn only when first reached (dn_up, dn_dn). Something new: a new
 * pattern. */
static int16_t dn_k[NE_TRACKS + 1];
static uint8_t dn_h[NE_TRACKS + 1], dn_up[NE_TRACKS + 1], dn_dn[NE_TRACKS + 1];
static uint8_t dn_ord[NE_TRACKS + 1][NE_STEPS];
static uint32_t dn_sig[NE_TRACKS + 1];
static volatile uint16_t dn_done[NE_TRACKS + 1];   /* turns taken (the UI's: none still on the way) */
static int dens_on(int t, int s)
{
    return t == NE_ACID ? !!(acid.step[s].flags & NACID_ON) : seq.track[t].step[s].on;
}
static uint32_t dens_sig(int t, int *len, int *hits)
{
    uint32_t h = 2166136261u;
    int s, n = 0, l = t == NE_ACID ? acid.length : seq.track[t].length;
    for (s = 0; s < l; s++) {
        int on = dens_on(t, s);
        n += on;
        h = (h ^ (uint32_t)(on ? s + 1 : 0)) * 16777619u;
    }
    *len = l;
    *hits = n;
    return (h ^ (uint32_t)l) * 16777619u;
}
/* the hits for knob v, the anchor at knob ak with ah hits (of len) */
static int dens_map(int len, int ak, int ah, int v)
{
    int abs_ = (len * v + 50) / 100;
    if (ah * 100 <= ak * len) {                      /* as sparse as the knob says, or sparser */
        if (v <= ak) return abs_ < ah ? abs_ : ah;
        return ah + ((len - ah) * (v - ak) * 2 + (100 - ak)) / (2 * (100 - ak));
    }
    if (v >= ak) return abs_ > ah ? abs_ : ah;      /* busier: the mirror */
    return (ah * v * 2 + ak) / (2 * ak);
}
/* the order's first n on, the rest off */
static void dens_apply(int t, int len, int n)
{
    int i;
    for (i = 0; i < len; i++) {
        int s = dn_ord[t][i];
        if (dens_on(t, s) == (i < n))
            continue;
        if (t == NE_ACID)
            acid.step[s].flags ^= NACID_ON;          /* (a rest keeps its pitch, accent, slide) */
        else
            nseq_turn(&seq, t, s, i < n);
    }
}
/* the order's step s to place i (swapped with the one there) */
static void dens_place(int t, int len, int s, int i)
{
    int j;
    for (j = 0; j < len; j++)
        if (dn_ord[t][j] == s) {
            dn_ord[t][j] = dn_ord[t][i];
            dn_ord[t][i] = (uint8_t)s;
            return;
        }
}
static void density(int t, int v)
{
    int len, hits, was, n, s, i, j;
    uint32_t sig;
    if ((unsigned)t > NE_TRACKS)
        return;
    was = t == NE_ACID ? apar[A_NOTES] : tpar[t][T_HITFILL];
    if (t == NE_ACID)
        aset(A_NOTES, v), v = apar[A_NOTES];
    else
        tset(t, T_HITFILL, v), v = tpar[t][T_HITFILL];
    sig = dens_sig(t, &len, &hits);
    if (sig != dn_sig[t]) {                          /* a pattern it has not moved: its anchor here */
        dn_k[t] = (int16_t)was;
        dn_h[t] = dn_up[t] = dn_dn[t] = (uint8_t)hits;
        for (s = i = 0, j = hits; s < len; s++)      /* (its hits first) */
            dn_ord[t][dens_on(t, s) ? i++ : j++] = (uint8_t)s;
    }
    n = dens_map(len, dn_k[t], dn_h[t], v);
    while (n > dn_up[t]) {                           /* further up than before: one more drawn */
        dens_apply(t, len, dn_up[t]);
        s = t == NE_ACID ? nacid_pick(&acid, 1) : nseq_pick(&seq, t, 1);
        if (s < 0)
            break;
        dens_place(t, len, s, dn_up[t]++);
    }
    while (n < dn_dn[t]) {                           /* further down: one more of its own drawn to go */
        dens_apply(t, len, dn_dn[t]);
        s = t == NE_ACID ? nacid_pick(&acid, 0) : nseq_pick(&seq, t, 0);
        if (s < 0)
            break;
        dens_place(t, len, s, --dn_dn[t]);
    }
    dens_apply(t, len, n);
    dn_sig[t] = dens_sig(t, &len, &hits);
    dn_done[t]++;
}
int ne_density_done(int t) { return (unsigned)t <= NE_TRACKS ? dn_done[t] : 0; }
int ne_density_fresh(int t)
{
    int len, hits;
    if ((unsigned)t > NE_TRACKS || dens_sig(t, &len, &hits) == dn_sig[t] || len < 1)
        return -1;
    return (hits * 100 + len / 2) / len;
}

void ne_snapshot(ne_state_t *s)
{
    int t, i;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    for (t = 0; t < NE_TRACKS; t++) {
        const nseq_track *tr = &seq.track[t];
        s->len[t] = tr->length;
        for (i = 0; i < NE_STEPS; i++) {
            const nseq_step *st = &tr->step[i];
            s->step[t][i] = st->on ? (uint16_t)((st->vel ? st->vel : 1) | (uint16_t)(st->note + 32) << 7) : 0u;
        }
        for (i = 0; i < NFM_PARAMS; i++)
            s->patch[t][i] = u16(i == NFM_LEVEL ? lvl_base[t] : fm.slot[t].p[i]);
        s->kind[t] = fm.slot[t].kind;
    }
    __asm__ volatile("" ::: "memory");
    hold = 0;
}

void ne_restore(const ne_state_t *s)
{
    int t, i;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    if (!seq.playing) {                  /* (playing, a change of bank: what sounds rings on, track 1 never cut) */
        rumble_stop();
        nfm_stop_all(&fm);
    }
    for (t = 0; t < NE_TRACKS; t++) {
        nseq_track *tr = &seq.track[t];
        tr->length = (uint8_t)(s->len[t] < 1 ? 1 : s->len[t] > NE_STEPS ? NE_STEPS : s->len[t]);
        if (tr->pos >= tr->length)
            tr->pos = 0;
        for (i = 0; i < NE_STEPS; i++) {
            uint16_t v = s->step[t][i];
            int note = (int)(v >> 7 & 63u) - 32;
            tr->step[i].on = v != 0;
            tr->step[i].vel = (uint8_t)(v & 127u ? v & 127u : 1u);
            tr->step[i].note = (int8_t)(v ? (note < -24 ? -24 : note > 24 ? 24 : note) : 0);
            tr->step[i].reserved = 0;
        }
        for (i = 0; i < NFM_PARAMS; i++) {
            float x = (float)s->patch[t][i] * (1.0f / 65535.0f);
            if (i == NFM_LEVEL)
                lvl_base[t] = x;
            else
                fm.slot[t].p[i] = x;
            fm.slot[t].walk[i] = 0.0f;
        }
        fm.slot[t].kind = (int8_t)((unsigned)s->kind[t] < NFM_KINDS ? s->kind[t] : NFM_KIND_PERC);
        if (fm.slot[t].kind != NFM_KIND_KICK)
            nr_stop(&rumble[t]);           /* (a rumble only under a kick) */
        tpar[t][T_KIND] = fm.slot[t].kind;
        apply_level(t);
    }
    __asm__ volatile("" ::: "memory");
    hold = 0;
}

const nseq *ne_seq(void) { return &seq; }
const nfm_engine *ne_fm(void) { return &fm; }
const nacid *ne_acid(void) { return &acid; }

void ne_acid_snapshot(ne_acid_t *s)
{
    int i;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    s->len = acid.length;
    s->rsv[0] = s->rsv[1] = s->rsv[2] = 0;
    for (i = 0; i < NE_ASTEPS; i++) {
        s->flags[i] = acid.step[i].flags;
        s->note[i] = acid.step[i].note;
    }
    __asm__ volatile("" ::: "memory");
    hold = 0;
}

void ne_acid_restore(const ne_acid_t *s)
{
    int i;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    nacid_stop(&acid);
    acid.length = (uint8_t)(s->len < 1 ? 1 : s->len > NE_ASTEPS ? NE_ASTEPS : s->len);   /* (its grid: A_GRID, after) */
    if (acid.pos >= acid.length)
        acid.pos = 0;
    for (i = 0; i < NE_ASTEPS; i++)
        nacid_set_step(&acid, i, s->flags[i], s->note[i]);
    __asm__ volatile("" ::: "memory");
    hold = 0;
}

/* ------------------------------------------------------------ MIDI clock --- */
/* 24 ticks a quarter, 6 a step. The tempo is the ticks' (smoothed); while they come (the last within
 * ~0.5 s) G_TEMPO waits. Started by the clock (Start: from the top; Continue: from the Song Position, or
 * where it stopped) the steps also keep in phase with the ticks: each tick says where the pattern should
 * be, a fifth of the difference is taken up (a step or more: there at once). Stop stops it. */
static uint32_t clk_last, clk_n, clk_seen, clk_tick, clk_spp;
static uint8_t clk_run;                          /* playing from the clock's Start / Continue: in phase */
static float clk_avg;
static void clock_lock(void)
{
    float len = NE_SR * 60.0f / (seq.bpm < 20.0f ? 20.0f : seq.bpm) / 4.0f;
    float want = (float)clk_tick * (1.0f / 6.0f), err = want - ((float)seq.steps - seq.to_next / len);
    if (err > 1.0f || err < -1.0f) {             /* lost (a late start, a hiccup): there at once */
        uint32_t s = (clk_tick + 5u) / 6u;
        seq.steps = s;
        seq.to_next = ((float)s - want) * len;
    } else {
        err *= 0.2f;
        seq.to_next -= (err > 0.1f ? 0.1f : err < -0.1f ? -0.1f : err) * len;
    }
}
static void clock_go(uint32_t at)                /* playing from step `at` (16ths, as Song Position) */
{
    nseq_start(&seq);
    seq.steps = at;
    if (at)
        nacid_reset(&acid);                      /* (step 0 resets it itself) */
    clk_tick = at * 6u;
    clk_run = 1;
}
static void clock_msg(int m, int arg, uint32_t now)
{
    if (m == NE_CLK_TICK) {
        if (clk_n && now - clk_last < 22050u) {
            float d = (float)(now - clk_last);
            clk_avg = clk_n < 3u ? d : clk_avg + (d - clk_avg) * 0.1f;
            if (clk_n >= 3u && clk_avg > 1.0f) {
                float bpm = NE_SR * 60.0f / (clk_avg * 24.0f);
                seq.bpm = bpm < 20.0f ? 20.0f : bpm > 300.0f ? 300.0f : bpm;
                ne_bpm_x10 = (uint16_t)(seq.bpm * 10.0f + 0.5f);
                ne_ext = 1;
            }
        }
        clk_n++;
        clk_last = now;
        clk_seen = now;
        if (clk_run && seq.playing) {
            clock_lock();
            clk_tick++;
        }
    } else if (m == NE_CLK_START) {
        clk_spp = 0;
        clock_go(0);
    } else if (m == NE_CLK_CONTINUE) {
        clock_go(clk_spp);
    } else if (m == NE_CLK_SPP) {
        clk_spp = (uint32_t)arg;
        if (clk_run && seq.playing)              /* (moved while playing: there) */
            clock_go(clk_spp);
    } else if (m == NE_CLK_STOP) {
        if (seq.playing)
            clk_spp = seq.steps;                 /* Continue: from here (on the ticks, it is theirs) */
        clk_run = 0;
        nseq_stop(&seq);
        rumble_stop();
    }
}

/* ------------------------------------------------------------ the render --- */
static void drain(void)
{
    while (q_r != q_w) {
        cmd_t c = q[q_r % QN];
        __asm__ volatile("" ::: "memory");
        q_r = q_r + 1u;
        switch (c.op) {
        case C_SET: gset(c.a, c.b); break;
        case C_TSET: tset_k(c.t, c.a, c.b, c.c); break;
        case C_PLAY:
            clk_run = 0;                         /* (the panel's PLAY: our own phase) */
            if (c.a && !seq.playing)
                nseq_start(&seq);
            else if (!c.a && seq.playing) {
                nseq_stop(&seq);
                rumble_stop();
            }
            break;
        case C_STEP: nseq_set_step(&seq, c.t, c.a, c.b, c.c, c.d); break;
        case C_GEN:
            if (c.t < 0) {
                int t;
                for (t = 0; t < NE_TRACKS; t++)
                    if (!seq.track[t].mute)
                        generate(t);
                if (!acid.mute)
                    nacid_generate(&acid);
            } else if (c.t < NE_TRACKS) {
                generate(c.t);
            } else if (c.t == NE_ACID) {
                nacid_generate(&acid);
            }
            break;
        case C_ASET: aset(c.a, c.b); break;
        case C_DENS: density(c.t, c.a); break;
        case C_ASTEP: nacid_set_step(&acid, c.a, c.b, c.c); break;
        case C_SOUND: new_sound(c.t, c.a); break;
        case C_HIT:
            if ((unsigned)c.t < NE_TRACKS)
                nfx_trigger(&fx, &fm, c.t, (float)c.a * (1.0f / 127.0f), (float)c.b);
            else if (c.t == NE_ACID)                /* the 303: its root, an accent from a hard press */
                nacid_hit(&acid, c.b, c.a >= 100);
            break;
        case C_PERF: perf_key(c.a, c.b); break;
        case C_NOTE:
            if (c.a == NSEQ_NOTE_TRACK0 + NE_ACID && c.b) {   /* E1: a new acid pattern */
                nacid_generate(&acid);
                if (!seq.playing)
                    nseq_start(&seq);
            } else {
                nseq_midi_note(&seq, c.a, c.b);
            }
            break;
        case C_CLOCK: clock_msg(c.a, c.b, seq.now); break;
        case C_VOICES: nfm_limit(&fm, c.a); break;
        case C_PANIC: clk_run = 0; nseq_stop(&seq); nfm_stop_all(&fm); nacid_stop(&acid); rumble_stop(); ngen_stop(&gen); gen_gain = 0.0f; break;
        case C_SPACE: nfx_space_shift(&fx); break;
        case C_CLEAR: {                /* CLEAR ALL (-1), CLEAR TRACK (the one): no hits, no notes */
            if (c.t < 0)
                rumble_stop();
            else if (c.t < NE_TRACKS) {
                nr_stop(&rumble[c.t]);
                if (c.t == gen_t)
                    ngen_release(&gen);
            }
            int t, s;
            for (t = 0; t < NE_TRACKS; t++)
                if (c.t < 0 || c.t == t)
                    for (s = 0; s < NE_STEPS; s++)
                        seq.track[t].step[s].on = 0;
            if (c.t < 0 || c.t == NE_ACID)
                for (s = 0; s < NACID_STEPS; s++)
                    acid.step[s].flags = 0;
            break;
        }
        case C_SYNC:
            nseq_sync(&seq, (uint32_t)(uint16_t)c.a | (uint32_t)(uint16_t)c.b << 16);
            break;
        case C_REGRID:
            if (c.t == NE_ACID) {
                nacid_regrid(&acid, c.a);
                apar[A_GRID] = (int16_t)(c.a != 0);
            } else if ((unsigned)c.t < NE_TRACKS) {
                nseq_regrid(&seq, c.t, c.a);
                tpar[c.t][T_GRID] = (int16_t)(c.a != 0);
            }
            break;
        }
    }
}

#define BLK 64
NFM_HOT void ne_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    static float l[BLK], r[BLK], dl[BLK], dr[BLK];   /* the main bus, the direct one (Drift at Bypass) */
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 8388607.0f;
    float pk = 0.0f;
    uint32_t j;
    int t, v;
    uint32_t t_all = nfm_clock ? nfm_clock() : 0u, t_seq, n0 = n;
    st = ne_stem_buf;
    if (hold) {
        for (j = 0; j < 2u * n; j++)
            out[j] = 0;
        if (st && n <= BLK) {
            stem_block((int)n);
            ne_stem_out(n);
        }
        return;
    }
    drain();
    gen_follow();
    lp_follow();
    if (!seq.playing && acid.last >= 0)            /* stopped (by a command, MIDI or its clock) */
        nacid_stop(&acid);
    if (!seq.playing) {
        gx_on = gx_pending = 0;
        if (mx_on)
            mutate_step(NE_BAR - 1u);            /* (a step before a first beat outside bars 4 and 8) */
    }
    if (ne_ext && seq.now - clk_seen > 22050u) {   /* the clock stopped coming: our own tempo again */
        ne_ext = 0;
        clk_n = 0;
        seq.bpm = (float)gpar[G_TEMPO];
        ne_bpm_x10 = (uint16_t)(gpar[G_TEMPO] * 10);
    }
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        float ein = 0.0f, eout = 0.0f, elo = 0.0f, ehi = 0.0f, eh = 0.0f, imk2 = 1.0f / (gl_mk * gl_mk);
        int dir = fm.direct || acid.still;
        gx_clock = seq.now;
        perf_follow(seq.now, k);
        fm.dir_l = dir ? dl : 0;
        fm.dir_r = dir ? dr : 0;
        stem_block((int)k);
        t_seq = nfm_clock ? nfm_clock() : 0u;
        nseq_render(&seq, l, r, (int)k);
        if (nfm_clock) sp_seq += nfm_clock() - t_seq;
        fm.dir_l = fm.dir_r = 0;
        for (j = 0; j < k; j++) {
            float a = l[j], b = r[j], g, m, ea = dir ? dl[j] : 0.0f, eb = dir ? dr[j] : 0.0f;
            if (gx_all | pf_all) {               /* (a key's: on everything; Chaos's: past the direct bus) */
                a += ea;
                b += eb;
                ea = eb = 0.0f;
            }
            glitch(&a, &b);                      /* the glitches on the main bus, then the direct one */
            perf_bus(&a, &b, gx_clock - 1u);
            if (st)
                stem_perf(j);
            a += ea;
            b += eb;
            pf_in[0] = a;
            pf_in[1] = b;
            if (mf_on[0] | mf_on[1]) {           /* the master filter on both */
                if (mf_on[0]) {
                    a = svf(a, 0, mf_s[0][0], 0);
                    b = svf(b, 0, mf_s[0][1], 0);
                }
                if (mf_on[1]) {
                    a = svf(a, 1, mf_s[1][0], 1);
                    b = svf(b, 1, mf_s[1][1], 1);
                }
                a = a < -1.0f ? -1.0f : a > 1.0f ? 1.0f : a;
                b = b < -1.0f ? -1.0f : b > 1.0f ? 1.0f : b;
            }
            if (st)
                stem_filter(j, a, b);
            if (gl_on) {
                ein += a * a + b * b;
                g = glue_gain(a, b);
                a *= g;
                b *= g;
                if (gl_sat[0].amount > 0.0f) {
                    a = nfm_sat_tick(&gl_sat[0], a);
                    b = nfm_sat_tick(&gl_sat[1], b);
                    if ((j & 7u) == 0u) {
                        nfm_sat_control(&gl_sat[0]);
                        nfm_sat_control(&gl_sat[1]);
                    }
                }
                if (gq_on) {
                    for (v = 0; v < 5; v++)
                        gq_g[v] += gq_dg[v];
                    a = glue_eq(a, gq_lp[0], &elo, &ehi, &eh);
                    b = glue_eq(b, gq_lp[1], &elo, &ehi, &eh);
                }
                m = 0.5f * (a - b);              /* the sides: their lows out, the rest by Width */
                gw_lp[0] += GW_LOW * (m - gw_lp[0]);   /* (12 dB an octave: two one-pole high-passes) */
                m -= gw_lp[0];
                gw_lp[1] += GW_LOW * (m - gw_lp[1]);
                m = (m - gw_lp[1]) * gw_side;
                a = 0.5f * (a + b);
                b = a - m;
                a += m;
                gl_mk += (gl_mk_to - gl_mk) * 0.002f;
                a *= gl_mk;
                b *= gl_mk;
                if (gc_wet > 0.0f) {
                    a = inflate(a);
                    b = inflate(b);
                }
                eout += (a * a + b * b) * imk2;
            }
            g = lim_gain(a, b);
            if (g < 0.891f)
                ne_limited++;
            a *= g;
            b *= g;
            m = absf(a) > absf(b) ? absf(a) : absf(b);
            if (m > pk)
                pk = m;
            out[2u * j] = (int32_t)(a * gain);
            out[2u * j + 1u] = (int32_t)(b * gain);
        }
        if (gl_on) {
            glue_match(ein, eout);
            if (gq_on)
                glue_eq_block(elo, ehi, eh, elo + ehi, k);
        }
        if (st)
            ne_stem_out(k);
        out += 2u * k;
        n -= k;
    }
    ne_out_level = pk * (float)gain_q12 * (1.0f / 4096.0f);
    for (t = 0; t < NE_TRACKS; t++) {
        float lv = 0.0f;
        for (v = 0; v < NFM_VOICES; v++)
            if (fm.voice[v].slot == t && fm.voice[v].peak > lv)
                lv = fm.voice[v].peak;
        if (t == gen_t)
            lv = gen_peak;
        ne_track_level[t] = lv;
        if (lv > mixer_peaks[t]) mixer_peaks[t] = lv;
    }
    ne_acid_level = acid.peak * 1.5f;
    if (ne_acid_level > mixer_peaks[NE_ACID]) mixer_peaks[NE_ACID] = ne_acid_level;
    if (nfm_clock) {
        sp_all += nfm_clock() - t_all;
        sp_frames += n0;
    }
}

int ne_render_available(void) { return !hold; }

void ne_set_clock(uint32_t (*ticks)(void)) { nfm_clock = ticks; }

uint32_t ne_take_split(uint32_t ticks[NE_SPLITS])
{
    uint32_t f, v = nfm_voice_ticks;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    ticks[NE_SPLIT_DRUMS] = v;
    ticks[NE_SPLIT_ACID] = sp_acid;
    ticks[NE_SPLIT_FX] = sp_seq - v - sp_acid - sp_gen;   /* the sequencer, the hits, the reverb and delay */
    ticks[NE_SPLIT_GEN] = sp_gen;
    ticks[NE_SPLIT_MASTER] = sp_all - sp_seq;    /* glitches, master filter, Glue, limiter */
    f = sp_frames;
    nfm_voice_ticks = sp_acid = sp_gen = sp_seq = sp_all = sp_frames = 0u;
    __asm__ volatile("" ::: "memory");
    hold = 0;
    return f;
}

void ne_take_peaks(float out[NE_TRACKS + 1])
{
    int t;
    hold = 1;
    __asm__ volatile("" ::: "memory");
    for (t = 0; t <= NE_TRACKS; ++t) { out[t] = mixer_peaks[t]; mixer_peaks[t] = 0.0f; }
    __asm__ volatile("" ::: "memory");
    hold = 0;
}
