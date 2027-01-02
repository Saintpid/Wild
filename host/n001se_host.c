/* SPDX-License-Identifier: GPL-3.0-only */
/* n001se on the host: the whole app (UI, project, engine) against a simulated FM-1 driven by a script.
 * Audio goes to a WAV, the screen to PNGs, the lights to text, MIDI out to a log. The device-only
 * parts (HAL, USB, OTA, flash driver) are replaced by plat.h implemented here. (FiMba-1's kalimba_host,
 * from FoMni's omni_host and X0X's x0x_host.)
 *
 *   n001se_host SCRIPT [OUTDIR]
 *
 * Script, one command per line (# comments):
 *   wait MS                      run the device for MS milliseconds
 *   press BTN | release BTN | tap BTN     (BTN: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+)
 *   key K down|up | tapkey K     (K: 0..26 = F3..G5, or w0..w15 white keys, b0..b10 black keys)
 *   turn ENC N [MS]              (ENC: SELECT ALGO PRESET K1 K2 K3 K4; N detents, MS apart, default 80)
 *   spin ENC N                   N detents at once, exactly N (no acceleration)
 *   master N                     MASTER pot 0..4096
 *   midi B0 B1 B2                incoming USB MIDI message (hex bytes)
 *   clock N MS                   N MIDI clock ticks (F8), MS apart
 *   wav FILE | wavstop           start / stop recording the output
 *   peakreset                    restart the output peak (expect peak_db_min / peak_db_max)
 *   shot FILE.png                save the screen
 *   leds                         print the lit buttons and keys (# lit, + dim, - faint)
 *   expect WHAT VALUE            check state: exit 1 on mismatch; VALUE "<N" / ">N" is a bound
 *                                (WHAT: view dirty store_writes midi_out playing track bar lock live list slot preset
 *                                 stepN velN noteN (step N of the selected track) hits velmin len mute
 *                                 voices phrase ext bpm gparN tparN (the selected track's) kindT
 *                                 dimkeys litkeys faintkeys (bits) dropped peak_db_max peak_db_min
 *                                 the acid line: alen anotes alast aflagsN anoteN aparN alevel; glitches; perf;
 *                                 patkeepN patmovedN (N 5: the acid line); bank banks bankdirty parts partofN
 *                                 songs listfree listlen copyfrom;
 *                                 rec lanes lanebarsN autodirty)
 *   reboot                       re-run boot from the simulated flash (persistence test)
 */
#define OM_HOST 1
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L          /* clock_gettime under -std=c99 (glibc hides it otherwise) */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#define __attribute__(x)

/* ------------------------------------------------------------ screen --- */
static uint16_t fb[240 * 240];          /* RGB565, byte-swapped as the panel takes it (gfx.c) */
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sc = (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8));
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = sc;
}
static uint32_t blits;
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    blits++;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u)
                fb[(y + j) * 240u + x + i] = px[j * w + i];
}
#include "../firmware/src/gfx.c"


/* ---------------------------------------------------------- platform --- */
#include "../firmware/src/app/plat.h"

static uint32_t now_ms, held_btn, held_keys, master = 2048;
static int32_t enc_acc[NE];
static uint32_t lit_btn, lit_keys, dim_keys, faint_keys;

uint32_t plat_ms(void) { return now_ms; }
uint32_t plat_buttons(void) { return held_btn; }
uint32_t plat_keys(void) { return held_keys; }
int32_t plat_enc(int role)
{
    int32_t v = enc_acc[role];
    enc_acc[role] = 0;
    return v;
}
uint32_t plat_master(void) { return master; }
void plat_leds(uint32_t b, uint32_t k, uint32_t d, uint32_t f)
{
    lit_btn = b;
    lit_keys = k;
    dim_keys = d & ~k;                           /* (a lit key is lit, not dim: plat_fm1.c) */
    faint_keys = f & ~k & ~d;
}

#define MQ 256
static uint32_t min_q[MQ], mi_w, mi_r;
static FILE *midi_log;
static uint32_t midi_out_count, clock_out_count;
int plat_midi_in(uint32_t *pkt)
{
    if (mi_r == mi_w)
        return 0;
    *pkt = min_q[mi_r++ % MQ];
    return 1;
}
/* the USB port as a host (Wild's Fire): a scripted device (usbhost NAME / usbhost -, fire S D1 D2), and what the
 * firmware sends it read back as a Fire would: its pads' colours from the SysEx, its button LEDs from the CCs */
