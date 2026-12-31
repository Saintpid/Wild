/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Copyright (C) 2026 Adrien Tibi (Recursive Field Instruments)
 * Ported from Melodee; source revisions and MPL permission: see NOTICE.
 * Taken for Wild from felucca-bsp 9baba54 (tests/usb_host_test.c, MPL-2.0 as the file): its SIE and device model and
 * its USB-MIDI host tests, run against Wild's usb.c with FELUCCA_USB_HOST (no audio, console or mass storage; the
 * device descriptors and the audio are Wild's own tests). Changes for Wild marked "(Wild)". */
/* USB MIDI host (chip/usb_host.c, usb_host_desc.h): the production code against a model of the SIE and of
 * what hangs on the cable. The model answers EP0 requests the way a keyboard, a hub and a mass-storage stick do,
 * so this tests the enumeration order, the hub handling, the packet filter and the fault paths. With
 * FELUCCA_USB_HOST_MSC the stick speaks bulk-only transport too (a CBW on bulk OUT, its data and CSW on bulk IN, over a
 * small disk image), with stalls, a slow device and a cable pulled. It does not test the controller: the register
 * sequences come from the AC79 SDK's USB0 host code and need a bench. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fm1_usb.h"

/* ------------------------------------------------------- the devices --- */
enum { KBD, HUB, STICK, HID, SYN, LP, NDEV };   /* (Wild) LP: Novation's first Launchpad, plain MIDI bytes */   /* SYN: a second MIDI device (the two-device tests) */
/* a device the host does not run: the stick, unless the host takes sticks (FELUCCA_USB_HOST_MSC), then a HID keyboard */
#if FELUCCA_USB_HOST_MSC
#define UNSUP HID
#else
#define UNSUP STICK
#endif
typedef struct {
    uint8_t addr, cfg, alt, present, in_default;
    uint8_t cls, mps0;
    const uint8_t *cfgd;
    uint16_t cfglen;
    uint8_t ports;                      /* hub: downstream devices by port (1-based), 0 = empty */
    uint8_t port_dev[8], port_pow[8], port_en[8], port_chg[8];
    uint32_t seen_set_cfg, seen_set_if, seen_probe;
    uint16_t vid, pid;                  /* (Wild) 0: 1209:0001 */
} dev_t_;
static dev_t_ dev[NDEV];
static uint8_t kbd_cfg[128], stick_cfg[64], hub_cfg[32], syn_cfg[328];
static uint16_t kbd_cfg_len;
static int root;                        /* the device on the root port, -1 none */
static uint8_t str_on;                  /* the devices answer string requests (the keyboard has a product string) */
static const char *str_product = "Test Keys 25";
static uint32_t str_reads;              /* the keyboard's product string read */
static dev_t_ *dflt;                    /* the device answering at address 0 */

static uint16_t build_kbd_cfg(uint8_t *d, int with_out)
{
    static const uint8_t body[] = {
        9, 4, 0, 0, 0, 1, 1, 0, 0,                      /* IF0 audio control */
        9, 0x24, 1, 0, 1, 9, 0, 1, 1,
        9, 4, 1, 0, 2, 1, 3, 0, 0,                      /* IF1 MIDI streaming, two endpoints */
        7, 0x24, 1, 0, 1, 0x41, 0,
        6, 0x24, 2, 1, 1, 0,
        9, 0x24, 3, 1, 3, 1, 2, 1, 0,
        9, 5, 0x02, 2, 64, 0, 0, 0, 0,                  /* OUT first, as many devices list it */
        5, 0x25, 1, 1, 1,
        9, 5, 0x81, 2, 64, 0, 0, 0, 0,                  /* EP1 IN bulk */
        5, 0x25, 1, 1, 3,
    };
    uint16_t n = 9u + sizeof body;
    static const uint8_t head[9] = {9, 2, 0, 0, 2, 1, 0, 0x80, 50};
    memcpy(d, head, 9);
    memcpy(d + 9, body, sizeof body);
    if (!with_out) {
        memmove(d + 58, d + 72, n - 72u);              /* remove OUT and its class-specific descriptor */
        n -= 14;
        d[31] = 1;
    }
    d[2] = (uint8_t)n;
    d[3] = (uint8_t)(n >> 8);
    return n;
}

/* the synth's configuration as long as the Digitone II's full-speed audio one (dn2-wishes usb-fs-audio.md: 0x148 B, UAC2
 * first, its MIDI interface last): an audio control interface, an audio streaming one with 233 bytes of class
 * descriptors, then the keyboard's MIDI interface; the MIDI endpoints end past byte 320 */
static void build_syn_cfg(void)
{
    static const uint8_t ac[] = {9, 4, 0, 0, 0, 1, 1, 0x20, 0, 9, 0x24, 1, 0, 2, 9, 0, 1, 0, 9, 4, 2, 0, 0, 1, 2, 0x20, 0};
    uint32_t n = 9u;
    memcpy(syn_cfg, kbd_cfg, 9);
    memcpy(syn_cfg + n, ac, sizeof ac), n += sizeof ac;
    memset(syn_cfg + n, 0, 233), syn_cfg[n] = 233, syn_cfg[n + 1] = 0x24, n += 233;
    memcpy(syn_cfg + n, kbd_cfg + 27, (size_t)kbd_cfg_len - 27u), n += kbd_cfg_len - 27u;   /* (the keyboard's IF1 on) */
    assert(n == sizeof syn_cfg);
    syn_cfg[2] = (uint8_t)n, syn_cfg[3] = (uint8_t)(n >> 8), syn_cfg[4] = 3;
}

static void devices_init(void)
{
    static const uint8_t stick[] = {9, 2, 32, 0, 1, 1, 0, 0x80, 50, 9, 4, 0, 0, 2, 8, 6, 0x50, 0,
                                    7, 5, 0x81, 2, 64, 0, 0, 7, 5, 0x02, 2, 64, 0, 0};
    static const uint8_t hub[] = {9, 2, 25, 0, 1, 1, 0, 0xE0, 50, 9, 4, 0, 0, 1, 9, 0, 0, 0,
                                  7, 5, 0x81, 3, 1, 0, 12};
    static const uint8_t hid[] = {9, 2, 25, 0, 1, 1, 0, 0x80, 50, 9, 4, 0, 0, 1, 3, 1, 1, 0,
                                  7, 5, 0x81, 3, 8, 0, 10};
    memset(dev, 0, sizeof dev);
    kbd_cfg_len = build_kbd_cfg(kbd_cfg, 1);
    memcpy(stick_cfg, stick, sizeof stick);
    memcpy(hub_cfg, hub, sizeof hub);
    dev[KBD] = (dev_t_){.present = 1, .cls = 0, .mps0 = 64, .cfgd = kbd_cfg, .cfglen = kbd_cfg_len};
    dev[HUB] = (dev_t_){.present = 1, .cls = 9, .mps0 = 64, .cfgd = hub_cfg, .cfglen = 25, .ports = 4};
    dev[STICK] = (dev_t_){.present = 1, .cls = 0, .mps0 = 8, .cfgd = stick_cfg, .cfglen = 32};
    dev[HID] = (dev_t_){.present = 1, .cls = 0, .mps0 = 8, .cfgd = hid, .cfglen = 25};
    build_syn_cfg();
    dev[SYN] = (dev_t_){.present = 1, .cls = 0, .mps0 = 64, .cfgd = syn_cfg, .cfglen = sizeof syn_cfg};
    {   /* (Wild) the Launchpad: one vendor interface, interrupt IN and OUT of 8 bytes */
        static const uint8_t lp[] = {9, 2, 32, 0, 1, 1, 0, 0x80, 50, 9, 4, 0, 0, 2, 0xFF, 0, 0, 0,
                                     7, 5, 0x81, 3, 8, 0, 10, 7, 5, 0x02, 3, 8, 0, 10};
        dev[LP] = (dev_t_){.present = 1, .cls = 0, .mps0 = 8, .cfgd = lp, .cfglen = 32, .vid = 0x1235, .pid = 0x000E};
    }
    root = -1;
    dflt = 0;
}

