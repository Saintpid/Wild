/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "n001se.h"

static nfm_engine e;
static int32_t pcm[128];

static unsigned live_tracks(int *count)
{
    unsigned mask = 0;
    *count = 0;
    for (int i = 0; i < NFM_VOICES; ++i) {
        const nfm_voice *v = &e.voice[i];
        if (v->slot >= 0 && !v->fading) {
            mask |= 1u << v->slot;
            ++*count;
        }
    }
    return mask;
}

static void pressure(void)
{
    int latest[4], live;
    nfm_init(&e, NE_SR, 42);
    e.priority_slot = 0;
    assert(nfm_capacity(&e) == 6);
    for (int t = 0; t < 4; ++t) nfm_set_choke(&e, t, 0);
    assert(nfm_capacity(&e) == 8);
    e.clock = 0xfffffffbu;
    for (int i = 0; i < 8; ++i) {
        int t = i % 4;
        latest[t] = nfm_trigger(&e, t, 1, 0);
        e.voice[latest[t]].peak = 1.0f;
    }
    assert(live_tracks(&live)==15 && live==8);
    /* Very quiet fresh hits stay. An older quiet layer yields first. */
    e.voice[1].peak = 0.00001f;
    e.voice[latest[3]].peak = 0;
    assert(nfm_trigger(&e, 2, 1, 0) == 1);
    assert(e.tails_reused==1);
    latest[2] = 1;
    nfm_limit(&e, 4);
    assert(live_tracks(&live)==15 && live==4);
    for (int t = 0; t < 4; ++t) assert(!e.voice[latest[t]].fading);
    /* Repeated triggers while old hits are still in their short guard fade. */
    for (int i = 0; i < 64; ++i) {
        int t = i % 4;
        int v = nfm_trigger(&e, t, 1, 0);
        assert(e.voice[v].slot == t && live_tracks(&live)==15 && live==4);
    }
    float l[64],r[64];
    for (int i=0;i<16;++i) nfm_render(&e,l,r,64);
    assert(nfm_active_voices(&e)<=4);
    nfm_limit(&e,8);
    for (int i=0;i<32;++i) nfm_trigger(&e,0,1,0);
    assert(live_tracks(&live)==15 && live==8);
    for (int t=1;t<4;++t) nfm_trigger(&e,t,1,0);
    assert(live_tracks(&live)==15 && live==8);
}

static void release_test(void)
{
    float l[32], r[32], rev[32], dly[32], dl[32], dr[32];
    nfm_init(&e,NE_SR,11);
    nfm_set_choke(&e,1,0);
    for (int i=0;i<8;i++) nfm_trigger(&e,1,1,0);
    /* Force one specific tail to be reused, then isolate its ramp. */
    e.voice[0].peak = 0.0f;
    e.voice[0].last_out = 0.5f;
    e.voice[0].gain_l = 0.25f;
    e.voice[0].gain_r = 0.75f;
    e.voice[0].send_rev = 0.5f;
    e.voice[0].send_dly = 0.25f;
    assert(nfm_trigger(&e,2,1,0)==0);
    assert(e.releasing==2);
    for(int i=0;i<8;i++) e.voice[i].slot=-1;
    e.master=1.0f;
    e.direct=2; e.dir_l=dl; e.dir_r=dr;
    for(int offset=0;offset<32;) {
        int n=offset?25:7;
        nfm_render_bus(&e,l,r,rev,dly,n);
        for(int i=0;i<n;++i) {
            float a=(float)(31-offset-i)/32.0f;
            assert(l[i]==0 && r[i]==0);
            assert(dl[i]==a*0.125f && dr[i]==a*0.375f);
            assert(rev[i]==a*0.125f && dly[i]==a*0.0625f);
        }
        offset+=n;
    }
    assert(!e.releasing);
    e.dir_l = e.dir_r = NULL;
}

static void ride(int on)
{
    ne_init();
    ne_new_sound(2,NFM_KIND_RIDE);
    ne_set(G_OVERLAP,on<<2);
    ne_tset(2,T_MOD,NFM_MOD_CHORUS);
    ne_tset(2,T_MODCHANCE,100);
    ne_tset(2,T_MODAMT,100);
    for (int i=0;i<3;i++) {
        ne_hit(2,127,0);
        for (int b=0;b<48;b++) ne_render(pcm,64,4096);
    }
    assert(nfm_active_voices(ne_fm())==(on?3:1));
    ne_panic();
    for (int b=0;b<32;b++) ne_render(pcm,64,4096);
    assert(!nfm_active_voices(ne_fm()));
}

static void sequencer(int overlap,int max)
{
    ne_init();
    ne_set(G_OVERLAP,overlap);
    ne_set(G_TEMPO,180); ne_set(G_POLY,max); ne_set(G_MUTATE,0);
    ne_set(G_CHAOS,0); ne_set(G_SWING,0); ne_set(G_LOOSE,0);
    for(int t=0;t<4;t++) {
        ne_tset(t,T_BARS,1); ne_tset(t,T_EVOLVE,0); ne_tset(t,T_MUTE,0);
        ne_tset(t,T_ATTACK,100);
        for(int s=0;s<16;s++) ne_step(t,s,1,127-t*5,0);
    }
    ne_play(1);
    const nseq *seq=ne_seq();
    const nfm_engine *fm=ne_fm();
    uint32_t steps=0;
    for (int b=0;b<16000 && steps<256;++b) {
        if (b%800==0) ne_voices((b/800)%2?4:8);
        uint32_t start=fm->clock;
        ne_render(pcm,64,4096);
        if(seq->steps==steps) continue;
        ++steps;
        assert(seq->steps==steps && fm->clock-start==(unsigned)max);
        unsigned fresh=0;
        for(int i=0;i<NFM_VOICES;++i) {
            const nfm_voice *v=&fm->voice[i];
            if (v->slot>=0 && !v->fading && v->age>=start) fresh |= 1u<<v->slot;
        }
        assert(fresh==(1u<<max)-1u);
    }
    assert(steps==256 && seq->capped==steps*(4-max) && !ne_dropped);
}

int main(void)
{
    pressure(); release_test();
    ride(0); ride(1);
    sequencer(0,4); sequencer(15,4); sequencer(4,4); sequencer(15,3);
    puts("Overlap: Ride, guard transitions, tail selection, wrapped ages, all attacks and Max hits OK");
}
