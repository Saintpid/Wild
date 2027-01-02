/* SPDX-License-Identifier: GPL-3.0-only */
/* n001se app: the project (everything that is saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. (FiMba-1's app.h, from FoMni's.) */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../dsp/n001se.h"

#ifndef OM_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define OM_VERSION "Wild 0.5.2"
#endif
#define PROJ_MAGIC 0x53313031u           /* "101S": never a FiMba-1 or FoMni project */
/* The format: a newer version reads an older project and gives what it lacks its defaults. Add a value
 * at the end of G_* / T_*, bump the format and say here how many the older one had. */
#define PROJ_FORMAT 26u                    /* 2: master filter, PRESETS knob, Tune, the preset number;
                                            3: the acid line (appended);
                                            4: effects per track (T_ and A_ REVERB..DRIVE);
                                            5: USB audio on / off (G_USBAUDIO);
                                            6: a modulation effect per track (T_ and A_ MOD..MODCHANCE);
                                            7: Mutate (G_MUTATE);
                                            8: what SEL does (G_SELMODE);
                                            9: the acid line's Chaos (A_CHAOS);
                                            10: Space (G_SPACE);
                                            11: the Glue's mastering (G_GMIX..G_GWIDTH);
                                            12: a new 303 sound's waves (G_ACIDWAVES);
                                            13: the acid line's Deviance (A_DEV);
                                            14: triplets per track (T_GRID, A_GRID);
                                            15: Drift in / past, per track (T_DRIFT, A_DRIFT);
                                            16: Dynamics per drum track (T_DYN);
                                            17: drum hit counts become percentages (same layout);
                                            18: Rumble return and assignable SELECT/ALGORITHM;
                                            19: nine kick-layer parameters per drum track;
                                            20: Sync and Switch for the banks (G_SYNC, G_SWITCH, from
                                                the reserved bytes); Rnd len a % (1..8 bars were: 100);
                                            21: a Gen track's seven (T_GCOMPLEX..T_GSEED) and a low-pass per track (T_LPF);
                                            22: a Gen track's Chords (T_GCHORDS);
                                            23: the effect keys' release (G_PFXREL, from the reserved bytes);
                                            24: Attack per drum track (T_ATTACK, from the reserved bytes)
                                            25: per-track Overlap mask (G_OVERLAP, from the reserved bytes);
                                            26: the clock's source (G_CLOCK, from the reserved bytes) */
#define PROJ_G_OF(f) ((f) == 1u ? 12 : (f) <= 4u ? 17 : (f) <= 6u ? 18 : (f) <= 7u ? 19 : (f) <= 9u ? 20 : (f) <= 10u ? 21 : (f) <= 11u ? 25 : (f) <= 17u ? 26 : (f) <= 19u ? 32 : (f) <= 22u ? 34 : (f) <= 24u ? 35 : (f) <= 25u ? 36 : G_NPARAMS)   /* the values each format holds */
#define PROJ_T_OF(f) ((f) == 1u ? 14 : (f) <= 3u ? 15 : (f) <= 5u ? 19 : (f) <= 13u ? 23 : (f) <= 14u ? 24 : (f) <= 15u ? 25 : (f) <= 18u ? 26 : (f) <= 20u ? 35 : (f) <= 21u ? 43 : (f) <= 23u ? 44 : T_NPARAMS)
#define PROJ_A_OF(f) ((f) <= 2u ? 0 : (f) == 3u ? 16 : (f) <= 5u ? 20 : (f) <= 8u ? 24 : (f) <= 12u ? 25 : (f) <= 13u ? 26 : (f) <= 14u ? 27 : A_NPARAMS)

typedef struct {
    uint32_t magic, format;
    int16_t g[G_NPARAMS];                /* n001se.h G_* */
    int16_t t[NE_TRACKS][T_NPARAMS];     /* n001se.h T_*, per track */
    ne_state_t st;                       /* the patterns and the sounds, as saved */
    uint8_t preset;                      /* the preset slot it came from / went to last (0..63) */
    uint8_t bank;                        /* the bank it is (0..PROJ_BANKS - 1; older: 0) */
    /* (no reserved bytes left: format 26 took the last two, still 1920 per bank) */
    ne_acid_t acid;                      /* the acid line's pattern, as saved */
    int16_t a[A_NPARAMS];                /* n001se.h A_* */
} project_t;

extern project_t proj;
/* The banks: whole projects (patterns, sounds, settings) to switch between, SEL + a white key. The one
 * playing is proj (proj.bank); its own place here is stale meanwhile, and the UI uses it as scratch. Two to
 * a flash sector, saved like the project: once stopped and quiet. */
#define PROJ_BANKS 8
_Static_assert(PROJ_BANKS <= 2 * (PLAT_BANK_SECTORS - 1), "two banks a sector (the last: the automation)");
_Static_assert(2 * sizeof(project_t) <= PLAT_STORE_MAX, "two banks must fit a sector");
extern project_t proj_bank[PROJ_BANKS];
extern uint8_t proj_bank_dirty;          /* the sectors to save (bits) */
int proj_bank_has(int n);                /* 1: bank n holds a project (the one playing always) */
void project_bank_keep(int n);           /* the state now into bank n's place, saved when quiet */
int project_banks_save(void);            /* the changed sectors (and the automation): 0 = all saved */
/* AUTOMATION (REC): a knob's moves, AUTO_PTS values over its lane's bars (1, 2, 4 or 8), looped in step with
 * the phrase, for one bank. k: the UI's knob (0x80 a track's T_*, 0x40 the acid line's A_*, else G_*), track
 * for a T_*; v: the value - lo (255: none yet). A pool shared by all the banks, saved in the last bank sector. */
#define AUTO_LANES 28
#define AUTO_PTS 128
typedef struct {
    uint8_t k, track, bank, bars;        /* bars 0: free */
    uint8_t v[AUTO_PTS];
} auto_lane_t;
_Static_assert(AUTO_LANES * sizeof(auto_lane_t) <= PLAT_STORE_MAX, "the automation must fit its sector");
extern auto_lane_t proj_auto[AUTO_LANES];
extern uint8_t proj_auto_dirty;

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
int project_preset_save(int n);          /* the song now, all banks, into slot n: 0 = saved, -2 a part, -3 no room, -4 legacy banks */
int project_preset_load(int n);          /* preset slot n becomes the project and plays: 0 loaded, -4 legacy banks */
int project_slot_free(int n);            /* 1: slot n holds neither a song nor a part of one */
int project_song_delete(int n);          /* song n and its parts gone: 0 deleted, -1 none there */
int project_song_copy(int from, int to); /* song from, whole, into the free slot to: 0, -1 can't, -3 no room */
int project_songs_erase(void);           /* every saved song gone (the banks playing stay): 0 erased */
void project_apply(void);                /* every value to the engine (boot, load) */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);