static int host_want, host_dev;                  /* asked for; a device plugged in (on the hub) */
static char host_name[32];
static uint32_t host_q[64], host_w, host_r;
static uint32_t fire_rgb[64];                    /* r << 16 | g << 8 | b */
static int fire_led[128];
static uint8_t fire_sx[512];
static uint32_t fire_sx_n, fire_sysex_count;
static int lp_got[128];                          /* a Launchpad's: the velocity of note N (row * 16 + col) */
void plat_usb_host(int on)
{
    host_want = on != 0;
    host_r = host_w;
}
int plat_usb_host_state(void) { return !host_want ? 0 : host_dev ? 2 : 1; }
const char *plat_usb_host_name(void) { return plat_usb_host_state() == 2 ? host_name : ""; }
int plat_usb_host_in(uint32_t *pkt)
{
    if (host_r == host_w || plat_usb_host_state() != 2)
        return 0;
    *pkt = host_q[host_r++ % 64u];
    return 1;
}
int plat_midi_out_room(void) { return 64; }
static void fire_out(uint32_t pkt)               /* a packet to the device on the port */
{
    uint32_t cin = pkt & 15u, k, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : cin == 5u ? 1u : 0u;
    if (cin == 9u) {
        lp_got[(pkt >> 16) & 0x7Fu] = (int)((pkt >> 24) & 0x7Fu);
        return;
    }
    if (cin == 0xBu) {
        fire_led[(pkt >> 16) & 0x7Fu] = (int)((pkt >> 24) & 0x7Fu);
        if (!((pkt >> 16) & 0x7Fu) && !((pkt >> 24) & 0x7Fu))
            memset(lp_got, 0, sizeof lp_got);    /* a Launchpad's reset */
        if (((pkt >> 16) & 0x7Fu) == 0x7Fu) {    /* all off */
            memset(fire_rgb, 0, sizeof fire_rgb);
            memset(fire_led, 0, sizeof fire_led);
        }
        return;
    }
    for (k = 0; k < nb; k++) {
        uint8_t b = (uint8_t)(pkt >> (8u * (k + 1u)));
        if (b == 0xF0u)
            fire_sx_n = 0;
        if (fire_sx_n < sizeof fire_sx)
            fire_sx[fire_sx_n++] = b;
        if (b == 0xF7u && fire_sx_n > 8 && fire_sx[1] == 0x47 && fire_sx[2] == 0x7F && fire_sx[3] == 0x43 &&
            fire_sx[4] == 0x65) {
            uint32_t len = (uint32_t)fire_sx[5] << 7 | fire_sx[6], i;
            if (len + 8u != fire_sx_n)
                fprintf(stderr, "fire: pad SysEx length %u in %u bytes\n", len, fire_sx_n);
            for (i = 7; i + 4u <= fire_sx_n - 1u; i += 4u)
                fire_rgb[fire_sx[i] & 63u] = (uint32_t)fire_sx[i + 1] << 16 | (uint32_t)fire_sx[i + 2] << 8 | fire_sx[i + 3];
            fire_sysex_count++;
        }
    }
}
void plat_midi_out(uint32_t pkt)
{
    if (plat_usb_host_state() == 2) {
        fire_out(pkt);
        return;
    }
    midi_out_count++;
    if (((pkt >> 8) & 0xFF) == 0xF8) {
        clock_out_count++;
        return;
    }
    if (midi_log)
        fprintf(midi_log, "%u ms: %02X %02X %02X\n", now_ms, (pkt >> 8) & 0xFF, (pkt >> 16) & 0xFF, (pkt >> 24) & 0xFF);
}

/* flash: one buffer per object, kept across a simulated reboot */
static uint8_t store[OBJ_NOBJ][PLAT_STORE_MAX];
static int store_len[OBJ_NOBJ] = {-1, -1};
static uint32_t store_writes;
int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    int n;
    if (obj >= OBJ_NOBJ || (n = store_len[obj]) < 0)
        return -1;
    if ((uint32_t)n > max)
        n = (int)max;
    memcpy(dst, store[obj], (size_t)n);
    return n;
}
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    if (obj >= OBJ_NOBJ || len > PLAT_STORE_MAX)
        return -1;
    memcpy(store[obj], src, len);
    store_len[obj] = (int)len;
    store_writes++;
    return 0;
}

/* the preset slots, the same way */
static uint8_t preset[PLAT_PRESETS][PLAT_STORE_MAX];
static int preset_len[PLAT_PRESETS];
static int preset_init;
static int part_code[PLAT_PRESETS], part_len[PLAT_PRESETS];    /* a song's part in the slot (-1: none): the same sectors as the presets */
static void presets_init(void)
{
    int n;
    if (!preset_init)
        for (preset_init = 1, n = 0; n < PLAT_PRESETS; n++)
            preset_len[n] = part_code[n] = -1;
}
int plat_preset_load(int n, void *dst, uint32_t max)
{
    int l;
    presets_init();
    if ((unsigned)n >= PLAT_PRESETS || (l = preset_len[n]) < 0)
        return -1;
    if ((uint32_t)l > max)
        l = (int)max;
    memcpy(dst, preset[n], (size_t)l);
    return l;
}
int plat_preset_save(int n, const void *src, uint32_t len)
{
    presets_init();
    if ((unsigned)n >= PLAT_PRESETS || len > PLAT_STORE_MAX)
        return -1;
    memcpy(preset[n], src, len);
    preset_len[n] = (int)len;
    part_code[n] = -1;
    store_writes++;
    return 0;
}
int plat_preset_used(int n)
{
    presets_init();
    return (unsigned)n < PLAT_PRESETS && preset_len[n] >= 0;
}
int plat_part_of(int n)
{
    presets_init();
    return (unsigned)n < PLAT_PRESETS ? part_code[n] : -1;
}
int plat_part_load(int n, int code, void *dst, uint32_t max)
{
    if (plat_part_of(n) != code || code < 0)
        return -1;
    {
        int l = part_len[n];
        if ((uint32_t)l > max)
            l = (int)max;
        memcpy(dst, preset[n], (size_t)l);
        return l;
    }
}
int plat_part_save(int n, int code, const void *src, uint32_t len)
{
    presets_init();
    if ((unsigned)n >= PLAT_PRESETS || len > PLAT_STORE_MAX || code < 0)
        return -1;
    memcpy(preset[n], src, len);
    preset_len[n] = -1;
    part_code[n] = code;
    part_len[n] = (int)len;
    store_writes++;
    return 0;
}
int plat_part_free(int n)
{
    presets_init();
    if ((unsigned)n >= PLAT_PRESETS)
        return -1;
    preset_len[n] = part_code[n] = -1;
    store_writes++;
    return 0;
}