/* --------------------------------------------------- the SIE and bus --- */
static uint8_t regs[8][32], common[16], index_reg, rsp[512];
static uint32_t rsp_len, rsp_pos, ep_cnt[5];
static void *ep_radr[5];
static void *ep_tadr[5];
/* the device's cache RAM, modelled: aligned, but out of the USB DMA's reach (uh_dma_ok); EP1 must never be given it */
static uint8_t cram[1024] __attribute__((aligned(4)));
static uint32_t cram_dma;
#define IN_CRAM(p) ((uintptr_t)(p) >= (uintptr_t)cram && (uintptr_t)(p) < (uintptr_t)cram + sizeof cram)
#define UH_DMA_RAM(a) (!IN_CRAM(a))
static uint32_t USB_CON0, line_state;
static uint8_t bus_dead;                /* nothing answers (cable pulled) */
static uint8_t ep0_timeout;             /* SETUP stays busy until the driver's deadline */
static uint32_t slow_until;              /* nothing answers before this many root resets (a device slow after a reset) */
static uint32_t addr_until;              /* SET_ADDRESS unanswered before this many root resets (an OXI ONE) */
static uint32_t frames_after;            /* no frames go out until root resets pass this (the FM-1's first reset) */
static uint32_t slow_port, slow_port_until;   /* the device on hub port slow_port answers nothing before this many port resets */
static uint8_t devctl_ls;               /* the device is low speed */
static uint32_t ctl_requests, setup_requests, rx_toggle_clears;
static uint32_t tx_toggle_clears, off_count;
static uint32_t root_resets, host_attaches, port_resets[8];
static uint32_t wire[512], wire_n;
static dev_t_ *pend_dev;
static uint8_t pend_addr;
static uint8_t rx_q[8][64];
static uint8_t rx_n[8];
static uint32_t rx_head, rx_tail;
static uint8_t syn_q[8][64], syn_n[8];  /* the synth's IN packets (two devices) */
static uint32_t syn_head, syn_tail;
static uint8_t check_faddr;             /* two devices: FADDR never changes with a transaction outstanding */
static uint8_t tx_faddr[3];             /* the address an OUT went to (EP1, EP2) */
static uint32_t nak_timeouts;           /* the model's bulk NAK limits reached */

static dev_t_ *by_addr(uint8_t a)
{
    int i;
    if (a == 0)
        return dflt;
    for (i = 0; i < NDEV; i++)
        if (dev[i].present && dev[i].addr == a && !dev[i].in_default)
            return &dev[i];
    return 0;
}

static void bus_reset(void)
{
    int i;
    root_resets++;
    for (i = 0; i < NDEV; i++) {
        dev[i].addr = 0;
        dev[i].cfg = 0;
        memset(dev[i].port_pow, 0, sizeof dev[i].port_pow);
        memset(dev[i].port_en, 0, sizeof dev[i].port_en);
        memset(dev[i].port_chg, 0, sizeof dev[i].port_chg);
    }
    dflt = root >= 0 ? &dev[root] : 0;
}

static int hub_port_dev(dev_t_ *h, uint32_t port)
{
    return port >= 1 && port <= h->ports ? (int)h->port_dev[port] - 1 : -1;
}

#if FELUCCA_USB_HOST_MSC
/* ------------------------------------------------ the stick's transport --- */
/* Bulk-only transport over a disk of BOT_BLOCKS blocks: a CBW arrives on bulk OUT; READ(10), READ CAPACITY(10) and
 * INQUIRY answer on bulk IN, WRITE(10) takes its blocks on bulk OUT, TEST UNIT READY has no data; each ends with a CSW.
 * An unknown command with data in stalls bulk IN (the host clears the halt, then reads a failed CSW). bot_delay: IN
 * requests NAKed before the data comes (a stick fetching from its flash). bot_stall_in: the next IN stalls. */
#define BOT_BLOCKS 64u
static uint8_t bot_img[BOT_BLOCKS * 512u];
static uint8_t bot_data[512 * 4];                       /* a command's IN data (READ(10) reads from bot_img instead) */
static const uint8_t *bot_src;
static uint8_t *bot_dst;                                /* WRITE(10): where its OUT data goes */
static uint32_t bot_len, bot_pos, bot_out_left, bot_tag, bot_status, bot_residue;
static uint8_t bot_phase;                               /* 0 waiting for a CBW, 1 IN data, 2 OUT data, 3 the CSW */
static uint8_t bot_csw[13];
static uint32_t bot_cmds, bot_resets, bot_clears, bot_delay, bot_delay_set, bot_in_pkts;
static uint8_t bot_stall_in, bot_halted_in, bot_halted_out, bot_bad_tag;

