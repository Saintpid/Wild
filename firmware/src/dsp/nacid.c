/* nacid: the acid line, see nacid.h. */
#include "nacid.h"

NFM_CODE NFM_HOT static inline uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
NFM_CODE NFM_HOT static inline float rndf(uint32_t *s) { return (float)(rnd(s) >> 8) * (1.0f / 16777216.0f); }

NFM_CODE NFM_HOT static float exp2f_(float x)
{
    if (x < -126.0f) return 0.0f;
    if (x > 126.0f) x = 126.0f;
    int i = (int)(x + 0.5f);                       /* to the nearest: the series is good for |f| <= 0.5 */
    if ((float)i > x + 0.5f) --i;
    float f = x - (float)i;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    union { float f; uint32_t u; } v;
    v.u = (uint32_t)(i + 127) << 23;
    return v.f * p;
}
NFM_CODE NFM_HOT static float tan_pi(float x)              /* tan(pi x), up to x 0.3 */
{
    if (x > 0.3f) x = 0.3f;
    float t = x * 3.14159265f, t2 = t * t;
    return t * (1.0f + t2 * (0.33333333f + t2 * (0.13333333f + t2 * (0.05396825f + t2 * 0.02186949f))));
}
/* sin x for the small angles of the low filters (x < 0.2) */
NFM_CODE static float sin_s(float x)
{
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.0083333333f - x2 * 0.00019841270f)));
}
NFM_CODE NFM_HOT static inline float soft(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
/* the step a band-limited saw or square takes at a wrap */
NFM_CODE NFM_HOT static inline float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/* the oscillator's step at 2x, worked out when the pitch or its drift moves (not a divide a sample) */
NFM_CODE NFM_HOT static inline void pitch_step(nacid *a) { a->dh = 0.5f * a->freq * a->wmul / a->sr; }

#define DIODE_V 1.2f                        /* the diodes' knee: soft (0.6 is hard) */
#define KNEE_FC 5000.0f                     /* and the cutoff it widens from */

NFM_CODE NFM_HOT static inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
NFM_CODE NFM_HOT static inline float clamp1(float x) { return x < 0.0f ? 0.0f : x > 0.97f ? 0.97f : x; }

/* minor, phrygian, dorian, minor pentatonic, blues, harmonic minor: what acid lines are made of; and
 * major, for the brighter ones */
NFM_DATA static const int8_t scales[NACID_SCALES][8] = {
    { 7, 0, 2, 3, 5, 7, 8, 10 }, { 7, 0, 1, 3, 5, 7, 8, 10 }, { 7, 0, 2, 3, 5, 7, 9, 10 },
    { 5, 0, 3, 5, 7, 10 },       { 6, 0, 3, 5, 6, 7, 10 },    { 7, 0, 2, 3, 5, 7, 8, 11 },
    { 7, 0, 2, 4, 5, 7, 9, 11 },
};

NFM_CODE void nacid_init(nacid *a, float sr, uint32_t seed)
{
    NFM_DATA static const float def[NACID_PARAMS] = {
        [NACID_P_DENSITY] = 0.6f, [NACID_P_SLIDES] = 0.2f, [NACID_P_ACCENTS] = 0.25f,
        [NACID_P_OCTAVES] = 0.3f, [NACID_P_EVOLVE] = 0.15f, [NACID_P_CUTOFF] = 0.3f,
        [NACID_P_RESO] = 0.7f, [NACID_P_ENVMOD] = 0.6f, [NACID_P_DECAY] = 0.4f,
        [NACID_P_ACCENT] = 0.6f, [NACID_P_LEVEL] = 0.7f, [NACID_P_CHAOS] = 0.25f,
    };
    nfm_zero(a, sizeof *a);
    a->sr = sr;
    a->rng = seed ? seed : 0x2c1b3c6du;
    for (int i = 0; i < NACID_PARAMS; ++i) a->p[i] = def[i];
    a->length = NACID_BAR;
    a->bar = NACID_BAR;
    a->last = -1;
    a->glide = 1.0f - exp2f_(-1.4427f / (0.012f * sr));   /* the slide: Open303's, 60 ms (an RC of 12) */
    a->freq = 65.406f;
    a->ga = 0.1f;
    a->knee = DIODE_V;
    a->knee_i = 1.0f / DIODE_V;
    a->dk_env = a->dk_acc = 0.999f;
    a->rc1 = 1.0f - exp2f_(-8.0f * 1.4427f / (0.003f * sr)); /* the envelope to the cutoff: an RC of 3 ms */
    a->rc2 = 1.0f - exp2f_(-8.0f * 1.4427f / (0.015f * sr)); /* and to the accent's sweep: 15 ms */
    /* Open303's filters round the ladder (as measured on a 303): a high-pass at 44.5 Hz before it (at
     * 2x); after it an all-pass at 14 Hz, a high-pass at 24 Hz, a notch 4.7 octaves wide at 7.5 Hz; the
     * VCA through a low-pass at 200 Hz (12 dB), so a step in it does not click */
    float x = exp2f_(-1.4427f * 6.2831853f * 44.486f / (2.0f * sr)), w, sn, cs, al, sc;
    a->hp_b0 = 0.5f * (1.0f + x);
    a->hp_a1 = x;
    x = exp2f_(-1.4427f * 6.2831853f * 24.167f / sr);
    a->hp2_b0 = 0.5f * (1.0f + x);
    a->hp2_a1 = x;
    x = tan_pi(14.008f / sr);
    a->ap_b0 = (x - 1.0f) / (x + 1.0f);
    w = 6.2831853f * 7.5164f / sr;
    sn = sin_s(w);
    x = sin_s(0.5f * w);
    cs = 1.0f - 2.0f * x * x;
    x = 0.5f * 0.69314718f * 4.7f * w / sn;
    al = sn * 0.5f * (exp2f_(x * 1.4427f) - exp2f_(-x * 1.4427f));
    sc = 1.0f / (1.0f + al);
    a->nt_a1 = 2.0f * cs * sc;
    a->nt_a2 = (al - 1.0f) * sc;
    a->nt_b0 = sc;
    a->nt_b1 = -2.0f * cs * sc;
    w = 6.2831853f * 200.0f / sr;
    sn = sin_s(w);
    x = sin_s(0.5f * w);
    cs = 1.0f - 2.0f * x * x;
    al = sn * 0.70710678f;
    sc = 1.0f / (1.0f + al);
    a->dc_a1 = 2.0f * cs * sc;
    a->dc_a2 = (al - 1.0f) * sc;
    a->dc_b1 = (1.0f - cs) * sc;
    a->dc_b0 = 0.5f * a->dc_b1;
    a->drng = a->rng ^ 0x9e3779b9u;
    a->db_ph = 1.0f;
    a->d_energy = 1.0f;
    a->dsm = 1.0f - exp2f_(-32.0f * 1.4427f / (0.02f * sr)); /* Deviance's offsets glide: 20 ms */
    a->wander = 1.0f;                              /* (Wild's: a slow drift, as an analogue voice) */
    a->wmul = 1.0f;
    pitch_step(a);
    a->wrng = a->rng ^ 0x51ed270bu;
    nacid_generate(a);
}

/* ------------------------------------------------------------------------------- the generator ---
 * Every chance below is a rule's at Chaos 0 and moves to an even one as Chaos goes to 1. */

/* where in the bar a note is likely: the one, the offbeat eighths, the beats, then the sixteenths */
NFM_CODE static float pos_w(const nacid *a, int s)
{
    int b = a->bar / 4, p = s % a->bar;
    float w = p == 0 ? 1.4f : p % b == 2 ? 1.2f : p % b == 0 ? 1.05f : 0.8f;
    return lerp(w, 1.0f, a->p[NACID_P_CHAOS]);
}

/* a step's note or rest: the density weighed by the place, fewer after three notes in a row */
NFM_CODE static int roll_on(nacid *a, int s)
{
    float p = a->p[NACID_P_DENSITY] * pos_w(a, s), c = a->p[NACID_P_CHAOS];
    if (a->p[NACID_P_DENSITY] <= 0.0f) return 0;
    if (a->p[NACID_P_DENSITY] >= 1.0f) return 1;
    /* Even the downbeat follows the requested density; pos_w still favours it. */
    if (s >= 3 && (a->step[s - 1].flags & a->step[s - 2].flags & a->step[s - 3].flags & NACID_ON))
        p *= lerp(0.6f, 1.0f, c);                             /* a rest makes the groove */
    return rndf(&a->rng) < clamp1(p);
}

/* the note before step s (in the bar or the one before), -1 none */
NFM_CODE static int note_before(const nacid *a, int s)
{
    for (int i = s - 1; i >= 0 && i > s - a->bar; --i)
        if (a->step[i].flags & NACID_ON) return a->step[i].note;
    return -100;
}

/* a pitch 0..11: the root and the fifth most, then the third and the seventh, a note outside the scale
 * now and then; near the note before mostly (a repeat likeliest), a leap now and then; the root
 * likelier on the beat */
NFM_CODE static int pick_pitch(nacid *a, int s)
{
    const int8_t *sc = scales[a->scale < NACID_SCALES ? a->scale : 0];
    float c = a->p[NACID_P_CHAOS], w[12], sum = 0.0f;
    int prev = note_before(a, s), in[12] = { 0 };
    for (int i = 0; i < sc[0]; ++i) in[sc[1 + i]] = 1;
    if (prev > -100) prev = ((prev % 12) + 12) % 12;
    for (int n = 0; n < 12; ++n) {
        float d = n == 0 ? 4.0f : n == 7 ? 2.5f : (n == 3 || n == 4) ? 1.6f : (n == 10 || n == 11) ? 1.4f : 1.0f;
        if (!in[n]) d = 0.12f;
        if (n == 0 && s % (a->bar / 4) == 0) d *= s % a->bar == 0 ? 2.0f : 1.4f;
        if (prev > -100) {
            int iv = n > prev ? n - prev : prev - n;
            d *= iv == 0 ? 1.3f : iv <= 2 ? 1.0f : iv <= 4 ? 0.7f : (iv == 5 || iv == 7) ? 0.55f : 0.3f;
        }
        w[n] = lerp(d, 1.0f, c);
        sum += w[n];
    }
    float r = rndf(&a->rng) * sum;
    for (int n = 0; n < 12; ++n)
        if ((r -= w[n]) < 0.0f) return n;
    return 0;
}

/* the octave on a pitch, the 303 way: notes side by side pushed apart, one up, the next down. Next to
 * a note in the low register (right before it) one up is likely; next to one up, back down (now and
 * then below the root); apart from that, up likelier off the beat (the root low on the one). With
 * Chaos two up too, and the neighbour counts less. */
NFM_CODE static int8_t octave(nacid *a, int s, int pitch)
{
    int p = s % a->bar, n = pitch, b = a->bar / 4;
    float c = a->p[NACID_P_CHAOS], o = a->p[NACID_P_OCTAVES], r = rndf(&a->rng);
    float w = p == 0 ? 0.3f : p % b == 0 ? 0.7f : p % b == 2 ? 1.35f : 1.25f;
    float up = o * 1.0f * lerp(w, 1.0f, c), down = o * 0.3f;
    if (s > 0 && (a->step[s - 1].flags & NACID_ON)) {
        if (a->step[s - 1].note >= 12) {                       /* after one up: down again */
            up *= lerp(0.15f, 1.0f, c);
            down = o * lerp(0.6f, 0.35f, c);
        } else if (a->step[s - 1].note < 0) {                  /* after one below: up */
            up = lerp(0.3f + o, up, c);
            down *= lerp(0.2f, 1.0f, c);
        } else {                                               /* after one low: push this up */
            up *= lerp(1.7f, 1.0f, c);
        }
    }
    up = clamp1(up * (1.0f + c));
    down = clamp1(down);
    if (r < up)
        n += rndf(&a->rng) < 0.35f * c * c ? 24 : 12;
    else if (r < up + down)
        n -= 12;
    return (int8_t)(n > 24 ? n - 12 : n);
}

/* an accent where it pushes the rhythm: off the beat, after a rest; less on one in a row */
NFM_CODE static int roll_accent(nacid *a, int s)
{
    int b = a->bar / 4, p = s % a->bar;
    float w = p % b == 2 ? 1.5f : p % b == 0 ? 0.8f : 0.9f;
    if (s > 0 && !(a->step[s - 1].flags & NACID_ON)) w *= 1.3f;
    if (s > 0 && (a->step[s - 1].flags & NACID_ACCENT)) w *= 0.6f;
    if (a->p[NACID_P_ACCENTS] >= 1.0f) return 1;
    return rndf(&a->rng) < clamp1(a->p[NACID_P_ACCENTS] * lerp(w, 1.0f, a->p[NACID_P_CHAOS]));
}

/* A latent slide follows the interval even when either gate is currently off. */
NFM_CODE static int roll_slide(nacid *a, int s)
{
    const nacid_note *nx = &a->step[(s + 1) % (a->bar * NACID_MAX_BARS)];
    float w;
    /* Both steps already have a pitch, even if their gates are off. Use
     * the same interval rules for latent and currently sounding notes. */
    {
        int iv = nx->note - a->step[s].note;
        if (iv < 0) iv = -iv;
        w = iv == 0 ? 0.5f : iv <= 2 ? 1.0f : iv >= 12 ? 1.8f : 1.25f;
    }
    if (a->p[NACID_P_SLIDES] >= 1.0f) return 1;
    return rndf(&a->rng) < clamp1(a->p[NACID_P_SLIDES] * lerp(w, 1.0f, a->p[NACID_P_CHAOS]));
}

/* step s drawn anew: its note or rest, then its pitch, octave, accent; the slides of it and the one
 * before decided again (they depend on it) */
NFM_CODE static void draw_rhythm(nacid *a, int s)
{
    a->step[s].flags = roll_on(a, s) ? NACID_ON : 0;
    a->step[s].note = 0;
}
NFM_CODE static void draw_note(nacid *a, int s)
{
    /* A rest is a muted musical step, not an uninitialised C. Preserve its gate
     * while giving it a scale-aware pitch and an independent accent. */
    uint8_t gate = a->step[s].flags & NACID_ON;
    a->step[s].note = octave(a, s, pick_pitch(a, s));
    a->step[s].flags = gate | (roll_accent(a, s) ? NACID_ACCENT : 0);
}
NFM_CODE static void draw_slide(nacid *a, int s)
{
    nacid_note *st = &a->step[s];
    st->flags &= (uint8_t)~NACID_SLIDE;
    /* Precompute a slide even for a rest, ready for live gate activation. */
    if (roll_slide(a, s)) st->flags |= NACID_SLIDE;
}

NFM_CODE int nacid_notes(const nacid *a)
{
    int n = 0;
    for (int s = 0; s < a->length; ++s) n += !!(a->step[s].flags & NACID_ON);
    return n;
}

/* The motif supplies candidates; Notes sets the exact rounded count in the
 * playing length. Weighted corrections keep musical positions at low Chaos. */
NFM_CODE void nacid_fit(nacid *a, int target)
{
    int count = nacid_notes(a), len = a->length;
    if (target < 0) target = 0;
    if (target > len) target = len;
    while (count != target) {
        int add = count < target, chosen = -1;
        float sum = 0.0f;
        for (int s = 0; s < len; ++s) {
            if (!!(a->step[s].flags & NACID_ON) == add) continue;
            float w = pos_w(a, s);
            sum += add ? w : 1.0f / w;
        }
        float r = rndf(&a->rng) * sum;
        for (int s = 0; s < len; ++s) {
            if (!!(a->step[s].flags & NACID_ON) == add) continue;
            float w = pos_w(a, s);
            chosen = s; /* also handles floating-point rounding at the end */
            if ((r -= add ? w : 1.0f / w) < 0.0f) break;
        }
        if (chosen < 0) break;
        nacid_note old = a->step[chosen];
        a->step[chosen].flags ^= NACID_ON;
        count += add ? 1 : -1;
        /* Correct matching motif copies together where the remaining count
         * allows it, rather than independently damaging each repeated bar. */
        for (int s = chosen % a->bar; s < len && count != target; s += a->bar)
            if (s != chosen && a->step[s].flags == old.flags && a->step[s].note == old.note) {
                a->step[s].flags ^= NACID_ON;
                count += add ? 1 : -1;
            }
    }
}

/* The rhythm first, as a motif: a bar, or half a bar twice (its second half a little different); the
 * notes on it, then the slides (they look at the next note). The bars after it the same, with some
 * steps drawn anew, the last quarter of bars 2 and 4 most (a turn into the next). Chaos: more steps
 * anew, until no motif is left. */
NFM_CODE void nacid_generate(nacid *a)
{
    NFM_DATA static const float var[NACID_MAX_BARS] = { 0.12f, 0.12f, 0.04f, 0.15f };
    NFM_DATA static const float turn[NACID_MAX_BARS] = { 0.0f, 0.3f, 0.0f, 0.45f };
    float c = a->p[NACID_P_CHAOS];
    int half = rndf(&a->rng) < lerp(0.4f, 0.0f, c), s, bar = a->bar, steps = bar * NACID_MAX_BARS;
    uint8_t anew[NACID_STEPS] = { 0 };
    for (s = 0; s < NACID_STEPS; ++s) a->step[s].flags = 0;   /* (triplets: none past their 48) */
    for (s = 0; s < bar; ++s) draw_rhythm(a, s);
    for (s = 0; s < bar; ++s) draw_note(a, s);
    for (s = bar / 2; s < bar && half; ++s) {
        a->step[s] = a->step[s - bar / 2];
        if (rndf(&a->rng) < lerp(var[0], 1.0f, c * c)) {
            anew[s] = 1;
            draw_rhythm(a, s);
        }
    }
    for (s = bar / 2; s < bar; ++s)
        if (anew[s]) draw_note(a, s);
    a->step[bar] = a->step[0];                                /* (the last step's slide looks there) */
    for (s = 0; s < bar; ++s) draw_slide(a, s);
    for (s = bar; s < steps; ++s) {
        int b = s / bar;
        a->step[s] = a->step[s % bar];
        float v = (s % bar >= bar - bar / 4 ? turn[b] : 0.0f) + var[b];
        if (rndf(&a->rng) < lerp(v, 1.0f, c * c) + c * 0.3f) {
            anew[s] = 1;
            draw_rhythm(a, s);
        }
    }
    for (s = bar; s < steps; ++s)
        if (anew[s]) draw_note(a, s);
    for (s = bar; s < steps; ++s)
        if (anew[s]) {
            draw_slide(a, s - 1);
            draw_slide(a, s);
        }
    nacid_fit(a, (int)(a->p[NACID_P_DENSITY] * (float)a->length + 0.5f));
}

/* one step changes: a new note mostly, else a note comes or goes, an accent or a slide flips; by the
 * same rules (and Chaos) as a new pattern */
NFM_CODE static void evolve(nacid *a)
{
    int s = (int)(rnd(&a->rng) % a->length);
    nacid_note *st = &a->step[s];
    float r = rndf(&a->rng);
    if (r < 0.4f) {
        uint8_t f = st->flags;
        draw_note(a, s);
        st->flags = f; /* new pitch only; keep gate, accent and slide */
    } else if (r < 0.65f) {
        /* Gate changes, including live-style activation, never erase latent data. */
        st->flags ^= NACID_ON;
    } else if (r < 0.85f) {
        st->flags ^= NACID_ACCENT;
    } else {
        st->flags ^= NACID_SLIDE;
    }
}

NFM_CODE void nacid_set_length(nacid *a, int n)
{
    int max = a->bar * NACID_MAX_BARS;
    a->length = (uint8_t)(n < 1 ? 1 : n > max ? max : n);
    if (a->pos >= a->length) a->pos = 0;
}

NFM_CODE int nacid_pick(nacid *a, int add)
{
    int len = a->length, chosen = -1;
    float sum = 0.0f, r;
    add = add ? 1 : 0;
    for (int s = 0; s < len; ++s)
        if (!!(a->step[s].flags & NACID_ON) != add) sum += add ? pos_w(a, s) : 1.0f / pos_w(a, s);
    r = rndf(&a->rng) * sum;
    for (int s = 0; s < len; ++s) {
        if (!!(a->step[s].flags & NACID_ON) == add) continue;
        chosen = s;
        if ((r -= add ? pos_w(a, s) : 1.0f / pos_w(a, s)) < 0.0f) break;
    }
    return chosen;
}

NFM_CODE void nacid_resize(nacid *a, int n)
{
    int old = a->length, loop = old / a->bar * a->bar;
    nacid_set_length(a, n);
    if (loop < a->bar) loop = a->bar;             /* (shorter than a bar: its tail rests) */
    for (int s = old; s < a->length; ++s) {
        int from = s % loop;
        if (from < old && from != s) a->step[s] = a->step[from];
        else a->step[s].flags &= (uint8_t)~NACID_ON;
    }
}

NFM_CODE void nacid_set_grid(nacid *a, int triplet)
{
    a->bar = triplet ? NACID_TBAR : NACID_BAR;
    nacid_set_length(a, a->length);
}

/* (the quarter's sixteenths 1 2 3 4 to triplets 1 2 3 3, a shuffle; back 1 2 3; two on one: the
 * first, as nseq's grid counts for the length and the playhead) */
NFM_CODE void nacid_regrid(nacid *a, int triplet)
{
    nacid_note *st = a->step, mapped[NACID_STEPS] = { { 0, 0 } };
    int s;
    if ((a->bar == NACID_TBAR) == !!triplet) return;
    if (triplet) {
        for (s = 0; s < NACID_STEPS; ++s) {
            int d = s / 4 * 3 + (s % 4 < 2 ? s % 4 : 2);
            /* First step wins ties; a sounding step takes priority over a rest. */
            if (s % 4 != 3 || (!(mapped[d].flags & NACID_ON) && (st[s].flags & NACID_ON)))
                mapped[d] = st[s];
        }
        a->length = (uint8_t)(a->length / 4 * 3 + (a->length % 4 < 3 ? a->length % 4 : 3));
        a->pos = (uint8_t)(a->pos / 4 * 3 + (a->pos % 4 < 3 ? a->pos % 4 : 3));
    } else {
        for (s = NACID_TBAR * NACID_MAX_BARS - 1; s >= 0; --s) {
            int d = s / 3 * 4 + s % 3;
            mapped[d] = st[s];
            if (s % 3 == 2) {
                mapped[d + 1] = st[s];
                mapped[d + 1].flags &= (uint8_t)~NACID_ON;
            }
        }
        a->length = (uint8_t)(a->length / 3 * 4 + a->length % 3);
        a->pos = (uint8_t)(a->pos / 3 * 4 + a->pos % 3);
    }
    for (s = 0; s < NACID_STEPS; ++s) st[s] = mapped[s];
    a->bar = triplet ? NACID_TBAR : NACID_BAR;
    if (a->length < 1) a->length = 1;
    if (a->pos >= a->length) a->pos = 0;
}

NFM_CODE void nacid_set_step(nacid *a, int s, int flags, int note)
{
    if (s < 0 || s >= NACID_STEPS) return;
    a->step[s].flags = (uint8_t)(flags & 7);
    a->step[s].note = (int8_t)(note < -12 ? -12 : note > 24 ? 24 : note);
}

NFM_CODE void nacid_reset(nacid *a)
{
    a->pos = 0;
    a->last = -1;
}

NFM_CODE void nacid_stop(nacid *a)
{
    a->pending = 0;
    a->gate_on = 0;
    a->acc_gate = 0;
    a->last = -1;
}

NFM_CODE void nacid_route(nacid *a, int filter, float drive, float rev, float dly)
{
    a->ins_f_to = filter ? 1.0f : 0.0f;
    if (drive != a->drive_to) {                   /* (a new drive starts its loudness match over, */
        float dc = a->sat.dc, g = a->sat.gain;    /* the DC and the gain gliding on from where they were) */
        a->drive_to = drive;
        nfm_sat_set(&a->sat, drive);
        a->sat.thru = 1.0f;                       /* (a bass note's own lows not in its DC) */
        if (a->sat.amount > 0.0f && dc != 0.0f) a->sat.dc = dc, a->sat.gain = g;
    }
    a->rev_to = rev;
    a->dly_to = dly;
}

/* ----------------------------------------------------------------------------------- the voice ---
 * A step: a rest closes the gate. A note after a step that slid on (its gate still held) glides there:
 * the pitch's RC goes on from where it is, the envelopes and the VCA go on as they are. Its accent
 * starts no envelope either: as a 303's, it takes the cutoff envelope where it has decayed to, so an
 * accent on a slid note is a weak one. Any other note is a new attack: the pitch there at once, the
 * cutoff envelope and the VCA from the top (Open303's: the VCA at once, its de-clicker rounding it).
 * The oscillator's phase is never touched. */
NFM_CODE void nacid_apply_event(nacid *a, const nacid_event *event)
{
    int legato = a->gate_on && a->sounding && a->gate < 0.0f;
    if (!event->on) {
        a->gate_on = 0;
        a->acc_gate = 0;
        return;
    }
    a->cv_to = event->pitch;
    a->acc_gate = event->accent;
    a->acc_rel = event->accent;                   /* (the VCA's release: 50 ms after an accent, else 1) */
    a->accent = event->accent;                    /* (the cutoff envelope's decay: short on an accent, slid too) */
    if (a->acc_gate) a->acc_env = legato ? a->env : 1.0f;
    if (!legato) {
        a->cv = a->cv_to;
        a->freq = 65.406f * exp2f_(a->cv * (1.0f / 12.0f));
        pitch_step(a);
        a->env = 1.0f;
        a->attack = 1;
        /* the modulation effect: this note's chance (a slid note keeps the one before's) */
        if (a->mod.type == NFM_MOD_OFF || a->mod.chance <= 0.0f ||
            ((a->mod.type == NFM_MOD_FLANGER || a->mod.type == NFM_MOD_CHORUS) && !a->ms.line))
            a->mod_to = 0.0f;
        else
            a->mod_to = a->mod.chance >= 1.0f || rndf(&a->rng) < a->mod.chance ? 1.0f : 0.0f;
    }
    a->gate_on = 1;
    a->sounding = 1;
    a->gate = event->gate_samples;
}

/* The musical scheduler supplies instructions; the first sound model is 303. */
NFM_CODE static void play(nacid *a, nacid_note st, int slide)
{
    nacid_event event = {
        (float)(a->root + st.note) + a->tune,
        slide ? -1.0f : a->step_len * 0.5f,
        (uint8_t)((st.flags & NACID_ON) != 0),
        (uint8_t)((st.flags & NACID_ACCENT) != 0)
    };
    nacid_apply_event(a, &event);
}

NFM_CODE void nacid_step(nacid *a, float delay, float step_len)
{
    if (a->pending) play(a, a->next, a->next_slide);         /* (the one before, still waiting) */
    if (a->pos >= a->length) a->pos = 0;
    nacid_note st = a->step[a->pos];
    a->last = (int16_t)a->pos;
    if (++a->pos >= a->length) {
        a->pos = 0;
        if (rndf(&a->rng) < a->p[NACID_P_EVOLVE]) evolve(a);
    }
    if (a->mute) st.flags = 0;
    a->next = st;
    a->next_slide = (st.flags & (NACID_ON | NACID_SLIDE)) == (NACID_ON | NACID_SLIDE);
    a->step_len = step_len;
    a->at = a->now + (uint32_t)(delay < 0.0f ? 0.0f : delay);
    a->pending = 1;
}

NFM_CODE void nacid_hit(nacid *a, int note, int accent)
{
    nacid_note st = { (uint8_t)(NACID_ON | (accent ? NACID_ACCENT : 0)), (int8_t)note };
    a->gate_on = 0;                                           /* never a slide */
    if (a->step_len <= 0.0f) a->step_len = a->sr * 0.134f;
    play(a, st, 0);
}

/* ---------------------------------------------------------------------------------- Deviance ---
 * The four knobs (cutoff, resonance, Env Mod, Decay) played by a hand that listens to the drums. Each
 * goes its own slow way to where the drums' intensity puts it: hard drums, the resonance high, Env Mod
 * middle to high and the cutoff in the middle (Env Mod opens it enough); calm ones, the resonance and
 * Env Mod back, the cutoff lower, the decay longer. One way in six goes against that. Each knob takes
 * its own time: one may sweep in half a bar while another takes eight, and then stays a few bars. By
 * chance, on a beat, a quick turn there and back on one or more knobs (two steps to half a bar, once or
 * a few times over), likelier with hard drums, in bars 4 and 8 of the phrase and on the last beat. In
 * some phrases (more with hard drums) the cutoff and Env Mod build over the last four bars and let go on
 * the one. Deviance: how much of it is heard over the knobs as set; at 100, mostly the hand's. Turning
 * one of the four yourself, Deviance lets go of them all for 2 s after the last turn (nacid_touch).
 *
 * The hand tires: playing hard spends its energy (with hard drums about three phrases' worth, give or
 * take), and when it is gone it rests, from a bar on a half phrase: the knobs back to the calm place in
 * a bar or two, whatever the drums do, no turns, no build, for eight bars (now and then four or twelve).
 * Then all of it at once again, from where the drums are. Playing calm, it gets its energy back. */
NFM_DATA NFM_HOT_DATA static const float dlo[4] = { 0.25f, 0.45f, 0.30f, 0.55f };   /* the rule's place, calm drums */
NFM_DATA NFM_HOT_DATA static const float dhi[4] = { 0.45f, 0.90f, 0.80f, 0.30f };   /* ...hard drums */

NFM_CODE static float step_samples(const nacid *a) { return a->step_len > 0.0f ? a->step_len : a->sr * 0.134f; }

/* the intensity the hand plays at: the drums', none while it rests */
NFM_CODE NFM_HOT static inline float dev_mood(const nacid *a) { return a->d_rest ? 0.0f : a->d_mood; }

/* knob i: a new way, and how long it takes (resting: to the calm place in a bar or two, and it stays;
 * just rested: back in one to four bars) */
NFM_CODE static void dev_way(nacid *a, int i)
{
    uint32_t *r = &a->drng;
    float t = lerp(dlo[i], dhi[i], dev_mood(a)) + (rndf(r) + rndf(r) - 1.0f) * 0.1f;
    if (!a->d_rest && rndf(r) < 0.16f) t = 0.1f + 0.85f * rndf(r);   /* against the rules */
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float bars = a->d_rest ? 1.0f + rndf(r) : a->d_woke ? 1.0f + 3.0f * rndf(r)
                 : rndf(r) < 0.3f ? 0.5f + 0.5f * rndf(r) : 2.0f + 6.0f * rndf(r);
    float d = t - a->dw[i];
    a->dw_to[i] = t;
    a->dw_v[i] = (d < 0.0f ? -d : d) * 32.0f / (bars * (float)a->bar * step_samples(a));
    a->dw_hold[i] = a->d_rest ? 255 : (uint8_t)((int)bars + 1 + (int)(rnd(r) % 4u));
}

/* a bar's energy: spent playing hard (above a third of the way, a phrase of the hardest takes a third
 * of it, by chance more or less), got back playing calm; gone, a rest from the next half phrase. A
 * rest's end: every knob a new way at once, from the drums. */
NFM_CODE static void dev_energy(nacid *a, int bar)
{
    uint32_t *r = &a->drng;
    a->d_woke = 0;
    if (a->d_rest) {
        if (--a->d_rest) return;
        a->d_energy = 1.0f;
        a->d_woke = 1;
        for (int i = 0; i < 4; ++i) a->dw_hold[i] = 0;
        return;
    }
    float m = a->d_mood - 0.33f;
    if (m > 0.0f) a->d_energy -= m * (1.0f / 0.67f) * (1.0f / 24.0f) * (0.5f + rndf(r));
    else a->d_energy += -m * 0.1f;
    a->d_energy = a->d_energy > 1.0f ? 1.0f : a->d_energy;
    if (a->d_energy <= 0.0f && bar % 4 == 0) {
        float x = rndf(r);
        a->d_rest = (uint8_t)(x < 0.2f ? 4 : x < 0.85f ? 8 : 12);
        a->d_arc_on = 0;
        for (int i = 0; i < 4; ++i) a->dw_hold[i] = 0;
    }
}

/* a quick turn there and back: which knobs, which way (the cutoff and Env Mod mostly up), how far, how
 * fast; shorter with hard drums */
NFM_CODE static void dev_turn(nacid *a)
{
    NFM_DATA static const float ch[4] = { 0.6f, 0.35f, 0.5f, 0.4f }, up[4] = { 0.8f, 0.7f, 0.75f, 0.5f };
    uint32_t *r = &a->drng;
    float m = dev_mood(a), x = rndf(r);
    int any = 0, len = x < 0.25f + 0.2f * m ? 2 : x < 0.75f ? 4 : 8;
    for (int i = 0; i < 4; ++i) {
        a->db_amp[i] = 0.0f;
        if (rndf(r) < ch[i]) {
            float amt = (0.1f + 0.15f * rndf(r)) * (0.7f + 0.5f * m);
            a->db_amp[i] = rndf(r) < up[i] ? amt : -amt;
            any = 1;
        }
    }
    if (!any) a->db_amp[0] = 0.2f;
    x = rndf(r);
    a->db_cyc = (uint8_t)(len == 2 || x < 0.6f ? 1 : x < 0.88f ? 2 : 3);
    a->db_ph = 0.0f;
    a->db_inc = 32.0f / ((float)len * step_samples(a));
}

NFM_CODE void nacid_touch(nacid *a)
{
    a->d_hold = 2.0f * a->sr;
    a->d_live = 0;                                 /* (from the knobs as set when it comes back) */
}

NFM_CODE void nacid_feel(nacid *a, float mood, int ps)
{
    if (a->d_hold > 0.0f) a->d_hold -= step_samples(a);
    if (a->p[NACID_P_DEVIANCE] <= 0.0f || a->d_hold > 0.0f) {   /* off or resting: the offsets glide away (at once if silent) */
        a->d_live = 0;
        if (!a->sounding) a->dv[0] = a->dv[1] = a->dv[2] = a->dv[3] = 0.0f;
        return;
    }
    if (!a->d_live) {                              /* from where the knobs are */
        for (int i = 0; i < 4; ++i) {
            a->dw[i] = a->dw_to[i] = a->p[NACID_P_CUTOFF + i];
            a->dw_v[i] = 0.0f;
            a->dw_hold[i] = 0;
        }
        a->d_mood = mood;
        a->d_rest = a->d_woke = 0;                 /* (its energy as it was) */
        a->d_live = 1;
    }
    a->d_mood += (mood - a->d_mood) * 0.15f;       /* (about a bar to follow) */
    int pos = ps % NACID_BAR, bar = (ps / NACID_BAR) % 8;
    if (pos == 0) {
        dev_energy(a, bar);
        for (int i = 0; i < 4; ++i) {
            if (a->dw_hold[i]) a->dw_hold[i] -= a->dw_hold[i] < 255;
            else dev_way(a, i);
        }
        if (bar == 0) a->d_arc_on = !a->d_rest && rndf(&a->drng) < 0.3f + 0.4f * a->d_mood;
    }
    a->d_arc = a->d_arc_on && bar >= 4 ? (float)(ps % 128 - 64) * (1.0f / 64.0f) : 0.0f;
    if (pos % 4 == 0 && a->db_ph >= 1.0f && !a->d_rest) {
        float c = 0.035f + 0.1f * a->d_mood;
        if (bar == 3 || bar == 7) c *= 2.0f;
        if (pos == 12) c *= 1.5f;
        if (rndf(&a->drng) < c) dev_turn(a);
    }
}

/* every 32 samples: the ways on, the turn, the build; the offsets over the knobs glide to them */
NFM_CODE NFM_HOT static void dev_control(nacid *a)
{
    if (a->dctl++ & 3) return;
    float D = a->d_live ? a->p[NACID_P_DEVIANCE] : 0.0f, tw = 0.0f;
    if (a->db_ph < 1.0f) {                         /* a turn: there and back, db_cyc times */
        float f = a->db_ph * (float)a->db_cyc;
        f -= (float)(int)f;
        tw = 4.0f * f * (1.0f - f);
        a->db_ph += a->db_inc;
    }
    for (int i = 0; i < 4; ++i) {
        float d = a->dw_to[i] - a->dw[i], v = a->dw_v[i];
        a->dw[i] = d > v ? a->dw[i] + v : d < -v ? a->dw[i] - v : a->dw_to[i];
        float to = D * (0.8f * (a->dw[i] - a->p[NACID_P_CUTOFF + i]) + a->db_amp[i] * tw);
        if (i == 0 || i == 2) to += D * (i ? 0.1f : 0.12f) * a->d_arc;
        a->dv[i] += (to - a->dv[i]) * a->dsm;
        if (!a->d_live && a->dv[i] < 1e-5f && a->dv[i] > -1e-5f) a->dv[i] = 0.0f;
    }
}
NFM_CODE NFM_HOT static inline float knob(const nacid *a, int i)
{
    float v = a->p[NACID_P_CUTOFF + i] + a->dv[i];
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

/* the cutoff and the envelopes' rates, every 8 samples. The cutoff: the knob, the envelope, the
 * accent's sweep. The filter: the 303's diode ladder (ladder()), the resonance's feedback through a
 * high-pass at 100 Hz; up to just short of oscillating. */
NFM_CODE NFM_HOT static void control(nacid *a)
{
    if (a->d_live || a->dv[0] != 0.0f || a->dv[1] != 0.0f || a->dv[2] != 0.0f || a->dv[3] != 0.0f) dev_control(a);
    float cut = knob(a, 0), reso = knob(a, 1), em = knob(a, 2), dec = knob(a, 3);
    /* the drift of an analogue voice: the pitch (a few cents) and the cutoff (a few per cent) each on a
     * slow way of its own, a new place now and then (about every 0.7 s), a glide of half a second there */
    if (a->wander > 0.0f) {
        NFM_DATA NFM_HOT_DATA static const float wdepth[2] = { 0.025f, 0.04f };   /* semitones, octaves */
        float wg = 16.0f / a->sr;
        for (int i = 0; i < 2; ++i) {
            if ((rnd(&a->wrng) & 4095u) == 0u) a->wd_c[i] = (2.0f * rndf(&a->wrng) - 1.0f) * wdepth[i];
            a->wd[i] += (a->wd_c[i] - a->wd[i]) * wg;
        }
        a->wmul = exp2f_(a->wd[0] * a->wander * (1.0f / 12.0f));
        pitch_step(a);
    }
    /* the knobs as Open303 measured them on a 303: the cutoff 314 Hz .. 2.4 kHz, the resonance most of
     * the way in its first half */
    float base = 314.0f * exp2f_(cut * 2.9306f);
    float r = (1.0f - exp2f_(-3.0f * 1.4427f * reso)) * 1.0523956f;
    /* Env Mod, Open303's measured mapping: how far the envelope sweeps (in octaves; more with the
     * cutoff up) and where it rests below the knob; the envelope through its 3 ms RC. The accent: the
     * envelope through an RC of 15 ms (an accented note's; else it lets go as fast), on top */
    float slo = 3.773996f * em + 0.736966f, shi = 4.194549f * em + 0.864345f;
    float sc = (1.0f - cut) * slo + cut * shi, off = 0.048293f * cut + 0.294391f;
    a->env_rc += (a->env - a->env_rc) * a->rc1;
    /* (Wild's: the sweep capacitor charges in Open303's 15 ms and lets go slowly; the more resonance,
     * the slower both, as the 303's resonance pot is on it too, so accents in a row build up) */
    float src = a->acc_gate ? a->acc_env : 0.0f;
    float chg = 1.0f - exp2f_(-8.0f * 1.4427f / ((0.015f + 0.05f * reso) * a->sr));
    float dis = 1.0f - exp2f_(-8.0f * 1.4427f / ((0.08f + 0.5f * reso) * a->sr));
    a->acc_cap += (src - a->acc_cap) * (src > a->acc_cap ? chg : dis);
    float oct = sc * (a->env_rc - off) + (a->accent ? a->p[NACID_P_ACCENT] : 0.0f) * a->acc_cap + a->wd[1] * a->wander;
    float fc = base * exp2f_(oct);
    fc = fc < 200.0f ? 200.0f : fc > 20000.0f ? 20000.0f : fc;          /* (Open303's limits) */
    /* Open303's TeeBeeFilter (TB_303 mode: four stages, the bottom one twice as fast, mystran & kunn's
     * fit to a 303's response) at 2x: its coefficients here, a step a sample towards them */
    float fx = fc * (0.70710678f * 0.5f) / a->sr;
    float b0 = (0.00045522346f + 6.1922189f * fx) / (1.0f + 12.358354f * fx + 4.4156345f * (fx * fx));
    float k = fx * (fx * (fx * (fx * (fx * (fx + 7198.6997f) - 5837.7917f) - 476.47308f) + 614.95611f) + 213.87126f) + 16.998792f;
    float g2 = 2.0f * ((k * (1.0f / 17.0f) - 1.0f) * r + 1.0f) * (1.0f + r);
    k *= r;
    a->d_b0 = (b0 - a->b0) * 0.125f;
    a->d_k = (k - a->k) * 0.125f;
    a->d_g2 = (g2 - a->g2) * 0.125f;
    if (a->b0 <= 0.0f) {                                               /* (from silence: there at once) */
        a->b0 = b0, a->k = k, a->g2 = g2;
        a->d_b0 = a->d_k = a->d_g2 = 0.0f;
    }
    /* (Wild's: the diodes' knee as it is up to 5 kHz, from there wider with the cutoff squared: at 2x
     * the bent stages cannot keep up with a cutoff that high, and with the resonance up the ladder
     * breaks into a whistle that folds down (around 11 kHz, with the knobs all up); 4x would not) */
    float q = fc * (1.0f / KNEE_FC);
    a->knee = q > 1.0f ? DIODE_V * q * q : DIODE_V;
    a->knee_i = 1.0f / a->knee;
    float g = tan_pi(fc * 0.5f / a->sr);
    a->ga = g / (1.0f + g);
    /* the decay: Open303's 200 ms .. 2 s; an accent cuts it to 200 ms */
    float t = a->accent ? 0.2f : 0.2f * exp2f_(dec * 3.3219281f);
    a->dk_env = exp2f_(-8.0f * 1.4427f / (t * a->sr));
    a->dk_acc = exp2f_(-1.4427f / (0.2f * a->sr));
}

/* ----------------------------------------------------------------------------- 2x oversampled ---
 * The oscillator and the ladder run at twice the rate: the clip in the resonance's feedback (and the
 * square's) makes overtones past the top that would fold back between a note's harmonics, most with the
 * resonance up and the cutoff open, and the ladder keeps its shape further up. Back down through a
 * halfband: 27 taps, 7 multiplies a sample, flat to 17 kHz, -57 dB from 27 kHz. */
NFM_DATA NFM_HOT_DATA static const float hbc[7] = { 0.31402690f, -0.09586685f, 0.04802163f, -0.02583784f, 0.01338052f, -0.00619374f, 0.00246937f };

#define SAW_BOW 0.12f

/* the wave at phase t, dt its step */
NFM_CODE NFM_HOT static inline float osc(nacid *a, float t, float dt)
{
    float x;
    switch (a->wave) {
    default:
    case NACID_SAW: {                        /* Open303's, falling; its ramp bowed a little as a 303's (a
                                              * capacitor charging: steeper at one end, rounder at the other) */
        float r = 2.0f * t - 1.0f;
        x = SAW_BOW * (r * r - 0.33333333f) - r + blep(t, dt);
        break;
    }
    case NACID_SQUARE:                       /* Open303's 303 square: the ramp through a transistor's tanh
                                              * (36.9 dB of drive), a hard edge at the wrap, its DC off, at
                                              * half the saw's level */
        x = 0.5f * (soft(69.984f * (t + t - 1.0f) + 4.37f) - 0.06245f - blep(t, dt));
        break;
    case NACID_PULSE: {                      /* 20 % */
        float t2 = t + 0.8f;
        if (t2 >= 1.0f) t2 -= 1.0f;
        x = (t < 0.2f ? 1.0f : -1.0f) + blep(t, dt) - blep(t2, dt) + 0.6f;   /* (its DC off) */
        break;
    }
    case NACID_TRI: x = t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t; break;
    case NACID_SINE: {                       /* a parabola pair, near enough a sine */
        float u = t < 0.5f ? t * 4.0f - 1.0f : 3.0f - t * 4.0f;
        x = u * (1.5f - 0.5f * u * u);
        break;
    }
    case NACID_DUO: {                        /* two saws, 12 cents apart */
        float dt2 = dt * 1.00696f, t2 = a->phase2 + dt2;
        if (t2 >= 1.0f) t2 -= 1.0f;
        a->phase2 = t2;
        x = (2.0f * t - 1.0f - blep(t, dt) + 2.0f * t2 - 1.0f - blep(t2, dt2)) * 0.6f;
        break;
    }
    }
    return x;
}

#define VCA_ROOM 3.0f
#define TAIL 16384u   /* the effects run on after a note: 0.37 s (the drive's DC filter down 50 dB, the mod's line through) */
NFM_CODE NFM_HOT static inline float ladder_tick(nacid *a, float x, float fb0, float fa1)
{
    /* Open303's TeeBeeFilter: the feedback through its high-pass, four stages (the first twice as
     * fast), each loading the one before */
    float t = a->k * a->s[3];
    a->sf = fb0 * (t - a->fbx) + fa1 * a->sf;
    a->fbx = t;
    t = x - a->sf;
    float bv = a->b0 * a->knee, vi = a->knee_i, y1 = a->s[0], y2 = a->s[1], y3 = a->s[2], y4 = a->s[3];
    /* (Wild's: the diodes bend, each stage's drive through a soft knee) */
    y1 += 2.0f * bv * soft((t - y1 + y2) * vi);
    y2 += bv * soft((y1 - 2.0f * y2 + y3) * vi);
    y3 += bv * soft((y2 - 2.0f * y3 + y4) * vi);
    y4 += bv * soft((y3 - 2.0f * y4) * vi);
    a->s[0] = y1, a->s[1] = y2, a->s[2] = y3, a->s[3] = y4;
    return a->g2 * y4;
}

/* Open303's high-pass at 44.5 Hz before the ladder, at 2x */
NFM_CODE NFM_HOT static inline float pre_hp(nacid *a, float x)
{
    float y = a->hp_b0 * (x - a->hp_x) + a->hp_a1 * a->hp_y;
    a->hp_x = x;
    a->hp_y = y;
    return y;
}

/* two samples at 2x in (x0 first), one out: x1's on the taps, x0's on the centre (6 samples late) */
NFM_CODE NFM_HOT static inline float halfband(nacid *a, float x0, float x1)
{
    unsigned i = a->hb_i = (uint8_t)((a->hb_i + 1u) & 15u);
    const float *h = a->hb_a + i + 10u;           /* h[k]: i - 6 + k, h[-1 - k]: i - 7 - k */
    a->hb_a[i] = a->hb_a[i + 16u] = x1;
    a->hb_b[i & 7u] = x0;
    float y = 0.5f * a->hb_b[(i - 6u) & 7u];
    for (unsigned k = 0; k < 7u; ++k) y += hbc[k] * (h[k] + h[-1 - (int)k]);
    return y;
}

NFM_CODE NFM_HOT void nacid_render(nacid *a, const nfm_engine *e, float *out_l, float *out_r, float *rev, float *dly, int n)
{
    /* the VCA as Open303's: 1.23 s down while the gate is held, after it 1 ms (50 after an accent) */
    const float vdk = exp2f_(-1.4427f / (1.23f * a->sr));
    const float rel = exp2f_(-1.4427f / ((a->acc_rel ? 0.05f : 0.001f) * a->sr));
    const float fade = 1.0f - exp2f_(-1.4427f / (0.01f * a->sr));
    const float fx = exp2f_(-1.4427f * 6.2831853f * 150.0f / (2.0f * a->sr));   /* the feedback's high-pass: 150 Hz at 2x */
    const float hf = 0.5f * (1.0f + fx), Gf = fx;
    const float boost = 0.45f + 4.0f * a->p[NACID_P_ACCENT];
    float lvl = a->p[NACID_P_LEVEL] * 0.6f * e->master;
    nfm_mod_block(&a->mod, a->sr, n);
    for (int i = 0; i < n; ++i, ++a->now) {
        if (a->pending && (int32_t)(a->now - a->at) >= 0) {
            a->pending = 0;
            play(a, a->next, a->next_slide);
        }
        /* the pitch: the slide's RC (no other speed for a longer way) */
        if (a->cv != a->cv_to) {
            float d = a->cv_to - a->cv;
            a->cv = d < 0.0005f && d > -0.0005f ? a->cv_to : a->cv + d * a->glide;
            a->freq = 65.406f * exp2f_(a->cv * (1.0f / 12.0f));
            pitch_step(a);
        }
        float dh = a->dh, t0 = a->phase + dh, t = t0 + dh;   /* (dh: a step at 2x) */
        if (t0 >= 1.0f) t0 -= 1.0f;
        if (t >= 1.0f) t -= 1.0f;
        a->phase = t;
        float o = 0.0f;
        if (!a->sounding) {                      /* (the oscillator runs on, unheard) */
            if (a->wave == NACID_DUO && (a->phase2 += dh * 2.01392f) >= 1.0f) a->phase2 -= 1.0f;
            if (!a->tail) continue;
            /* the effects run out on silence: the drive's DC filter, the moving filter and the mod's
             * line left where the note stopped would come back as a step at the next note's start */
            --a->tail;
        } else {
            if (a->gate > 0.0f && (a->gate -= 1.0f) <= 0.0f) a->gate_on = 0;
            if (a->ctl == 0) {
                control(a);
                a->ctl = 8;
                a->env *= a->dk_env;
            }
            --a->ctl;
            a->b0 += a->d_b0;
            a->k += a->d_k;
            a->g2 += a->d_g2;
            a->acc_env *= a->dk_acc;
            /* the VCA: its envelope at once to the top, and the cutoff envelope on it while the gate is
             * held (a little on every note, an accent's much more), through the de-clicker */
            float vca;
            if (!a->gate_on) {
                vca = a->amp *= rel;
            } else {
                if (a->attack) a->amp = 1.0f, a->attack = 0;
                else a->amp *= vdk;
                vca = a->amp + (a->acc_gate ? boost : 0.45f) * a->env;
            }
            float vd = a->dc_b0 * (vca + a->dc_x2) + a->dc_b1 * a->dc_x1 + a->dc_a1 * a->dc_y1 + a->dc_a2 * a->dc_y2;
            a->dc_x2 = a->dc_x1;
            a->dc_x1 = vca;
            a->dc_y2 = a->dc_y1;
            a->dc_y1 = vd;
            if (!a->gate_on && a->amp < 0.0001f && vd < 0.0001f && vd > -0.0001f) {
                a->sounding = 0;
                a->amp = 0.0f;
                a->dc_x1 = a->dc_x2 = a->dc_y1 = a->dc_y2 = 0.0f;
                a->hp_x = a->hp_y = a->ap_x = a->ap_y = a->hp2_y = a->nt_x2 = a->nt_y1 = a->nt_y2 = 0.0f;
                a->s[0] = a->s[1] = a->s[2] = a->s[3] = a->sf = a->fbx = a->b0 = 0.0f;
                nfm_zero(a->hb_a, sizeof a->hb_a);
                nfm_zero(a->hb_b, sizeof a->hb_b);
                a->tail = TAIL;
            }
            if (a->sounding) {
                /* the oscillator and the ladder twice a sample, back down through the halfband */
                float u = ladder_tick(a, pre_hp(a, osc(a, t0, dh)), hf, Gf);
                u = halfband(a, u, ladder_tick(a, pre_hp(a, osc(a, t, dh)), hf, Gf));
                /* Open303's all-pass, high-pass and notch (the 303's coupling, the phase it gives the wave) */
                float y = a->ap_b0 * (u - a->ap_y) + a->ap_x;
                a->ap_x = u;
                float h = a->hp2_b0 * (y - a->ap_y) + a->hp2_a1 * a->hp2_y;
                a->ap_y = y;
                y = a->nt_b0 * (h + a->nt_x2) + a->nt_b1 * a->hp2_y + a->nt_a1 * a->nt_y1 + a->nt_a2 * a->nt_y2;
                a->nt_x2 = a->hp2_y;
                a->hp2_y = h;
                a->nt_y2 = a->nt_y1;
                a->nt_y1 = y;
                /* the VCA, Open303's (a line's loudness about as before, its accents' peaks the 303's); a
                 * transistor pair, so it rounds what goes through it loud (Wild's) */
                o = y * 0.6f * vd;
                o = VCA_ROOM * soft(o * (1.0f / VCA_ROOM)) * lvl;
            }
        }

        /* the drive, then the moving filter when the effects chose it (faded in and out) */
        a->ins_f += (a->ins_f_to - a->ins_f) * fade;
        if (a->sat.amount > 0.0f) {
            o = nfm_sat_tick(&a->sat, o);
            if (a->ctl == 0) nfm_sat_control(&a->sat);
        }
        if (a->ins_f > 0.001f) {
            float gg = a->still ? e->ins_g0 : e->ins_g;
            float hp = (o - (a->still ? e->ins_kg0 : e->ins_kg) * a->is1 - a->is2) * (a->still ? e->ins_h0 : e->ins_h);
            float bp = gg * hp + a->is1;
            a->is1 = gg * hp + bp;
            float lp = gg * bp + a->is2;
            a->is2 = gg * bp + lp;
            o += (lp + (bp * 1.5f - lp) * (a->still ? e->ins_morph0 : e->ins_morph) - o) * a->ins_f;
        }
        if (a->mod.type != NFM_MOD_OFF && (a->mod_to > 0.0f || a->mod_mix > 0.001f)) {
            float y = nfm_mod_tick(&a->mod, &a->ms, o, i);
            a->mod_mix += (a->mod_to - a->mod_mix) * fade;
            o += (y - o) * a->mod_mix;
        } else {
            a->mod_mix = 0.0f;
        }
        out_l[i] += o;
        out_r[i] += o;
        a->send_rev += (a->rev_to - a->send_rev) * fade;
        a->send_dly += (a->dly_to - a->send_dly) * fade;
        if (rev) rev[i] += o * a->send_rev;
        if (dly) dly[i] += o * a->send_dly;
        float m = o < 0.0f ? -o : o;
        a->peak = m > a->peak ? m : a->peak * 0.9997f;
    }
    if (!a->sounding) a->peak *= 0.5f;
}