int plat_preset_copy(int from, int to)
{
    presets_init();
    if ((unsigned)from >= PLAT_PRESETS || (unsigned)to >= PLAT_PRESETS || from == to || preset_len[from] < 0)
        return -1;
    return plat_preset_save(to, preset[from], (uint32_t)preset_len[from]);
}
int plat_part_copy(int from, int code, int to, int code_to)
{
    presets_init();
    if ((unsigned)from >= PLAT_PRESETS || (unsigned)to >= PLAT_PRESETS || from == to || part_code[from] != code || code < 0)
        return -1;
    return plat_part_save(to, code_to, preset[from], (uint32_t)part_len[from]);
}

/* the banks' sectors, the same way */
static uint8_t banks[PLAT_BANK_SECTORS][PLAT_STORE_MAX];
static int banks_len[PLAT_BANK_SECTORS] = {-1, -1, -1, -1, -1, -1, -1};
int plat_bank_load(int n, void *dst, uint32_t max)
{
    int l;
    if ((unsigned)n >= PLAT_BANK_SECTORS || (l = banks_len[n]) < 0)
        return -1;
    if ((uint32_t)l > max)
        l = (int)max;
    memcpy(dst, banks[n], (size_t)l);
    return l;
}
int plat_bank_save(int n, const void *src, uint32_t len)
{
    if ((unsigned)n >= PLAT_BANK_SECTORS || len > PLAT_STORE_MAX)
        return -1;
    memcpy(banks[n], src, len);
    banks_len[n] = (int)len;
    store_writes++;
    return 0;
}

static uint32_t cpu_pct;
uint32_t plat_cpu_pct(void) { return cpu_pct; }
uint32_t plat_xruns(void) { return 0; }
static uint32_t batt_mv, usb_power;     /* none, unless a scenario sets them (battery MV, usbpower 0/1) */
uint32_t plat_batt_mv(void) { return batt_mv; }
int plat_usb_power(void) { return (int)usb_power; }

/* -------------------------------------------------------------- app --- */
#include "../firmware/src/app/app.h"
#include "../firmware/src/app/project.c"
#include "../firmware/src/app/ui.c"