static int bot_live(void) { return by_addr(common[0]) == &dev[STICK] && dev[STICK].cfg == 1; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void bot_csw_make(void)
{
    uint32_t t = bot_bad_tag ? bot_tag + 1u : bot_tag;
    bot_bad_tag = 0;
    memcpy(bot_csw, "USBS", 4);
    bot_csw[4] = (uint8_t)t, bot_csw[5] = (uint8_t)(t >> 8), bot_csw[6] = (uint8_t)(t >> 16), bot_csw[7] = (uint8_t)(t >> 24);
    bot_csw[8] = (uint8_t)bot_residue, bot_csw[9] = (uint8_t)(bot_residue >> 8);
    bot_csw[10] = bot_csw[11] = 0;
    bot_csw[12] = (uint8_t)bot_status;
    bot_phase = 3;
    bot_src = bot_csw;
    bot_len = 13;
    bot_pos = 0;
}

static void bot_cbw(const uint8_t *b, uint32_t n)
{
    uint32_t want, lba, k;
    const uint8_t *cb = b + 15;
    assert(n == 31 && !memcmp(b, "USBC", 4));
    bot_cmds++;
    bot_tag = (uint32_t)b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16 | (uint32_t)b[7] << 24;
    want = (uint32_t)b[8] | (uint32_t)b[9] << 8 | (uint32_t)b[10] << 16 | (uint32_t)b[11] << 24;
    bot_status = bot_residue = 0;
    bot_pos = 0;
    bot_delay = bot_delay_set;
    switch (cb[0]) {
    case 0x28:                                          /* READ(10) */
    case 0x2A:                                          /* WRITE(10) */
        lba = be32(cb + 2);
        k = (uint32_t)cb[7] << 8 | cb[8];
        assert(want == k * 512u && (cb[0] == 0x28) == !!(b[12] & 0x80u));
        if (lba + k > BOT_BLOCKS) {
            bot_status = 1;
            bot_residue = want;
            if (cb[0] == 0x28) {                        /* none of the data: bulk IN halted, then a failed CSW */
                bot_halted_in = 1;
                bot_csw_make();
                return;
            }
        }
        if (cb[0] == 0x28) {
            bot_src = bot_img + lba * 512u;
            bot_len = want;
            bot_phase = want ? 1 : 3;
        } else {
            bot_dst = bot_status ? 0 : bot_img + lba * 512u;
            bot_out_left = want;
            bot_phase = 2;
        }
        if (!want)
            bot_csw_make();
        return;
    case 0x25:                                          /* READ CAPACITY(10) */
        memset(bot_data, 0, 8);
        bot_data[3] = BOT_BLOCKS - 1u;
        bot_data[6] = 2;                                /* 512-byte blocks */
        bot_src = bot_data;
        bot_len = want < 8u ? want : 8u;
        bot_residue = want - bot_len;
        bot_phase = 1;
        return;
    case 0x12:                                          /* INQUIRY */
        memset(bot_data, 0, 36);
        bot_data[4] = 31;
        memcpy(bot_data + 8, "TEST    STICK           1.00", 28);
        bot_src = bot_data;
        bot_len = want < 36u ? want : 36u;
        bot_residue = want - bot_len;
        bot_phase = 1;
        return;
    case 0x00:                                          /* TEST UNIT READY */
        bot_csw_make();
        return;
    }
    bot_status = 1;                                     /* not a command this stick knows */
    bot_residue = want;
    if (want && (b[12] & 0x80u))
        bot_halted_in = 1;                              /* the data the host wants: none, the endpoint halted */
    bot_csw_make();
}

static void bot_out(const uint8_t *b, uint32_t n)       /* a bulk OUT packet, ACKed */
{
    if (bot_phase == 2) {
        assert(n <= bot_out_left);
        if (bot_dst)
            memcpy(bot_dst, b, n), bot_dst += n;
        bot_out_left -= n;
        if (!bot_out_left)
            bot_csw_make();
        return;
    }
    bot_cbw(b, n);
}

static void bot_in(void)                                /* an IN request pending on EP1: the next packet, if any */
{
    uint32_t n;
    if (regs[1][20] & 1u || !(regs[1][20] & 0x20u))
        return;
    if (bus_dead) {
        regs[1][20] = 0x04;
        return;
    }
    if (bot_halted_in || bot_stall_in) {
        bot_stall_in = 0;
        bot_halted_in = 1;
        regs[1][20] = 0x40;                             /* RxStall */
        return;
    }
    if (bot_phase != 1 && bot_phase != 3)
        return;                                         /* nothing owed: NAK */
    if (bot_delay) {
        bot_delay--;
        return;
    }
    n = bot_len - bot_pos > 64u ? 64u : bot_len - bot_pos;
    assert(ep_radr[1]);
    memcpy(ep_radr[1], bot_src + bot_pos, n);
    if (n == 64u)
        memset((uint8_t *)ep_radr[1] + n, 0xDB, 4);     /* (the controller's DMA writes 4 bytes past a full packet) */
    bot_pos += n;
    bot_in_pkts++;
    regs[1][22] = (uint8_t)n;
    regs[1][23] = 0;
    regs[1][20] = 1;
    if (bot_pos >= bot_len) {
        if (bot_phase == 1)
            bot_csw_make();
        else
            bot_phase = 0;
    }
}

static void bot_reset_req(void) { bot_resets++; bot_phase = 0; }
static void bot_clear(uint16_t ep)
{
    bot_clears++;
    if (ep & 0x80u)
        bot_halted_in = 0;
    else
        bot_halted_out = 0;
}
#endif

/* a SETUP packet to `d`: fill rsp, return 1 if answered, 0 if stalled */
/* 0: d is the slow device behind its hub port and that port has not been reset often enough yet */
static int answer_slow_port(const dev_t_ *d)
{
    return !slow_port || dev[HUB].port_dev[slow_port] != (uint8_t)(d - dev + 1) || port_resets[slow_port] >= slow_port_until;
}

static int answer(dev_t_ *d, const uint8_t *s)
{
    uint8_t rt = s[0], rq = s[1];
    uint16_t val = (uint16_t)(s[2] | s[3] << 8), idx = (uint16_t)(s[4] | s[5] << 8), len = (uint16_t)(s[6] | s[7] << 8);
    uint32_t n = 0;
    rsp_len = rsp_pos = 0;
    ctl_requests++;
    if (rt == 0x80 && rq == 6 && (val >> 8) == 1) {
        d->seen_probe++;
        uint8_t dd[18] = {18, 1, 0x00, 0x02, d->cls, 0, 0, d->mps0, 0x09, 0x12, 1, 0, 0, 1, 1, 2, 0, 1};
        if (d->vid) {                                   /* (Wild) */
            dd[8] = (uint8_t)d->vid, dd[9] = (uint8_t)(d->vid >> 8);
            dd[10] = (uint8_t)d->pid, dd[11] = (uint8_t)(d->pid >> 8);
        }
        memcpy(rsp, dd, 18);
        n = 18;
    } else if (rt == 0x80 && rq == 6 && (val >> 8) == 2) {
        memcpy(rsp, d->cfgd, d->cfglen);
        n = d->cfglen;
    } else if (rt == 0x80 && rq == 6 && (val >> 8) == 3 && str_on) {   /* strings: languages, then iProduct (2) */
        uint32_t i;
        if ((val & 0xFFu) == 0) {
            static const uint8_t langs[4] = {4, 3, 0x09, 0x04};
            memcpy(rsp, langs, 4);
            n = 4;
        } else if ((val & 0xFFu) == 2 && idx == 0x0409 && (d == &dev[KBD] || d == &dev[SYN])) {
            const char *str = d == &dev[SYN] ? "Test Synth" : str_product;
            for (i = 0; str[i]; i++) {
                rsp[2 + 2 * i] = (uint8_t)str[i];
                rsp[3 + 2 * i] = str[i] == '\x01' ? 0x20 : 0;   /* (\x01: a non-ASCII character, U+2001) */
            }
            rsp[0] = (uint8_t)(2 + 2 * i);
            rsp[1] = 3;
            n = rsp[0];
            str_reads++;
        } else {
            return 0;
        }
#if FELUCCA_USB_HOST_MSC
    } else if (rt == 0x21 && rq == 0xFF && d == &dev[STICK]) {   /* BULK-ONLY MASS STORAGE RESET */
        bot_reset_req();
    } else if (rt == 0x02 && rq == 1 && val == 0 && d == &dev[STICK]) {   /* CLEAR_FEATURE(ENDPOINT_HALT) */
        bot_clear(idx);
#endif
    } else if (rt == 0xA0 && rq == 6 && val == 0x2900 && d->ports) {
        uint8_t hd[9] = {9, 0x29, d->ports, 0, 0, 10, 0, 0, 0xFF};
        memcpy(rsp, hd, 9);
        n = 9;
    } else if (rt == 0x00 && rq == 5) {
        pend_dev = d;                                   /* takes effect after the status stage */
        pend_addr = (uint8_t)val;
    } else if (rt == 0x00 && rq == 9) {
        d->cfg = (uint8_t)val;
        d->seen_set_cfg++;
    } else if (rt == 0x01 && rq == 11) {
        d->alt = (uint8_t)val;
        d->seen_set_if++;
    } else if (rt == 0x23 && rq == 3 && d->ports) {
        int c = hub_port_dev(d, idx);
        if (val == 8) {
            if (!d->port_pow[idx] && c >= 0)
                d->port_chg[idx] |= 1u;                 /* powered with a device on it: C_PORT_CONNECTION */
            d->port_pow[idx] = 1;
        }
        if (val == 4 && d->port_pow[idx]) {
            port_resets[idx]++;
            d->port_en[idx] = 1;
            d->port_chg[idx] |= 0x10;
            if (c >= 0) {
                dev[c].addr = 0;
                dev[c].in_default = 1;
                dflt = &dev[c];
            }
        }
    } else if (rt == 0x23 && rq == 1 && d->ports) {
        if (val == 16)
            d->port_chg[idx] &= (uint8_t)~1u;
        if (val == 20)
            d->port_chg[idx] &= (uint8_t)~0x10u;
    } else if (rt == 0xA3 && rq == 0 && d->ports) {
        int c = hub_port_dev(d, idx);
        uint32_t st = (c >= 0 && d->port_pow[idx] ? 1u : 0u) | (d->port_en[idx] ? 2u : 0u) | 0x100u;
        rsp[0] = (uint8_t)st;
        rsp[1] = (uint8_t)(st >> 8);
        rsp[2] = d->port_chg[idx];
        rsp[3] = 0;
        n = 4;
    } else {
        return 0;
    }
    rsp_len = n < len ? n : len;
    return 1;
}

static void deliver_rx_ep(uint32_t ep)   /* an IN request is pending on EP1 / EP2 and the addressed device has something */
{
    dev_t_ *d;
    uint8_t (*q)[64], *qn;
    uint32_t *head, *tail;
    if (regs[ep][20] & 1u || !(regs[ep][20] & 0x20u))
        return;
    if (bus_dead) {
        regs[ep][20] = 0x04;
        return;
    }
    d = by_addr(common[0]);
#if FELUCCA_USB_HOST_MSC
    if (ep == 1 && bot_live()) {
        bot_in();
        return;
    }
#endif
    if (d == &dev[KBD] || d == &dev[LP]) {           /* ((Wild) the Launchpad: the same queue) */
        q = rx_q; qn = rx_n; head = &rx_head; tail = &rx_tail;
    } else if (d == &dev[SYN]) {
        q = syn_q; qn = syn_n; head = &syn_head; tail = &syn_tail;
    } else {
        return;
    }
    if (*head == *tail) {
        if ((regs[ep][26] >> 4) == 2u && regs[ep][27]) {   /* bulk with a NAK limit: the request ends (ReqPkt stays) */
            regs[ep][20] = 0x28;
            nak_timeouts++;
        }
        return;
    }
    assert(ep_radr[ep]);                                /* the host code gave the endpoint its buffer */
    memcpy(ep_radr[ep], q[*tail % 8], qn[*tail % 8]);
    regs[ep][22] = qn[*tail % 8];
    regs[ep][23] = 0;
    (*tail)++;
    regs[ep][20] = 1;
}
static void deliver_rx(void) { deliver_rx_ep(1); }

static int csr0_rx_kept;                                /* EP0 as the device's: writing 0 clears SentStall only */
static void mock_write(uint32_t r, uint32_t v)
{
    if (r == 14) {
        index_reg = (uint8_t)v;
    } else if (csr0_rx_kept && index_reg == 0 && r == 17 && !v) {
        regs[0][17] &= 1u;                              /* the device's SentStall cleared: RxPktRdy stays */
    } else if (r == 1 && (v & 8u)) {                    /* POWER: bus reset */
        bus_reset();
        common[r] = (uint8_t)v;
    } else if (r < 16) {
        if (r == 0 && check_faddr && v != common[0]) {   /* nothing outstanding on either MIDI endpoint */
            uint32_t k;
            for (k = 1; k <= 2u; k++)
                assert(!(regs[k][17] & 1u) && ((regs[k][20] & 0x21u) != 0x20u));
        }
        common[r] = (uint8_t)v;
    } else if (index_reg == 0 && r == 17 && ep_radr[0]) { /* EP0 CSR, host (the host code gave EP0 its buffer) */
        dev_t_ *d = by_addr(common[0]);
        if (v == 0x0A) {
            setup_requests++;
            uint8_t s[8];
            memcpy(s, ep_radr[0], 8);
            if (ep0_timeout)
                regs[0][17] = 2;
            else if (bus_dead || !d || root_resets < slow_until || (s[1] == 5u && root_resets < addr_until) ||
                     !answer_slow_port(d) || !answer(d, s))
                regs[0][17] = 0x10;                     /* no answer */
            else
                regs[0][17] = 0;
        } else if (v == 0x20) {
            uint32_t mps = d && d->mps0 ? d->mps0 : 8u, n = rsp_len - rsp_pos;
            if (n > mps)
                n = mps;
            memcpy(ep_radr[0], rsp + rsp_pos, n);
            rsp_pos += n;
            regs[0][22] = (uint8_t)n;
            regs[0][17] = 1;
        } else if (v == 0x60) {
            regs[0][22] = 0;
            regs[0][17] = bus_dead || !d ? 0x10 : 1;
            if (pend_dev) {
                pend_dev->addr = pend_addr;
                pend_dev->in_default = 0;
                if (pend_dev == dflt)
                    dflt = 0;
                pend_dev = 0;
            }
        } else if (v == 0x42) {
            regs[0][17] = bus_dead || !d ? 0x10 : 0;
        } else {
            regs[0][17] = (uint8_t)v;
        }
    } else if ((index_reg == 1 || index_reg == 2) && r == 17) {
        if (v & 0x40u) tx_toggle_clears++;
        if (v & 1u) tx_faddr[index_reg] = common[0];
#if FELUCCA_USB_HOST_MSC
        if (index_reg == 1 && (v & 1u) && bot_live()) {   /* a bulk OUT packet to the stick: taken at once */
            if (bus_dead) {
                regs[1][17] = 3u;                       /* nobody ACKs it */
                return;
            }
            if (bot_halted_out) {
                regs[1][17] = 0x20u;                    /* RxStall */
                return;
            }
            bot_out(ep_tadr[1], ep_cnt[1]);
            regs[1][17] = 0;
            return;
        }
#endif
        regs[index_reg][17] = v & 1u ? 3u : 0u;       /* TXPKTRDY/FIFONotEmpty until an explicit ACK */
    } else if ((index_reg == 1 || index_reg == 2) && r == 20) {
        if (v == 0x20) {
            regs[index_reg][20] = 0x20;
            deliver_rx_ep(index_reg);
        } else if (v == 0x10) {
            regs[index_reg][20] &= (uint8_t)~1u;
        } else if (v == 0x80) {
            rx_toggle_clears++;                         /* ClrDataTog with nothing else */
            regs[index_reg][20] = 0;
        } else {
            regs[index_reg][20] = (uint8_t)v;
        }
    } else {
        regs[index_reg][r] = (uint8_t)v;
    }
}
static uint8_t last_read;
static void mock_rd(uint32_t r) { last_read = (uint8_t)r; }
static void deliver_rx(void);
static uint32_t mock_dt(void)
{
    uint32_t r = last_read;
#if FELUCCA_USB_HOST_MSC
    if (index_reg == 1 && r == 20 && bot_live())
        deliver_rx();                                   /* (the stick answers a request the host is still making) */
#endif
    if (r == 15)
        return devctl_ls ? 0x20u : 0x40u;
    if (r == 12 || r == 13) {                           /* FRAME1, FRAME2: on by one a read once frames go out */
        static uint32_t frame_n;
        return root_resets > frames_after && r == 12 ? (uint8_t)++frame_n : 0u;
    }
    return r < 16 ? common[r] : regs[index_reg][r];
}
static void mock_enable(uint32_t eps) { (void)eps; }
static void mock_txbuf(uint32_t ep, void *p) { cram_dma += IN_CRAM(p); ep_tadr[ep] = p; }
static void mock_rxbuf(uint32_t ep, void *p) { cram_dma += IN_CRAM(p); ep_radr[ep] = p; }
static void mock_send(uint32_t ep, void *p, uint32_t n) { cram_dma += IN_CRAM(p); ep_tadr[ep] = p; ep_cnt[ep] = n; }
static void mock_ep0_send(void *p, uint32_t n) { mock_send(0, p, n); }
static void mock_ep0_buf(void *p) { ep_radr[0] = p; }
static void mock_nop(void) {}
static void mock_off(void) { off_count++; USB_CON0 = 0; }
static void mock_attach(void *p) { (void)p; }
static void mock_host_attach(void *p) { host_attaches++; ep_radr[0] = p; USB_CON0 = 0x25; }
static uint32_t mock_one(void) { return 1; }
static uint32_t mock_zero(void) { return 0; }
static uint32_t mock_line(void) { return line_state; }
static void fm1_delay_ms(uint32_t ms) { (void)ms; }

#define fm1_usb_ep_enable mock_enable
#define fm1_usb_ep_txbuf mock_txbuf
#define fm1_usb_ep_rxbuf mock_rxbuf
#define fm1_usb_ep_send mock_send
#define fm1_usb_ep0_send mock_ep0_send
#define fm1_usb_ep0_buf mock_ep0_buf
#define fm1_usb_ep4_rxbuf(p) mock_rxbuf(4, p)
#define fm1_usb_ep4_send(p, n) mock_send(4, p, n)
#define fm1_usb_rx_sync mock_nop
#define fm1_usb_sie_on mock_one
#define fm1_usb_sie_done mock_one
#define fm1_usb_sie_wr_start mock_write
#define fm1_usb_sie_rd_start mock_rd
#define fm1_usb_sie_data mock_dt
#define fm1_usb_reset mock_nop
#define fm1_usb_off mock_off
#define fm1_usb_attach mock_attach
#define fm1_usb_host_attach mock_host_attach
#define fm1_usb_line mock_line
#define fm1_usb_sof_take mock_zero
static uint8_t isr_in_waits;            /* two devices: TIMER5 runs while the main loop waits (uh_hold) */
static void test_isr_tick(void);
#define fm1_wdt_feed() (fm1_ms++, isr_in_waits ? test_isr_tick() : (void)0)   /* the host code's waits run on this clock */
#define RING_PUBLISH() ((void)0)
#ifndef TEST_UAC
#define TEST_UAC 0
#endif
#ifndef TEST_HOST
#define TEST_HOST 1
#endif
#ifndef TEST_CDC
#define TEST_CDC 1
#endif
#ifndef TEST_48K
#define TEST_48K 0
#endif
#ifndef TEST_OUT
#define TEST_OUT TEST_UAC
#endif
#define FELUCCA_UAC TEST_UAC
#define FELUCCA_CDC TEST_CDC
#define FELUCCA_OTA 0
#define FELUCCA_USB_HOST TEST_HOST
#define FELUCCA_UAC_48K TEST_48K
static uint64_t pace_t, pace_tick_num = 1u, pace_tick_den = 2500u;   /* test_uac_pace's time and crystal */
static uint32_t pace_clock(void) { return (uint32_t)(pace_t * pace_tick_num / pace_tick_den); }
#define FELUCCA_UAC_CLOCK() pace_clock()
#define FELUCCA_UAC_OUT TEST_OUT
#define HALF_FRAMES 128u
static volatile uint32_t render_peak;
static volatile uint8_t render_busy;
static uint8_t sx_seen[8];                              /* FELUCCA_SYSEX_BYTE: the bytes the hook saw */
static uint32_t sx_seen_n;
#define FELUCCA_SYSEX_BYTE(b) (sx_seen_n < sizeof sx_seen ? (void)(sx_seen[sx_seen_n++] = (b)) : (void)0)
#ifdef TEST_SERIAL
const char *test_serial_fn(void) { return "0123456789ABCDEF"; }   /* FELUCCA_USB_SERIAL_FN: this device's serial number */
#define FELUCCA_USB_SERIAL_FN test_serial_fn
#endif
static uint32_t irq_save(void) { return 0; }           /* (the firmware's fm1_flash_access.h: nothing to hold off here) */
static void irq_restore(uint32_t f) { (void)f; }
#define FELUCCA_USB_HOST_NAME 1                         /* (Wild) as the firmware builds it */
static volatile uint32_t fm1_ms;                        /* (Wild) main.c's */
static uint8_t midi_in_overflow;                        /* (Wild) Wild's ring has no overflow count */
#include "usb.c"
#if FELUCCA_USB_HOST
/* ---------------------------------------------------------- the tests --- */
static void connect(int which)
{
    devices_init();
    root = which;
    bus_dead = devctl_ls = ep0_timeout = 0;
    slow_until = addr_until = frames_after = 0;
    memset(common, 0, sizeof common);
    memset(regs, 0, sizeof regs);
    dflt = 0;
    rx_head = rx_tail = 0;
    syn_head = syn_tail = 0;
    check_faddr = isr_in_waits = 0;
    nak_timeouts = 0;
    mi_r = mi_w = 0;
    mo_r = mo_w = 0;
    wire_n = 0;
    root_resets = host_attaches = 0;
    memset(port_resets, 0, sizeof port_resets);
    midi_in_overflow = 0;
    if (which == HUB) {
        dev[HUB].port_dev[1] = UNSUP + 1;               /* port 1: a device the host does not run, port 3: the keyboard */
        dev[HUB].port_dev[3] = KBD + 1;
    }
    line_state = 2;
    uh_d[0].pkts = uh_d[0].events = 0;
}

static void host_on(void)
{
    usb_host_switch(1);
    usb_host_task(fm1_ms);
    assert(uh.on && uh.msg == UH_MSG_ON && !usb.up);
    uh.msg = 0;
}

static int enumerate(void)                              /* the main loop until run or give-up */
{
    int k;
    for (k = 0; k < 400 && !uh.run; k++) {
        fm1_ms += 20;
        usb_host_task(fm1_ms);
    }
    return uh.run;
}

static void push_packet(uint32_t pkt)
{
    uint8_t *q = rx_q[rx_head % 8];
    q[0] = (uint8_t)pkt;
    q[1] = (uint8_t)(pkt >> 8);
    q[2] = (uint8_t)(pkt >> 16);
    q[3] = (uint8_t)(pkt >> 24);
    rx_n[rx_head % 8] = 4;
    rx_head++;
}

static void push_bytes(const uint8_t *b, uint8_t n)  /* (Wild) a plain-bytes device's packet */
{
    memcpy(rx_q[rx_head % 8], b, n);
    rx_n[rx_head % 8] = n;
    rx_head++;
}

static void poll_n(int n)
{
    while (n--) {
        usb_poll();
        deliver_rx();
    }
}

static void test_parse(void)
{
    uh_midi_t m;
    uint8_t cut[128];
    assert(uh_parse_midi(kbd_cfg, kbd_cfg_len, &m));
    assert(m.found && m.cfg == 1 && m.iface == 1 && m.alt == 0 && m.in_ep == 1 && m.in_type == 2 &&
           m.in_mps == 64 && m.out_ep == 2);
    assert(!uh_parse_midi(stick_cfg, 32, &m) && !m.found);
    assert(!uh_parse_midi(hub_cfg, 25, &m));
    memcpy(cut, kbd_cfg, kbd_cfg_len);
    assert(uh_parse_midi(cut, 76, &m) && m.out_ep && !m.in_ep); /* OUT remains usable when IN is truncated */
    assert(uh_parse_midi(cut, kbd_cfg_len, &m));
    cut[72] = 0;                                            /* a zero-length descriptor ends the walk safely */
    assert(uh_parse_midi(cut, kbd_cfg_len, &m) && m.out_ep && !m.in_ep);
    assert(uh_midi_ok(0x643C9009u) == 0x643C9009u);        /* note on ch0 */
    assert(uh_midi_ok(0x643C9019u) == 0x643C9009u);        /* cable 1 is dropped */
    assert(uh_midi_ok(0x0000F80Fu) == 0x0000F80Fu);        /* clock */
    assert(uh_midi_ok(0x0000F70Fu) == 0 && uh_midi_ok(0x4F7DF004u) == 0);   /* SysEx, other realtime */
    assert(uh_midi_ok(0x643C8009u) == 0);                  /* CIN does not match status */
    assert(uh_midi_ok(0x003CC00Cu) == 0x003CC00Cu);        /* program change */
    assert(uh_midi_ok(0x64BC9009u) == 0 && uh_midi_ok(0xE43C9009u) == 0);   /* data bytes with bit 7 */
    puts("USB host: descriptor walk and packet filter: OK");
}

static void test_keyboard(int via_hub)
{
    connect(via_hub ? HUB : KBD);
    host_on();
    assert(enumerate());
    assert(uh.run && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;
    assert(dev[KBD].cfg == 1 && dev[KBD].addr == uh_d[0].dev && dev[KBD].addr != 0);
    if (via_hub) {
        assert(dev[HUB].cfg == 1 && dev[HUB].addr == 1);
        assert(dev[UNSUP].addr != 0 && dev[UNSUP].addr != dev[KBD].addr);   /* port 1's device: addressed, passed over */
        assert(dev[KBD].addr == 4);                    /* stable address per hub port */
    } else {
        assert(dev[KBD].addr == 1);
    }
    assert(common[0] == dev[KBD].addr);                 /* FADDR is the keyboard's for the endpoint */
    assert(regs[1][26] == (2 << 4 | 1));                /* RXTYPE: bulk, endpoint 1 */
    assert(regs[1][19] == 0xFF);

    /* events: note on, SysEx (dropped), clock, note on from cable 1 */
    push_packet(0x643C9009u);                           /* cin 9: 90 3C 64 */
    push_packet(0x4F7DF004u);                           /* SysEx start: dropped */
    push_packet(0x0000F80Fu);                           /* clock */
    push_packet(0x7F409119u);                           /* cable 1 note on ch1 */
    poll_n(8);
    assert(mi_w - mi_r == 3);
    assert(midi_in_q[mi_r % MQ] == 0x643C9009u);
    assert(midi_in_q[(mi_r + 1) % MQ] == 0x0000F80Fu);
    assert(midi_in_q[(mi_r + 2) % MQ] == 0x7F409109u);  /* the cable bits are gone */
    assert(uh_d[0].pkts == 4 && uh_d[0].events == 3);

    /* a full ring holds the packet back instead of overflowing */
    mi_r = mi_w = 0;
    mi_w = MQ - 10u;                                    /* fewer than EP1_ROOM free */
    mi_r = 0;
    push_packet(0x643C9009u);
    poll_n(4);
    assert(mi_w == MQ - 10u && !midi_in_overflow);
    mi_r = mi_w;                                        /* the main loop drained it */
    poll_n(2);
    assert(mi_w == mi_r + 1u);
    mi_r = mi_w;

    /* the cable goes: errors, then a fault the main loop recovers from */
    bus_dead = 1;
    line_state = 0;
    rx_toggle_clears = 0;
    poll_n(40);
    assert(!uh.run && uh.fault);
    assert(rx_toggle_clears == 0);                      /* errors never reset the data toggle */
    fm1_ms += 20;
    usb_host_task(fm1_ms);
    assert(!uh.fault && !uh.run && uh.msg == UH_MSG_LOST);
    uh.msg = 0;
    for (int k = 0; k < 100; k++) {                     /* nothing attached: nothing happens */
        fm1_ms += 20;
        usb_host_task(fm1_ms);
    }
    assert(!uh.run && uh.msg == 0);

    /* plugged in again */
    bus_dead = 0;
    bus_reset();
    line_state = 2;
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;

    /* back to a device: the host leaves the port */
    usb_host_switch(0);
    usb_host_task(fm1_ms);
    assert(!uh.on && !uh.run && uh.msg == UH_MSG_OFF);
    uh.msg = 0;
    usb.up = 0;
    usb_retry(fm1_ms + 5000u);                          /* usb_start again as a device */
    assert(usb.up);
    usb.up = 0;
    printf("USB host: keyboard %s: enumeration, events, ring back-pressure, unplug, replug, back to device: OK\n",
           via_hub ? "behind a hub" : "direct");
}

#if FELUCCA_USB_HOST_RAW
static void test_raw(void)
{
    uint32_t p = 0;
    connect(KBD);
    host_on();
    assert(enumerate());
    uh.msg = 0;
    mi_r = mi_w = 0;
    assert(!usb_host_rx(&p));                           /* off by default: nothing waits */

    /* raw: every packet as it came (SysEx, cable 1), CIN 0 padding left out, none to the MIDI input ring */
    usb_host_raw(1);
    push_packet(0x4F7DF004u);                           /* SysEx start on cable 0 */
    push_packet(0x00000000u);                           /* CIN 0: padding */
    push_packet(0x7F409119u);                           /* a note on cable 1 */
    push_packet(0x643C9009u);                           /* a note on cable 0 */
    poll_n(8);
    assert(mi_w == mi_r);
    assert(usb_host_rx(&p) && p == 0x4F7DF004u);
    assert(usb_host_rx(&p) && p == 0x7F409119u);        /* the cable bits stay */
    assert(usb_host_rx(&p) && p == 0x643C9009u);
    assert(!usb_host_rx(&p));

    /* a ring with less than 16 free holds the packet in the endpoint; the reader makes room, the packet arrives */
    uh_d[0].raw_r = 0;
    uh_d[0].raw_w = UH_RAW_N - 10u;
    push_packet(0x643C9009u);
    poll_n(4);
    assert(uh_d[0].raw_w == UH_RAW_N - 10u);
    uh_d[0].raw_r = uh_d[0].raw_w;
    poll_n(2);
    assert(uh_d[0].raw_w == uh_d[0].raw_r + 1u);
    uh_d[0].raw_r = uh_d[0].raw_w;

    /* off again: what waits is dropped, the MIDI input as before */
    push_packet(0x643C9009u);
    poll_n(2);
    usb_host_raw(0);
    assert(!usb_host_rx(&p));
    push_packet(0x643C9009u);
    poll_n(4);
    assert(mi_w == mi_r + 1u && midi_in_q[mi_r % MQ] == 0x643C9009u);
    mi_r = mi_w;

    usb_host_switch(0);
    usb_host_task(fm1_ms);
    assert(!uh.on && !uh.run);
    uh.msg = 0;
    usb.up = 0;
    usb_retry(fm1_ms + 5000u);
    assert(usb.up);
    usb.up = 0;
    puts("USB host: raw input: every packet, padding left out, back-pressure, off again: OK");
}
#endif

static void test_no_midi(void)
{
    connect(UNSUP);
    host_on();
    assert(!enumerate());
    assert(uh.msg == UH_MSG_NOMIDI);                    /* said once, then quiet */
    assert(root_resets == 1 && host_attaches == 1 && dev[UNSUP].seen_probe == 1);
    uh.msg = 0;
    {
        int k;
        for (k = 0; k < 400; k++) {
            fm1_ms += 20;
            usb_host_task(fm1_ms);
        }
    }
    assert(uh.msg == 0 && !uh.run);
    assert(root_resets == 1 && host_attaches == 1 && dev[UNSUP].seen_probe == 1);
    /* A real root unplug rearms detection, even after an unsupported device. */
    line_state = 0;
    for (int k = 0; k < 5; k++) { fm1_ms += 20; usb_host_task(fm1_ms); }
    root = KBD; line_state = 2;
    assert(enumerate() && uh.msg == UH_MSG_MIDI && root_resets == 2);
    usb_host_switch(0);
    usb_host_task(fm1_ms);
    uh.msg = 0;

    connect(KBD);
    devctl_ls = 1;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_LOW);
    assert(!root_resets && host_attaches == 1);
    uh.msg = 0;
    for (int k = 0; k < 600; k++) {                     /* 12 s with the device still attached: said once */
        fm1_ms += 20;
        usb_host_task(fm1_ms);
    }
    assert(uh.msg == 0 && !uh.run);
    assert(!root_resets && host_attaches == 1);
    usb_host_switch(0);
    usb_host_task(fm1_ms);
    uh.msg = 0;
    puts("USB host: a device the host does not run, a low-speed device: reported, no endpoint started: OK");
}

/* Idle hub polls may use EP0, but must never reset/reconfigure devices or enter any timed waits. */
static void idle_hub(int ticks)
{
    uint32_t resets = root_resets, attaches = host_attaches, probes = dev[UNSUP].seen_probe;
    uint32_t configs = dev[HUB].seen_set_cfg;
    uint32_t ports[8];
    memcpy(ports, port_resets, sizeof ports);
    while (ticks--) {
        fm1_ms += 20;
        uint32_t now = fm1_ms;
        usb_host_task(now);
        assert(fm1_ms == now && !uh.run && !uh.msg);
    }
    assert(root_resets == resets && host_attaches == attaches && dev[UNSUP].seen_probe == probes);
    assert(!memcmp(ports, port_resets, sizeof ports));
    assert(dev[HUB].cfg == 1 && dev[HUB].seen_set_cfg == configs);
}

static void test_idle_hub(int with_stick)
{
    connect(HUB);
    dev[HUB].port_dev[3] = 0;
    if (!with_stick) dev[HUB].port_dev[1] = 0;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    assert(root_resets == 1 && host_attaches == 1);
    assert(dev[UNSUP].seen_probe == (uint32_t)with_stick);
    uh.msg = 0;
    idle_hub(3000);                                    /* one minute: no reset, power-good or reset waits */

    /* An unsupported downstream attachment is tried once, and its change is acknowledged. */
    dev[HUB].port_dev[1] = UNSUP + 1;
    dev[HUB].port_chg[1] |= 1;
    uint32_t probes = dev[UNSUP].seen_probe;
    assert(!enumerate() && dev[UNSUP].seen_probe == probes + 1 && !dev[HUB].port_chg[1]);
    idle_hub(600);
    dev[HUB].port_dev[1] = 0;
    dev[HUB].port_en[1] = 0;
    dev[HUB].port_chg[1] |= 1;                         /* disconnects are acknowledged without port reset */
    idle_hub(100);
    assert(!dev[HUB].port_chg[1]);

    /* An idle MIDI hot-plug resets only its port, preserving the powered hub and the stick. */
    uint32_t stick_resets = port_resets[1];
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_chg[3] |= 1;
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    assert(root_resets == 1 && host_attaches == 1 && port_resets[1] == stick_resets);
    assert(dev[KBD].addr == 4 && port_resets[3] == 1 && !dev[HUB].port_chg[3]);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    printf("USB host: idle hub %s: no repeated resets/waits, downstream hot-plug: OK\n",
           with_stick ? "with a device it does not run" : "empty");
}

/* behind a hub: the keyboard on port 2 answers nothing until its port's third reset (the Digitone II behind a powered hub,
 * 2026-12-04: one 20 ms recovery and no second try left it unseen): found, its port reset three times */
static void test_slow_hub_device(void)
{
    uint32_t r0;
    connect(HUB);
    dev[HUB].port_dev[1] = 0;
    dev[HUB].port_dev[2] = KBD + 1;
    r0 = port_resets[2];
    slow_port = 2, slow_port_until = r0 + 3u;
    host_on();
    assert(enumerate() && uh_d[0].run && port_resets[2] == r0 + 3u);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    slow_port = slow_port_until = 0;
    dev[HUB].port_dev[2] = 0;
    printf("USB host: a device behind a hub answering after its port's third reset: found: OK\n");
}

/* a device that answers nothing until the third reset (its recovery 400 ms: an Elektron Digitone II, NO MIDI 1 -1 before):
 * enumerated, the resets stopped there */
static void test_slow_device(void)
{
    test_slow_hub_device();
    connect(KBD);
    slow_until = 3;
    host_on();
    int e = enumerate();
    assert(e && uh.msg == UH_MSG_MIDI && root_resets == 3);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    slow_until = 0;
    printf("USB host: a device answering after the third root reset (400 ms): found: OK\n");
}

/* an OXI ONE: its device descriptor answered, then not SET_ADDRESS until a reset: reset, asked again, found */
static void test_addr_after_reset(void)
{
    connect(KBD);
    addr_until = 2;
    host_on();
    int e = enumerate();
    assert(e && uh.msg == UH_MSG_MIDI && root_resets == 2 && dev[KBD].addr == 1);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    printf("USB host: a device answering SET_ADDRESS only after a reset: reset, found: OK\n");
}

/* no frames after the first root reset (seen on the FM-1, flutter's tests): nothing asked, reset again, found */
static void test_no_frames(void)
{
    connect(KBD);
    frames_after = 1;
    host_on();
    int e = enumerate();
    assert(e && uh.msg == UH_MSG_MIDI && root_resets == 2);   /* (asked after the first, it would answer there) */
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    printf("USB host: no frames after the first reset: reset again before asking, found: OK\n");
}

static void test_failed_probe(void)
{
    connect(-1);                                      /* a powered line with nothing answering EP0 */
    ep0_timeout = 1;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    uh.msg = 0;
    uint32_t requests = setup_requests;
    for (int k = 0; k < 3000; k++) {
        fm1_ms += 20;
        uint32_t now = fm1_ms;
        usb_host_task(now);
        assert(fm1_ms == now && !uh.run && !uh.msg);
    }
    assert(root_resets == UH_ROOT_TRIES && host_attaches == 1 && setup_requests == requests);   /* (reset again, longer: uh_connect) */
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;

    connect(HUB);
    memset(dev[HUB].port_dev, 0, sizeof dev[HUB].port_dev);
    host_on(); assert(!enumerate()); uh.msg = 0;
    ep0_timeout = 1;                                  /* configured hub stops answering without line drop */
    for (int k = 0; k < 30; k++) { fm1_ms += 20; usb_host_task(fm1_ms); }
    assert(!uh.hub_addr && root_resets == 1);
    requests = setup_requests;
    idle_hub(600);
    assert(setup_requests == requests);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    puts("USB host: failed EP0 probe and unresponsive idle hub wait for unplug/replug: OK");
}

static void test_hub_synth_unplug(void)
{
    static const uint8_t synth[] = {9,2,25,0,1,1,0,0x80,50, 9,4,1,0,1,1,3,0,0, 7,5,2,2,8,0,0};
    connect(HUB);
    memcpy(kbd_cfg, synth, sizeof synth);
    dev[KBD].cfglen = sizeof synth;
    host_on(); assert(enumerate() && !uh_d[0].in_ep && uh_d[0].out_mps);
    assert(midi_out_try(0x643c9009u)); usb_poll();
    dev[HUB].port_dev[3] = 0;
    dev[HUB].port_en[3] = 0;
    dev[HUB].port_chg[3] |= 1;
    dev[KBD].present = 0;
    /* OUT errors while the root hub remains on the line. */
    for (uint32_t k = 0; k < UH_MAX_ERRORS; k++) { regs[1][17] = 4; usb_poll(); }
    assert(uh.fault && !uh.run && line_state == 2);
    usb_host_task(fm1_ms); assert(!uh.fault && uh.msg == UH_MSG_LOST && mo_r == mo_w);
    uh.msg = 0;
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    uh.msg = 0;
    assert(root_resets == 2 && host_attaches == 2);
    idle_hub(3000);
    dev[KBD].present = 1;
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_chg[3] |= 1;
    assert(enumerate() && !uh_d[0].in_ep && uh_d[0].out_mps && uh.msg == UH_MSG_MIDI);
    assert(root_resets == 2 && host_attaches == 2 && dev[KBD].addr == 4);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    puts("USB host: unplugged OUT-only synth leaves hub idle without retry resets; replug works: OK");
}

#if FELUCCA_USB_HOST_NAME
/* the product string (usb_host_name): read once at enumeration, direct and behind the hub; cut, folded to ASCII;
 * a device without strings, or with no iProduct, connects all the same with no name; gone with the session */
static void test_name(void)
{
    static char longname[48];
    uint32_t reads;
    connect(KBD);
    str_on = 1;
    str_product = "Test Keys 25  ";
    host_on(); assert(enumerate() && !strcmp(usb_host_name(), "Test Keys 25") && str_reads == 1);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    assert(!strcmp(usb_host_name(), ""));
    connect(HUB);
    str_on = 1;
    memset(longname, 'K', 40);
    longname[3] = '\x01';
    longname[40] = 0;
    str_product = longname;
    reads = str_reads;
    host_on(); assert(enumerate() && strlen(usb_host_name()) == UH_NAME_MAX && usb_host_name()[3] == '?' &&
                      usb_host_name()[4] == 'K' && str_reads == reads + 1u);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    connect(KBD);
    str_on = 0;                                         /* the strings stall */
    host_on(); assert(enumerate() && !strcmp(usb_host_name(), "") && uh.msg == UH_MSG_MIDI);
    usb_host_switch(0); usb_host_task(fm1_ms); uh.msg = 0;
    str_product = "Test Keys 25";
    puts("USB host: the device's product string (direct, behind a hub, cut, ASCII; none: connected): OK");
}
#endif

static void ack_tx(void)
{
    const uint8_t *p = ep_tadr[1];
    assert(regs[1][17] & 1u);
    assert(ep_cnt[1] && ep_cnt[1] <= uh_d[0].out_mps && !(ep_cnt[1] & 3u));
    for (uint32_t i = 0; i < ep_cnt[1]; i += 4u) {
        assert(wire_n < sizeof wire / sizeof wire[0]);
        wire[wire_n++] = (uint32_t)p[i] | (uint32_t)p[i+1] << 8 | (uint32_t)p[i+2] << 16 | (uint32_t)p[i+3] << 24;
    }
    regs[1][17] = 0;                                   /* ACK empties the FIFO and clears TXPKTRDY */
}

/* (Wild) Novation's first Launchpad (1235:000E): plain MIDI bytes both ways, running status and messages split
 * over packets made whole; a vendor interface with another id stays unrun */
static void test_launchpad(void)
{
    static const uint8_t a[] = {0x90, 0x00, 0x7F, 0x10, 0x7F, 0xF8}, b[] = {0xB0, 0x68}, c[] = {0x7F, 0xF0, 0x01, 0xF7};
    const uint8_t *o;
    uint32_t p = 0;
    connect(LP);
    host_on();
    assert(enumerate() && uh_d[0].bytes && uh_d[0].out_mps == 8);
    uh.msg = 0;
    usb_host_raw(1);
    push_bytes(a, sizeof a);
    push_bytes(b, sizeof b);
    push_bytes(c, sizeof c);
    poll_n(12);
    assert(usb_host_rx(&p) && p == 0x7F009009u);
    assert(usb_host_rx(&p) && p == 0x7F109009u);        /* running status */
    assert(usb_host_rx(&p) && p == 0x0000F80Fu);
    assert(usb_host_rx(&p) && p == 0x7F68B00Bu);        /* across two packets */
    assert(!usb_host_rx(&p));                           /* (its SysEx: dropped) */
    usb_host_raw(0);
    /* out: the bytes, as many whole messages as 8 bytes hold */
    assert(midi_out_try(0x7C219009u) && midi_out_try(0x3368B00Bu) && midi_out_try(0x0F229009u));
    usb_poll();
    o = ep_tadr[1];
    assert(ep_cnt[1] == 6 && uh_d[0].tx_count == 2);
    assert(o[0] == 0x90 && o[1] == 0x21 && o[2] == 0x7C && o[3] == 0xB0 && o[4] == 0x68 && o[5] == 0x33);
    regs[1][17] = 0;
    usb_poll();
    o = ep_tadr[1];
    assert(ep_cnt[1] == 3 && o[0] == 0x90 && o[1] == 0x22 && o[2] == 0x0F);
    regs[1][17] = 0;
    usb_poll();
    assert(mo_r == mo_w);
    usb_host_switch(0);
    usb_host_task(fm1_ms);
    uh.msg = 0;
    /* another id: not run */
    connect(LP);
    dev[LP].pid = 0x0020;
    host_on();
    assert(!enumerate());
    usb_host_switch(0);
    usb_host_task(fm1_ms);
    uh.msg = 0;
    puts("USB host: a Launchpad's plain MIDI bytes, in and out; another id not run: OK");
}

static void recover_host(void)
{
    usb_host_task(fm1_ms);
    assert(!uh.run && !uh.fault && midi_usb_lost && mo_r == mo_w);
    midi_usb_lost = 0;                                 /* the production audio ISR consumes this */
    assert(enumerate());
}

static void test_host_output(int via_hub)
{
    connect(via_hub ? HUB : KBD);
    host_on(); assert(enumerate());
    assert(usb_midi_out_ready() && !usb.config);
    line_state = 0; usb_poll(); assert(uh.run);        /* an EOP sample is not an unplug */
    line_state = 2; usb_poll(); assert(uh.run && !uh.line_idle);
    assert(regs[1][24] == 0x22 && regs[1][25] == 0 && regs[1][18] == 0x20);
    uint32_t first = mo_r, toggles = tx_toggle_clears;
    for (uint32_t i = 0; i < MQ; i++)
        assert(midi_out_try(0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    assert(!midi_out_try(0x003c8008u));               /* full: releases remain CPU0's responsibility */
    usb_poll();
    assert(uh_d[0].tx_count == 16 && mo_r == first && ep_cnt[1] == 64);
    uint8_t pending[64]; memcpy(pending, ep_tadr[1], 64);
    push_packet(0x643c9009u); poll_n(8);                /* input continues while output is busy */
    assert(mi_w == 1 && mo_r == first && !memcmp(pending, ep_tadr[1], 64));
    regs[1][17] = 0x80; usb_poll();                    /* NAK: retain ring and data */
    assert(mo_r == first && tx_toggle_clears == toggles);
    regs[1][17] = 0x04; usb_poll();                    /* transient bus error: same packet/toggle */
    assert(mo_r == first && !memcmp(pending, ep_tadr[1], 64) && tx_toggle_clears == toggles);
    while (mo_r != mo_w) { ack_tx(); usb_poll(); }
    assert(wire_n == MQ && !uh_d[0].tx_count);
    for (uint32_t i = 0; i < MQ; i++)
        assert(wire[i] == (0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    /* Ring wrap and short packets preserve release/controller order. */
    assert(midi_out_try(0x003c8008u)); assert(midi_out_try(0x000040bbu));
    usb_poll(); assert(ep_cnt[1] == 8 && mo_w - mo_r == 2);
    ack_tx(); usb_poll(); assert(wire[MQ] == 0x003c8008u && wire[MQ+1] == 0x000040bbu);
    /* A stall discards old queued note-ons and requests cleanup, then re-enumerates. */
    assert(midi_out_try(0x643c9009u)); usb_poll(); regs[1][17] = 0x20; usb_poll();
    assert(uh.fault && !uh.run && !midi_out_try(0x643d9009u)); recover_host();
    assert(mo_r == mo_w && !uh_d[0].tx_count);
    /* Persistent errors and an unresponsive/NAKing output have bounded recovery. */
    assert(midi_out_try(0x643c9009u)); usb_poll();
    for (uint32_t i = 0; i < UH_MAX_ERRORS; i++) { regs[1][17] = 4; usb_poll(); }
    assert(uh.fault); recover_host();
    assert(midi_out_try(0x643c9009u)); usb_poll(); fm1_ms += 500; usb_poll();
    assert(uh.fault); recover_host();
    usb_host_switch(0); usb_host_task(fm1_ms);
    assert(!uh.on && !usb_midi_out_ready());
    usb_retry(fm1_ms + 1000); usb.config = 1;
    assert(midi_out_try(0x643c9009u));               /* ordinary computer-facing output remains available */
    usb.config = usb.up = 0; mo_r = mo_w;
    printf("USB host OUT %s: duplex, ACK ownership, NAK/error retries, bounded faults, mode settings: OK\n",
           via_hub ? "behind a hub" : "direct");
}

static void test_endpoint_selection(void)
{
    uh_midi_t m;
    uint8_t d[] = {9,2,41,0,1,1,0,0x80,50,
                  9,4,2,1,1,1,3,0,0, 7,5,2,2,8,0,0,
                  9,4,2,2,1,1,3,0,0, 7,5,0x81,2,64,0,0};
    assert(uh_parse_midi(d, sizeof d, &m) && m.alt == 1 && m.out_ep == 2 && m.out_mps == 8 && !m.in_ep);
    d[14] = 0;                                        /* first alternate isn't MIDI: use second */
    assert(uh_parse_midi(d, sizeof d, &m) && m.alt == 2 && m.in_ep == 1 && !m.out_ep);
    d[32] = 2;                                        /* MIDI 2.0 protocol is not a MIDI 1.0 event stream */
    assert(!uh_parse_midi(d, sizeof d, &m));
    d[32] = 0; d[38] = 0;                             /* invalid packet size */
    assert(!uh_parse_midi(d, sizeof d, &m));
    {   /* Elektron Digitone II (1935:0134), its descriptor as read: bulk 512 on both MIDI endpoints, given to a
         * full-speed host as well (it stalls the device qualifier): used as 64 */
        static const uint8_t dn2[] = {
            0x09,0x02,0x65,0x00,0x02,0x01,0x00,0xc0,0x03, 0x09,0x04,0x00,0x00,0x00,0x01,0x01,0x00,0x00,
            0x09,0x24,0x01,0x00,0x01,0x09,0x00,0x01,0x01, 0x09,0x04,0x01,0x00,0x02,0x01,0x03,0x00,0x00,
            0x07,0x24,0x01,0x00,0x01,0x41,0x00, 0x06,0x24,0x02,0x01,0x01,0x00, 0x06,0x24,0x02,0x02,0x02,0x00,
            0x09,0x24,0x03,0x01,0x03,0x01,0x02,0x01,0x00, 0x09,0x24,0x03,0x02,0x04,0x01,0x01,0x01,0x00,
            0x09,0x05,0x01,0x02,0x00,0x02,0x00,0x00,0x00, 0x05,0x25,0x01,0x01,0x01,
            0x09,0x05,0x81,0x02,0x00,0x02,0x00,0x00,0x00, 0x05,0x25,0x01,0x01,0x03};
        assert(sizeof dn2 == 101u);
        assert(uh_parse_midi(dn2, sizeof dn2, &m) && m.iface == 1 && m.in_ep == 1 && m.in_mps == 64 && m.out_ep == 1 &&
               m.out_mps == 64);
        printf("USB host: Digitone II's high-speed bulk 512 taken as 64: OK\n");
    }
    /* A receive-only controller rejects output; an output-only synth is still enumerated. */
    connect(KBD); kbd_cfg_len = build_kbd_cfg(kbd_cfg, 0);
    host_on(); assert(enumerate() && uh_d[0].in_ep && !uh_d[0].out_mps && !midi_out_try(0x643c9009u));
    usb_host_switch(0); usb_host_task(fm1_ms);
    connect(KBD);
    kbd_cfg_len = 25; memcpy(kbd_cfg, d, 25); kbd_cfg[14] = 1;
    kbd_cfg[2] = 25;
    host_on(); assert(enumerate() && !uh_d[0].in_ep && uh_d[0].out_mps == 8 && dev[KBD].alt == 1);
    for (uint32_t i = 0; i < 3; i++) assert(midi_out_try(0x643c9009u + (i << 16)));
    usb_poll(); assert(ep_cnt[1] == 8); ack_tx(); usb_poll();
    assert(ep_cnt[1] == 4); ack_tx(); usb_poll(); assert(wire_n == 3 && mo_r == mo_w);
    line_state = 0; poll_n(16); assert(!uh.run && uh.fault); /* idle output-only unplug still detected */
    usb_host_switch(0); usb_host_task(fm1_ms);
    puts("USB host: output-only synth, input-only controller, alternate boundaries, protocol/packet validation: OK");
}

static void test_device_mode_untouched(void)
{
    /* with the host off, usb_poll is the device driver and usb_host_task does nothing */
    connect(KBD);
    uh.want = uh.on = uh.run = 0;
    usb.up = 0;
    usb_host_task(100);
    assert(!uh.on && !uh.msg);
    usb_retry(fm1_ms + 5000u);
    assert(usb.up);
    usb.up = 0;
    puts("USB host: off at boot, the device side starts as before: OK");
}

static void test_mode_lifecycle(void)
{
    connect(KBD);
    usb_start(); usb.config = 1;
    cdc.dtr = 1;
#if FELUCCA_UAC
    uac_stream(1);
#endif
#if FELUCCA_UAC_OUT
    uo_stream(1);
#endif
    uint32_t link = midi_out_link();
    host_on();
    assert(usb_host_active() && !usb_host_connected() && !cdc.dtr);
#if FELUCCA_UAC
    assert(!uac.alt);
#endif
#if FELUCCA_UAC_OUT
    assert(!uo.alt);
#endif
    assert(enumerate() && usb_host_connected() && midi_out_link() == link + 1u);
    assert(usb_host_message() == UH_MSG_MIDI && usb_host_message() == UH_MSG_NONE);
    uint32_t off = off_count;
    usb_retry(fm1_ms + 5000u);
    assert(uh.run && off_count == off && !usb.up);
    usb_detach();
    assert(!usb_host_active() && !uh.run && midi_usb_lost);
    usb_host_switch(1); usb_host_task(fm1_ms + 5000u); usb_retry(fm1_ms + 5000u);
    assert(!uh.on && !usb.up && off_count == off + 1u);
    puts("USB host: mode API, audio/CDC stop, link generation, retry exclusion and detach: OK");
}

static void test_isr_tick(void) { usb_poll(); }

int main(void)                                          /* (Wild) the MIDI devices' tests */
{
    devices_init();
    test_parse();
    test_device_mode_untouched();
    test_keyboard(0);
    test_keyboard(1);
    test_raw();
    test_launchpad();
    test_no_midi();
    test_idle_hub(0);
    test_idle_hub(1);
    test_failed_probe();
    test_slow_device();
    test_addr_after_reset();
    test_no_frames();
    test_hub_synth_unplug();
    test_host_output(0);
    test_host_output(1);
    test_endpoint_selection();
    test_name();
    test_mode_lifecycle();
    puts("USB host: all OK");
    return 0;
}
#endif