/* ---------------------------------------------------------- outputs --- */
static void png_write(const char *path)
{
    /* RGB PNG with stored (uncompressed) deflate blocks: no zlib needed */
    static uint8_t raw[240 * (1 + 240 * 3)];
    FILE *f = fopen(path, "wb");
    uint32_t crc_t[256], i, j, k, n = 0, a = 1, b = 0, pos, len = sizeof raw;
    uint8_t hdr[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    for (i = 0; i < 256; i++) {
        uint32_t c = i;
        for (k = 0; k < 8; k++)
            c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_t[i] = c;
    }
    for (j = 0; j < 240; j++) {
        raw[n++] = 0;
        for (i = 0; i < 240; i++) {
            uint16_t p = fb[j * 240 + i];
            p = (uint16_t)((p >> 8) | (p << 8));
            raw[n++] = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            raw[n++] = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            raw[n++] = (uint8_t)((p & 31) * 255 / 31);
        }
    }
    for (i = 0; i < len; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
#define PUT32(v) do { uint8_t q_[4] = {(uint8_t)((v) >> 24), (uint8_t)((v) >> 16), (uint8_t)((v) >> 8), (uint8_t)(v)}; fwrite(q_, 1, 4, f); } while (0)
    fwrite(hdr, 1, 8, f);
    {
        uint8_t ih[17] = {'I', 'H', 'D', 'R', 0, 0, 0, 240, 0, 0, 0, 240, 8, 2, 0, 0, 0};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(13u);
        fwrite(ih, 1, 17, f);
        for (i = 0; i < 17; i++)
            c = crc_t[(c ^ ih[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    {
        uint32_t nblk = (len + 65534) / 65535, zlen = 2 + len + nblk * 5 + 4, c = 0xFFFFFFFFu;
        uint8_t *z = malloc(zlen + 4), *q = z;
        memcpy(q, "IDAT", 4);
        q += 4;
        *q++ = 0x78;
        *q++ = 0x01;
        for (pos = 0; pos < len;) {
            uint32_t m = len - pos > 65535 ? 65535 : len - pos;
            *q++ = pos + m >= len ? 1 : 0;
            *q++ = (uint8_t)m;
            *q++ = (uint8_t)(m >> 8);
            *q++ = (uint8_t)~m;
            *q++ = (uint8_t)(~m >> 8);
            memcpy(q, raw + pos, m);
            q += m;
            pos += m;
        }
        *q++ = (uint8_t)(b >> 8);
        *q++ = (uint8_t)b;
        *q++ = (uint8_t)(a >> 8);
        *q++ = (uint8_t)a;
        PUT32(zlen);
        fwrite(z, 1, zlen + 4, f);
        for (i = 0; i < zlen + 4; i++)
            c = crc_t[(c ^ z[i]) & 255] ^ (c >> 8);
        PUT32(~c);
        free(z);
    }
    {
        uint8_t ie[4] = {'I', 'E', 'N', 'D'};
        uint32_t c = 0xFFFFFFFFu;
        PUT32(0u);
        fwrite(ie, 1, 4, f);
        for (i = 0; i < 4; i++)
            c = crc_t[(c ^ ie[i]) & 255] ^ (c >> 8);
        PUT32(~c);
    }
    fclose(f);
}

static FILE *wav;
static uint32_t wav_frames;
static float peak_out;
static void wav_open(const char *path)
{
    static const uint8_t h[44] = {0};
    wav = fopen(path, "wb");
    if (wav)
        fwrite(h, 1, 44, wav);
    wav_frames = 0;
}
static void wav_close(void)
{
    uint32_t bytes = wav_frames * 4, v;
    if (!wav)
        return;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav);
    v = 36 + bytes;
    fwrite(&v, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav);
    v = 16;
    fwrite(&v, 4, 1, wav);
    {
        uint16_t fmt[2] = {1, 2};
        uint32_t r[2] = {44100, 44100 * 4};
        uint16_t al[2] = {4, 16};
        fwrite(fmt, 2, 2, wav);
        fwrite(r, 4, 2, wav);
        fwrite(al, 2, 2, wav);
    }
    fwrite("data", 1, 4, wav);
    fwrite(&bytes, 4, 1, wav);
    fclose(wav);
    wav = 0;
}

/* --------------------------------------------------------- the device --- */
static double audio_due_ms, render_ns_total, render_budget_ns_total;
static uint32_t ui_due;
static double now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

#include "wild_stream.h"
static wild_stream host_audio;

static void boot(void)
{
    memset(&host_audio, 0, sizeof host_audio);
    ne_init();
    project_load();
    project_apply();
    lcd_fill(0, 0, 240, 240, 0);
    ui_init();
}

static void run_ms(uint32_t ms)
{
    static int32_t blk[512];
    uint32_t i, k;
    for (i = 0; i < ms; i++) {
        now_ms++;
        while (audio_due_ms <= (double)now_ms) {      /* 256-frame blocks, as the device renders them */
            double t0 = now_ns(), dt;
            while (wild_produce(&host_audio, ne_render)) {}
            wild_consume(&host_audio, blk, master);
#ifdef OM_WEB
            web_audio(blk, 256);
#endif
            dt = now_ns() - t0;
            render_ns_total += dt;
            render_budget_ns_total += 256.0 * 1e9 / 44100.0;
            cpu_pct = (uint32_t)(100.0 * dt / (256.0 * 1e9 / 44100.0));
            for (k = 0; k < 256; k++) {
                float l = (float)blk[2 * k] / 8388608.0f, r = (float)blk[2 * k + 1] / 8388608.0f;
                int16_t s[2];
                if (fabsf(l) > peak_out)
                    peak_out = fabsf(l);
                if (fabsf(r) > peak_out)
                    peak_out = fabsf(r);
                s[0] = (int16_t)(l * 32767.0f);
                s[1] = (int16_t)(r * 32767.0f);
                if (wav) {
                    fwrite(s, 2, 2, wav);
                    wav_frames++;
                }
            }
            audio_due_ms += 256.0 * 1000.0 / 44100.0;
        }
        if (now_ms >= ui_due) {
            ui_due = now_ms + 16;
            ui_frame();
        } else {
            ui_input_only();
        }
    }
}

/* ---------------------------------------------------------- script --- */
static const char *const BTN_N[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                      "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_N[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};

static int find_name(const char *const *t, int n, const char *s)
{
    int i;
    for (i = 0; i < n; i++)
        if (!strcmp(t[i], s))
            return i;
    return -1;
}

static int key_of(const char *s)
{
    if (s[0] == 'w')
        return WHITE_K[atoi(s + 1) & 15];
    if (s[0] == 'b')
        return BLACK_K[atoi(s + 1) % 11];
    return atoi(s);
}

static int expect(const char *what, const char *val)
{
    int got;
    const nseq_track *tr = &ne_seq()->track[ui.track < NE_TRACKS ? ui.track : 0];
    const nacid *ac = ne_acid();
    if (!strncmp(what, "mixlevel", 8)) {
        int channel = atoi(what + 8);
        if (channel < 1 || channel > 5) return 1;
        got = channel == 5 ? proj.a[A_LEVEL] : proj.t[channel - 1][T_LEVEL];
    } else if (!strcmp(what, "mixer"))
        got = mixer_open;
    else if (!strcmp(what, "diagnostics"))
        got = diagnostics_open;
    else if (!strcmp(what, "view"))
        got = ui.view;
    else if (!strcmp(what, "battery"))           /* the battery's % on the screen, -1 none, 101 USB power */
        got = ui.batt;
    else if (!strcmp(what, "dirty"))
        got = ui.dirty;
    else if (!strcmp(what, "store_writes"))
        got = (int)store_writes;
    else if (!strcmp(what, "usbhost"))          /* the port: 0 the computer's, 1 a host, 2 a device running */
        got = plat_usb_host_state();
    else if (!strncmp(what, "firepad", 7))       /* pad N's colour on the Fire, r << 16 | g << 8 | b */
        got = (int)fire_rgb[atoi(what + 7) & 63];
    else if (!strncmp(what, "firelit", 7))       /* 1: pad N lit */
        got = fire_rgb[atoi(what + 7) & 63] != 0;
    else if (!strncmp(what, "fireled", 7))       /* the LED of button / CC N (hex) */
        got = fire_led[strtoul(what + 7, 0, 16) & 127];
    else if (!strncmp(what, "lpled", 5))         /* a Launchpad's note N (decimal): its velocity, 0 off */
        got = lp_got[atoi(what + 5) & 127];
    else if (!strncmp(what, "lpg", 3))           /* ... its green, 0-3 */
        got = lp_got[atoi(what + 3) & 127] >> 4 & 3;
    else if (!strncmp(what, "lpr", 3))           /* ... its red, 0-3 */
        got = lp_got[atoi(what + 3) & 127] & 3;
    else if (!strcmp(what, "firesysex"))
        got = (int)fire_sysex_count;
    else if (!strcmp(what, "midi_out"))
        got = (int)midi_out_count;
    else if (!strcmp(what, "playing"))
        got = ne_seq()->playing;
    else if (!strcmp(what, "rumble"))
        got = rumble_editing();
    else if (!strcmp(what, "gen"))               /* the track playing Gen, -1 none */
        got = ne_gen_track();
    else if (!strcmp(what, "glevel"))            /* ...its level now, x 1000 */
        got = ne_gen_track() < 0 ? 0 : (int)(ne_track_level[ne_gen_track()] * 1000.0f);
    else if (!strcmp(what, "fresh")) {           /* 1: the screen as the bands left it is what a whole redraw draws */
        static uint16_t was[240 * 240];
        int whole = !ui.list && !mixer_open && !diagnostics_open;
        if (whole)
            draw_main();                             /* (the bands brought up to this ms, as a frame would) */
        memcpy(was, fb, sizeof fb);
        if (whole) {
            ui.sig[1] = 0;                           /* (not the grid's: every band drawn) */
            draw_main();
        }
        got = !memcmp(was, fb, sizeof fb);
    } else if (!strcmp(what, "blits"))           /* the blits since the last look */
        got = (int)blits, blits = 0;
    else if (!strcmp(what, "track"))
        got = ui.track;
    else if (!strcmp(what, "bar"))               /* the bar the keys show */
        got = shown_bar();
    else if (!strcmp(what, "lock"))
        got = ui.bar_lock;
    else if (!strcmp(what, "live"))
        got = ui.live;
    else if (!strcmp(what, "alen"))              /* the acid line */
        got = ac->length;
    else if (!strcmp(what, "anotes")) {
        int s;
        for (got = 0, s = 0; s < ac->length; s++)
            got += ac->step[s].flags & NACID_ON;
    } else if (!strcmp(what, "alast"))
        got = ac->last;
    else if (!strncmp(what, "aflags", 6))
        got = ac->step[atoi(what + 6) % NE_ASTEPS].flags;
    else if (!strncmp(what, "anote", 5))
        got = ac->step[atoi(what + 5) % NE_ASTEPS].note;
    else if (!strncmp(what, "apar", 4))
        got = proj.a[atoi(what + 4) % A_NPARAMS];
    else if (!strcmp(what, "limited"))
        got = (int)ne_limited;
    else if (!strcmp(what, "glitches"))
        got = (int)ne_glitches;
    else if (!strcmp(what, "perf"))              /* the effects playing (NE_PF_* bits) */
        got = (int)ne_perf_on;
    else if (!strcmp(what, "repeat_max"))        /* the longest beat repeat, in sixteenths x 100 */
        got = (int)(ne_repeat_max * 100u / (uint32_t)(NE_SR * 15.0f / (float)proj.g[G_TEMPO]));
    else if (!strcmp(what, "mutates"))           /* Mutate's quarters */
        got = (int)ne_mutates;
    else if (!strcmp(what, "mutediff")) {        /* the tracks whose mute plays other than set (bits) */
        int t;
        for (got = 0, t = 0; t < NE_TRACKS; t++)
            got |= (ne_seq()->track[t].mute != proj.t[t][T_MUTE]) << t;
        got |= (ne_acid()->mute != proj.a[A_MUTE]) << NE_TRACKS;
    } else if (!strcmp(what, "scene"))
        got = ui.chance;
    else if (!strcmp(what, "bankselect"))
        got = ui.bank_select;
    else if (!strcmp(what, "bank"))              /* the bank playing (0..) */
        got = proj.bank;
    else if (!strcmp(what, "bankwait"))          /* a bank waiting for Switch's 1 (its number + 1, 0 none) */
        got = ui.bank_wait;
    else if (!strcmp(what, "aligned")) {         /* 1: every drum track on the same sixteenth of its bar as track 1 */
        int t;
        for (got = 1, t = 1; t < NE_TRACKS; t++)
            got &= ne_seq()->track[t].last % 16 == ne_seq()->track[0].last % 16;
    } else if (!strncmp(what, "last", 4))        /* last<t>: the step track t played last */
        got = ne_seq()->track[atoi(what + 4) & 3].last;
    else if (!strcmp(what, "banks")) {           /* the banks holding a project (bits) */
        int n;
        for (got = 0, n = 0; n < PROJ_BANKS; n++)
            got |= proj_bank_has(n) << n;
    } else if (!strcmp(what, "parts")) {         /* the preset slots holding a song's part */
        int n;
        for (got = 0, n = 0; n < PLAT_PRESETS; n++)
            got += plat_part_of(n) >= 0;
    } else if (!strcmp(what, "songs")) {         /* the preset slots holding a song */
        int n;
        for (got = 0, n = 0; n < PLAT_PRESETS; n++)
            got += plat_preset_used(n);
    } else if (!strcmp(what, "listfree"))        /* the list: its free slots, */
        got = ui.nfree;
    else if (!strcmp(what, "listlen"))           /* ...its places (no parts), */
        got = ui.nvis;
    else if (!strcmp(what, "copyfrom"))          /* ...the song to copy (-1: none) */
        got = ui.copy_from;
    else if (!strncmp(what, "partof", 6)) {    /* slot N: the song it is a part of (-1: none) */
        int c = plat_part_of(atoi(what + 6));
        got = c < 0 ? -1 : c / 8;
    } else if (!strcmp(what, "bankdirty"))       /* the bank sectors not saved yet (bits) */
        got = proj_bank_dirty;
    else if (!strcmp(what, "rec"))               /* REC on, and how many knobs it records now (x 10) */
        got = ui.rec + 10 * rec_n;
    else if (!strcmp(what, "lanes")) {           /* the automation lanes of the bank playing */
        int i;
        for (got = 0, i = 0; i < AUTO_LANES; i++)
            got += proj_auto[i].bars && proj_auto[i].bank == proj.bank;
    } else if (!strncmp(what, "lanebars", 8))    /* lane N's bars (any bank) */
        got = proj_auto[atoi(what + 8) % AUTO_LANES].bars;
    else if (!strcmp(what, "autodirty"))
        got = proj_auto_dirty;
    else if (!strcmp(what, "adev")) {            /* the 303's Deviance: how far its knobs are moved now, x 1000 */
        int k;
        float d = 0.0f;
        for (k = 0; k < 4; k++)
            d += ac->dv[k] < 0.0f ? -ac->dv[k] : ac->dv[k];
        got = (int)(d * 1000.0f);
    } else if (!strcmp(what, "alevel"))            /* the acid line's level now, x 1000 */
        got = (int)(ne_acid_level * 1000.0f);
    else if (!strcmp(what, "list"))              /* the preset list open: 1 save, 2 load */
        got = ui.list;
    else if (!strcmp(what, "slot"))
        got = ui.list_slot;
    else if (!strcmp(what, "preset"))
        got = proj.preset;
    else if (!strncmp(what, "step", 4))
        got = tr->step[atoi(what + 4) % NE_STEPS].on;
    else if (!strcmp(what, "velmin")) {          /* the softest of the selected track's hits (127: none) */
        int s;
        for (got = 127, s = 0; s < tr->length; s++)
            if (tr->step[s].on && tr->step[s].vel < got)
                got = tr->step[s].vel;
    } else if (!strncmp(what, "vel", 3))
        got = tr->step[atoi(what + 3) % NE_STEPS].vel;
    else if (!strncmp(what, "note", 4))
        got = tr->step[atoi(what + 4) % NE_STEPS].note;
    else if (!strcmp(what, "hits")) {            /* the selected track's hits */
        int s;
        for (got = 0, s = 0; s < tr->length; s++)
            got += tr->step[s].on;
    } else if (!strcmp(what, "len"))
        got = tr->length;
    else if (!strcmp(what, "mute"))
        got = tr->mute;
    else if (!strcmp(what, "voices"))
        got = nfm_active_voices(ne_fm());
    else if (!strcmp(what, "phrase"))            /* the global step in the 8-bar phrase, -1 stopped */
        got = phrase_step();
    else if (!strcmp(what, "ext"))
        got = ne_ext;
    else if (!strcmp(what, "bpm"))
        got = ne_bpm_x10;
    else if (!strcmp(what, "dropped"))
        got = (int)ne_dropped;
    else if (!strncmp(what, "gpar", 4))
        got = proj.g[atoi(what + 4)];
    else if (!strncmp(what, "tpar", 4))
        got = proj.t[ui.track < NE_TRACKS ? ui.track : 0][atoi(what + 4)];
    else if (!strncmp(what, "mark", 4) || !strncmp(what, "moved", 5)) {
        /* a sound's base patch: mark<t> keeps it (0), moved<t> how far it is from there now (RMS, x 1000) */
        static float kept[NE_TRACKS][NFM_PARAMS];
        int t = atoi(what + (what[1] == 'a' ? 4 : 5)) & 3, i;
        float e = 0.0f;
        for (i = 0; i < NFM_PARAMS; i++) {
            float x = ne_fm()->slot[t].p[i] - kept[t][i];
            if (what[1] == 'a')
                kept[t][i] = ne_fm()->slot[t].p[i];
            else if (i != NFM_LEVEL)
                e += x * x;
        }
        got = (int)(sqrtf(e / (float)(NFM_PARAMS - 1)) * 1000.0f);
    } else if (!strncmp(what, "patkeep", 7) || !strncmp(what, "patmoved", 8)) {
        /* a track's pattern (5: the acid line's): patkeep<t> keeps it (0), patmoved<t> 1 if it changed since */
        static uint32_t kept_pat[NE_TRACKS + 1];
        int t = atoi(what + (what[3] == 'k' ? 7 : 8)), s;
        uint32_t h = 2166136261u;
        t = t < 0 ? 0 : t > NE_TRACKS ? NE_TRACKS : t;
        if (t == NE_TRACKS) {
            for (s = 0; s < ac->length; s++)
                h = (h ^ ((uint32_t)ac->step[s].flags | (uint32_t)(uint8_t)ac->step[s].note << 8)) * 16777619u;
        } else {
            const nseq_track *x = &ne_seq()->track[t];
            for (s = 0; s < x->length; s++)
                h = (h ^ (x->step[s].on ? 1u | (uint32_t)x->step[s].vel << 1 | (uint32_t)(uint8_t)x->step[s].note << 8 : 0u)) * 16777619u;   /* (an off step's data: none) */
        }
        if (what[3] == 'k') { kept_pat[t] = h; got = 0; }
        else got = h != kept_pat[t];
    } else if (!strncmp(what, "kind", 4))
        got = ne_fm()->slot[atoi(what + 4) & 3].kind;
    else if (!strcmp(what, "dimkeys"))
        got = (int)dim_keys;
    else if (!strcmp(what, "litkeys"))
        got = (int)lit_keys;
    else if (!strcmp(what, "faintkeys"))
        got = (int)faint_keys;
    else if (!strcmp(what, "peak_db_max") || !strcmp(what, "peak_db_min")) {
        double db = 20.0 * log10(peak_out > 1e-9f ? peak_out : 1e-9f);
        int bad = what[8] == 'm' && what[9] == 'a' ? db > atof(val) : db < atof(val);
        printf("%s peak %.1f dBFS (%s %s)\n", bad ? "FAIL" : "  ok", db, what + 8, val);
        return bad;
    } else {
        printf("FAIL unknown expect %s\n", what);
        return 1;
    }
    if (val[0] == '<' || val[0] == '>') {
        int lim = (int)strtol(val + 1, 0, 0);
        if (val[0] == '<' ? got >= lim : got <= lim) {
            printf("FAIL expect %s %s, got %d\n", what, val, got);
            return 1;
        }
        printf("  ok %s == %d (%s)\n", what, got, val);
        return 0;
    }
    if (got != (int)strtol(val, 0, 0)) {
        printf("FAIL expect %s == %s, got %d\n", what, val, got);
        return 1;
    }
    printf("  ok %s == %d\n", what, got);
    return 0;
}

#ifndef OM_WEB
int main(int argc, char **argv)
{
    FILE *sc;
    char line[512], out[400];
    const char *dir = argc > 2 ? argv[2] : ".";
    int lineno = 0, fails = 0;
    if (argc < 2) {
        fprintf(stderr, "usage: n001se_host SCRIPT [OUTDIR]\n");
        return 2;
    }
    sc = fopen(argv[1], "r");
    if (!sc) {
        perror(argv[1]);
        return 2;
    }
    snprintf(out, sizeof out, "%s/midi_out.txt", dir);
    midi_log = fopen(out, "w");
    boot();
    while (fgets(line, sizeof line, sc)) {
        char cmd[32] = {0}, a[256] = {0}, b[64] = {0}, c[64] = {0};
        lineno++;
        if (line[0] == '#' || sscanf(line, "%31s %255s %63s %63s", cmd, a, b, c) < 1)
            continue;
        if (!strcmp(cmd, "wait"))
            run_ms((uint32_t)atoi(a));
        else if (!strcmp(cmd, "press") || !strcmp(cmd, "release") || !strcmp(cmd, "tap")) {
            int i = find_name(BTN_N, NB, a);
            if (i < 0) {
                printf("line %d: no button %s\n", lineno, a);
                return 2;
            }
            if (cmd[0] != 'r')
                held_btn |= 1u << i;
            if (cmd[0] == 't')
                run_ms(40);
            if (cmd[0] != 'p')
                held_btn &= ~(1u << i);
            run_ms(cmd[0] == 't' ? 40 : 2);
        } else if (!strcmp(cmd, "key") || !strcmp(cmd, "tapkey")) {
            int k = key_of(a);
            if (cmd[0] == 't') {
                held_keys |= 1u << k;
                run_ms(60);
                held_keys &= ~(1u << k);
                run_ms(30);
            } else {
                if (!strcmp(b, "down"))
                    held_keys |= 1u << k;
                else
                    held_keys &= ~(1u << k);
                run_ms(2);
            }
        } else if (!strcmp(cmd, "turn")) {
            int e = find_name(ENC_N, NE, a), n = atoi(b), s = n > 0 ? 1 : -1;
            uint32_t gap = c[0] ? (uint32_t)atoi(c) : 80u;
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            for (; n; n -= s) {
                enc_acc[e] += s;
                run_ms(gap);
            }
        } else if (!strcmp(cmd, "spin")) {
            int e = find_name(ENC_N, NE, a);
            if (e < 0) {
                printf("line %d: no encoder %s\n", lineno, a);
                return 2;
            }
            enc_acc[e] += atoi(b);
            accel_off = 1;
            run_ms(1);
            accel_off = 0;
        } else if (!strcmp(cmd, "master"))
            master = (uint32_t)atoi(a);
        else if (!strcmp(cmd, "battery"))
            batt_mv = (uint32_t)atoi(a);
        else if (!strcmp(cmd, "usbpower"))
            usb_power = (uint32_t)atoi(a);
        else if (!strcmp(cmd, "midi") || !strcmp(cmd, "jack")) {   /* by USB, or by the TRS jack (cable 15) */
            uint32_t s = (uint32_t)strtoul(a, 0, 16), d1 = (uint32_t)strtoul(b, 0, 16), d2 = (uint32_t)strtoul(c, 0, 16);
            uint32_t cin = s == 0xF2 ? 3 : s >= 0xF0 ? 0x0F : s >> 4;
            min_q[mi_w++ % MQ] = (cmd[0] == 'j' ? 0xF0u : 0u) | cin | s << 8 | d1 << 16 | d2 << 24;
        } else if (!strcmp(cmd, "usbhost")) {      /* a device on the port's hub: its name, or - none */
            host_dev = strcmp(a, "-") != 0;
            snprintf(host_name, sizeof host_name, "%s", host_dev ? a : "");
            for (char *q = host_name; *q; q++)
                if (*q == '_') *q = ' ';
        } else if (!strcmp(cmd, "fire")) {         /* a packet from it: status, data 1, data 2 (hex) */
            uint32_t s = (uint32_t)strtoul(a, 0, 16), d1 = (uint32_t)strtoul(b, 0, 16), d2 = (uint32_t)strtoul(c, 0, 16);
            host_q[host_w++ % 64u] = (s >> 4) | s << 8 | d1 << 16 | d2 << 24;
        } else if (!strcmp(cmd, "clock")) {        /* N ticks, MS apart (by USB; "jack": by the TRS jack) */
            int n = atoi(a), gap = atoi(b);
            uint32_t cable = !strcmp(c, "jack") ? 0xF0u : 0u;
            for (; n > 0; n--) {
                min_q[mi_w++ % MQ] = cable | 0x0Fu | 0xF8u << 8;
                run_ms((uint32_t)gap);
            }
        } else if (!strcmp(cmd, "wav")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            wav_open(out);
        } else if (!strcmp(cmd, "wavstop"))
            wav_close();
        else if (!strcmp(cmd, "peakreset"))
            peak_out = 0.0f;
        else if (!strcmp(cmd, "shot")) {
            snprintf(out, sizeof out, "%s/%s", dir, a);
            png_write(out);
        } else if (!strcmp(cmd, "leds")) {
            int i;
            printf("  leds: buttons");
            for (i = 0; i < NB; i++)
                if (lit_btn >> i & 1u)
                    printf(" %s", BTN_N[i]);
            printf(" | white ");
            for (i = 0; i < 16; i++)
                printf("%c", (lit_keys >> WHITE_K[i] & 1u) ? '#' : (dim_keys >> WHITE_K[i] & 1u) ? '+'
                                                    : (faint_keys >> WHITE_K[i] & 1u) ? '-' : '.');
            printf(" black ");
            for (i = 0; i < 11; i++)
                printf("%c", (lit_keys >> BLACK_K[i] & 1u) ? '#' : (dim_keys >> BLACK_K[i] & 1u) ? '+' : '.');
            printf("\n");
        } else if (!strcmp(cmd, "expect"))
            fails += expect(a, b);
        else if (!strcmp(cmd, "reboot")) {
            memset(&proj, 0, sizeof proj);
            memset(proj_bank, 0xA5, sizeof proj_bank);   /* (RAM after a power cycle: anything) */
            proj_bank_dirty = 0;
            memset(proj_auto, 0xA5, sizeof proj_auto);
            boot();
        } else if (!strcmp(cmd, "echo"))
            printf("%s", line + 5);
        else {
            printf("line %d: unknown command %s\n", lineno, cmd);
            return 2;
        }
    }
    wav_close();
    if (midi_log)
        fclose(midi_log);
    printf("host: %u ms simulated, %u blits, render %.1f%% of real time (host CPU)%s\n", now_ms, blits,
           render_budget_ns_total > 0 ? 100.0 * render_ns_total / render_budget_ns_total : 0.0,
           fails ? ", EXPECTATIONS FAILED" : "");
    return fails ? 1 : 0;
}
#endif /* OM_WEB */

void plat_audio_diag_read(plat_audio_diag *d)
{
    memset(d, 0, sizeof *d);
    d->render_now = d->render_avg = cpu_pct;
    d->ready = host_audio.written - host_audio.read;
    d->slots = WILD_AHEAD;
    d->underruns = host_audio.underruns;
    d->recoveries = host_audio.recoveries;
    /* Hardware-only memory and interrupt timing remain unavailable on host. */
}
