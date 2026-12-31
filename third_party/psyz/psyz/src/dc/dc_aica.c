// SPU voices played by the AICA. A sample is decoded once from SPU RAM to
// 16-bit PCM in sound RAM; after that a voice costs the SH4 a few register
// writes, against ~3% of the CPU each in the software mixer.
// - Envelopes are still computed here (their value is what the game reads
//   back) and sent as the channel's level; the AICA's own only declicks.
// - A voice alternates between two channels, so a retriggered note starts at
//   once while the old one releases in 3 ms.
// - Reverb runs on the AICA's DSP (dc_aica_dsp.h).
// - Every sample loops, one-shots over a few zeros at their end: the chip never
//   stops a channel by itself, so its key-on bits are always what we wrote.
// - One-shots over the chip's 65535 frames are resampled to just fit.
// shortcut: noise and FM voices, their modulators, and longer loops stay in the
// software mixer; pan is in 3 dB steps and
// the reverb input is mono. Two channels a voice would give exact pan.
#include <dc/g2bus.h>
#include <dc/sound/sound.h>
#include <dc/sound/sfxmgr.h>
#include <dc/spu.h>
#include <arch/timer.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <psyz.h>
#include <psyz/spu.h>
#include "../psyz/spu_voice.h"
#include "dc_aica.h"
#include "dc_aica_dsp.h"

#define AICA_REG(ofs) (0xA0700000u + (ofs))
#define CH_REG(ch, ofs) AICA_REG((unsigned)(ch) * 0x80 + (ofs))
#define KYONEX 0x8000
#define KYONB 0x4000
#define LPCTL 0x0200
#define TAIL_FRAMES 16  // zeros a finished one-shot loops over
#define MAX_FRAMES 65000 // LSA and LEA are 16 bits
#define RING_BYTES 0x20000
#define LOOKAHEAD 96 // 44.1 kHz ticks: half the time between two updates

DcAicaStats dc_aica_stats;

// Decoded samples, first in first out through one block of sound RAM.
#define MAX_SAMPLES 512
typedef struct {
    unsigned key;           // start address + 1, 0: free
    unsigned loop_reg;      // the voice's repeat register, when it matters (else ~0)
    unsigned src_lo, src_hi; // SPU RAM it came from
    unsigned at, bytes;     // sound RAM
    unsigned frames, loop;  // LEA, LSA
    int loops;
    unsigned step;          // 16.16 source frames for each one stored, 1.0 but for long ones
} Sample;
static Sample samples[MAX_SAMPLES];
static unsigned cache_base, cache_size, cache_pos, next_sample;

// A sample is decoded a piece at a time, ahead of its playback: all at once it
// stopped the game for up to 9 ms at the first note, several in a battle's first
// frames. The key-on does the first piece and the audio thread the others.
#define FIRST_BLOCKS 64 // 40 ms at the SPU's rate, 10 at the highest pitch
#define NEXT_BLOCKS 192 // for all of them every 4 ms: 12 at once still get 2.5 times real time
#define MAX_JOBS 24     // a song's first notes start a dozen
typedef struct {
    int busy;
    unsigned at, end;        // sound RAM: next write, and where its block ends
    unsigned seg_addr[4], seg_first[4], segs, seg; // runs of blocks in SPU RAM
    unsigned block, blocks, loop_block;
    int loops;
    unsigned step, next, have;
    short h1, h2, first, before;
    short carry[16]; // decoded, short of a 32-byte line
} Job;
static Job jobs[MAX_JOBS];

typedef struct {
    VoiceState env; // only its envelope half is used
    unsigned at, bytes; // its sample's place: the cache must not reuse it
    unsigned length;    // SPU frames of a one-shot, 0: loops
    unsigned step;      // Sample.step
    uint64_t pos;       // frames played, 12 fractional bits
    int flip;           // which of the two channels plays
    int sounding;
    int freed;          // updates since it stopped
    unsigned ctl;       // register 0 without the key bits
    unsigned reg_pitch, reg_send, reg_pan, reg_level; // as last written
} HwVoice;
static HwVoice voice[PSYZ_SPU_NUM_VOICES];
static uint8_t channel[PSYZ_SPU_NUM_VOICES][2];
static int ready, enabled;
static uint64_t last_us;
static unsigned tick_fraction;
static uint8_t att_table[256]; // level of (1 + i/256), 1/16 octave steps

// Register writes are queued and sent together: each G2 lock masks interrupts.
static struct { uint32_t reg, val; } queue[PSYZ_SPU_NUM_VOICES * 10 + 8];
static unsigned queued;
static void put(uint32_t reg, uint32_t val) {
    queue[queued].reg = reg;
    queue[queued++].val = val;
}
static void flush(void) {
    if (!queued)
        return;
    g2_ctx_t g2 = g2_lock();
    for (unsigned i = 0; i < queued; i++) {
        if (!(i & 7))
            g2_fifo_wait();
        g2_write_32_raw(queue[i].reg, queue[i].val);
    }
    g2_unlock(g2);
    queued = 0;
}

// Attenuation in the AICA's 0.376 dB steps for a linear level, 0x8000 = 0 dB.
static unsigned attenuation(unsigned level) {
    if (level < 2)
        return 255;
    if (level >= 0x8000)
        return 0;
    unsigned shift = (unsigned)__builtin_clz(level) - 16; // 1 for 0x4000..0x7FFF
    unsigned a = shift * 16 - att_table[(level << shift >> 7) & 0xFF];
    return a > 255 ? 255 : a;
}

static unsigned volume(unsigned reg) { // as voice_vol, without its phase
    int v = reg & 0x8000 ? 0 : (short)(reg << 1);
    return (unsigned)(v < 0 ? -v : v);
}

static AicaDsp dsp_sent;
static void reverb_update(int force) {
    static SPU_RXX seen;
    static unsigned seen_on;
    const SPU_RXX* r = (const SPU_RXX*)&_spu_RXX->rxx;
    unsigned on = r->spucnt & SPU_CTRL_MASK_REVERB_MASTER_ENABLE;
    if (!force && on == seen_on && !memcmp(&seen.rev_vol, (void*)&r->rev_vol, sizeof(r->rev_vol)) &&
        !memcmp(&seen.dAPF1, &r->dAPF1, sizeof(*r) - offsetof(SPU_RXX, dAPF1)))
        return;
    memcpy(&seen, r, sizeof(seen));
    seen_on = on;
    const SpuReverb v = {
        .vLIN = {(short)r->vLIN, (short)r->vRIN}, .vIIR = (short)r->vIIR, .vWALL = (short)r->vWALL,
        .vCOMB = {(short)r->vCOMB1, (short)r->vCOMB2, (short)r->vCOMB3, (short)r->vCOMB4},
        .vAPF = {(short)r->vAPF1, (short)r->vAPF2},
        .vOUT = {on ? (short)r->rev_vol.left : 0, on ? (short)r->rev_vol.right : 0},
        .dAPF = {r->dAPF1, r->dAPF2}, .mSAME = {r->mLSAME, r->mRSAME},
        .dSAME = {r->dLSAME, r->dRSAME}, .mDIFF = {r->mLDIFF, r->mRDIFF},
        .dDIFF = {r->dLDIFF, r->dRDIFF},
        .mCOMB = {{r->mLCOMB1, r->mRCOMB1}, {r->mLCOMB2, r->mRCOMB2},
                  {r->mLCOMB3, r->mRCOMB3}, {r->mLCOMB4, r->mRCOMB4}},
        .mAPF = {{r->mLAPF1, r->mRAPF1}, {r->mLAPF2, r->mRAPF2}}};
    static AicaDsp d;
    aica_dsp_reverb(&d, &v);
    // the program never changes: only coefficients and addresses that differ
    flush();
    for (int i = 0; i < 128; i++) {
        if (force || dsp_sent.coef[i] != d.coef[i])
            put(AICA_REG(0x3000 + i * 4), d.coef[i]);
        if (i < 64 && (force || dsp_sent.madrs[i] != d.madrs[i]))
            put(AICA_REG(0x3200 + i * 4), d.madrs[i]);
        for (int k = 0; force && k < 4; k++)
            put(AICA_REG(0x3400 + i * 16 + k * 4), d.mpro[i][k]);
        flush();
    }
    dsp_sent = d;
}

// The software mixer's voices reach the DSP through its stream: left and right,
// each at half the level a centred voice sends.
// shortcut: all of the stream or nothing, so the mixer asks for it only without
// disc audio; give those voices their own stream if they ever need both.
static int stream_channel[2], stream_wet;
static uint64_t stream_dry_us; // when to stop: what is buffered still has to play
static void stream_send(int on) {
    stream_wet = on;
    for (int i = 0; i < 2; i++)
        put(CH_REG(stream_channel[i], 0x20), on ? (AICA_DSP_SEND - 2) << 4 : 0);
}
int DcAica_StreamReverb(int on) {
    if (!ready)
        return 0;
    if (on) {
        stream_dry_us = timer_us_gettime64() + 500000;
        if (!stream_wet) {
            stream_send(1);
            flush();
        }
    }
    return 1;
}

int DcAica_Init(const int stream_ch[2]) {
    memcpy(stream_channel, stream_ch, sizeof(stream_channel));
    for (int i = 0; i < 256; i++)
        att_table[i] = (uint8_t)(16.0f * log2f(1.0f + i / 256.0f) + 0.5f);
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES * 2; v++) {
        int ch = snd_sfx_chn_alloc();
        if (ch < 0)
            return 0;
        channel[v / 2][v & 1] = (uint8_t)ch;
    }
    // reverb ring first, on the 8 KiB boundary its address register may need
    uint32_t ring = snd_mem_malloc(RING_BYTES + 0x2000);
    if (!ring)
        return 0;
    ring = (ring + 0x1FFF) & ~0x1FFFu;
    static uint16_t zeros[1024] __attribute__((aligned(32)));
    for (int i = 0; i < 1024; i++)
        zeros[i] = AICA_DSP_ZERO;
    for (unsigned o = 0; o < RING_BYTES; o += sizeof(zeros))
        spu_memload_sq(ring + o, zeros, sizeof(zeros));
    // the rest, but for a little left to other users of sound RAM
    cache_size = (snd_mem_available() - 0x1000) & ~31u;
    cache_base = snd_mem_malloc(cache_size);
    if (!cache_base)
        return 0;
    put(AICA_REG(0x2804), 3u << 13 | ring >> 11); // 64 Kwords
    put(AICA_REG(0x2000), 0xF00 | 0x1F);          // EFREG0 full left
    put(AICA_REG(0x2004), 0xF00 | 0x0F);          // EFREG1 full right
    reverb_update(1);
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++)
        for (int k = 0; k < 2; k++) {
            put(CH_REG(channel[v][k], 0x10), 0x1F);            // attack at once, no decay
            put(CH_REG(channel[v][k], 0x14), 0xF << 10 | 0x1F); // no key scaling, fastest release
            put(CH_REG(channel[v][k], 0x1C), 0);
            flush();
        }
    last_us = timer_us_gettime64();
    ready = 1;
    printf("dc: aica: hardware voices, %u KB for samples, reverb at %05x\n", cache_size / 1024,
           (unsigned)ring);
    return 1;
}

static int in_use(unsigned at, unsigned bytes) {
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++)
        // a released channel still plays for 3 ms: its voice keeps the claim
        if (voice[v].bytes && at < voice[v].at + voice[v].bytes && voice[v].at < at + bytes)
            return 1;
    return 0;
}

static Sample* sample_alloc(unsigned bytes) {
    bytes = (bytes + 31) & ~31u;
    if (bytes > cache_size)
        return NULL;
    unsigned at = cache_pos;
    for (int tries = 0;; tries++) {
        if (at + bytes > cache_size)
            at = 0;
        if (!in_use(cache_base + at, bytes))
            break;
        if (tries == 2 * PSYZ_SPU_NUM_VOICES)
            return NULL;
        for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++) // past the first in the way
            if (voice[v].bytes && cache_base + at < voice[v].at + voice[v].bytes &&
                voice[v].at < cache_base + at + bytes) {
                at = voice[v].at + voice[v].bytes - cache_base;
                break;
            }
    }
    cache_pos = at + bytes;
    at += cache_base;
    for (int i = 0; i < MAX_JOBS; i++) // still decoding there, for nobody
        if (jobs[i].busy && at < jobs[i].end && jobs[i].at < at + bytes)
            jobs[i].busy = 0;
    Sample* free_slot = NULL;
    for (int i = 0; i < MAX_SAMPLES; i++) {
        Sample* s = &samples[i];
        if (s->key && at < s->at + s->bytes && s->at < at + bytes) {
            s->key = 0;
            dc_aica_stats.evicted++;
        }
        if (!s->key)
            free_slot = s;
    }
    if (!free_slot)
        free_slot = &samples[next_sample++ % MAX_SAMPLES];
    free_slot->key = 0;
    free_slot->at = at;
    free_slot->bytes = bytes;
    return free_slot;
}

static const u8* spu_block(unsigned addr, u8 wrapped[ADPCM_BLOCK_BYTES]) {
    const u8* ram = Psyz_SpuGetRam();
    if (addr <= PSYZ_SPU_RAM_SIZE - ADPCM_BLOCK_BYTES)
        return &ram[addr];
    for (int i = 0; i < ADPCM_BLOCK_BYTES; i++)
        wrapped[i] = ram[(addr + i) & (PSYZ_SPU_RAM_SIZE - 1)];
    return wrapped;
}

static void job_run(Job* j, unsigned budget) {
    static short pcm[34 * ADPCM_BLOCK_SAMPLES + 32] __attribute__((aligned(32)));
    u8 wrapped[ADPCM_BLOCK_BYTES];
    unsigned have = j->have;
    memcpy(pcm, j->carry, sizeof(j->carry));
    for (; budget && j->block < j->blocks; budget--, j->block++) {
        short block[ADPCM_BLOCK_SAMPLES];
        if (j->seg + 1 < j->segs && j->block == j->seg_first[j->seg + 1])
            j->seg++;
        unsigned addr = j->seg_addr[j->seg] + (j->block - j->seg_first[j->seg]) * ADPCM_BLOCK_BYTES;
        spu_adpcm_decode_block(spu_block(addr & (PSYZ_SPU_RAM_SIZE - 1), wrapped), &j->h1, &j->h2,
                               block, NULL);
        if (j->loops && j->block == j->loop_block)
            j->first = block[0];
        if (j->step == 0x10000) {
            memcpy(&pcm[have], block, sizeof(block));
            have += ADPCM_BLOCK_SAMPLES;
        } else { // linear, from the frame before each position to the one at it
            for (; j->next >> 16 < ADPCM_BLOCK_SAMPLES; j->next += j->step) {
                int i = (int)(j->next >> 16), a = i ? block[i - 1] : j->before;
                pcm[have++] = (short)(a + (((block[i] - a) * (int)(j->next >> 1 & 0x7FFF)) >> 15));
            }
            j->next -= ADPCM_BLOCK_SAMPLES << 16;
            j->before = block[ADPCM_BLOCK_SAMPLES - 1];
        }
        if (have >= 32 * ADPCM_BLOCK_SAMPLES) { // whole 32-byte lines, the rest stays
            unsigned lines = have & ~15u;
            spu_memload_sq(j->at, pcm, lines * 2);
            j->at += lines * 2;
            have -= lines;
            memcpy(pcm, &pcm[lines], have * 2);
        }
    }
    if (j->block == j->blocks) {
        if (j->loops)
            pcm[have++] = j->first; // what interpolation past the last frame should see
        else
            for (int i = 0; i < TAIL_FRAMES + 2; i++)
                pcm[have++] = 0;
        have += have & 1;
        j->busy = 0;
    }
    unsigned send = j->busy ? have & ~15u : have;
    if (send)
        spu_memload_sq(j->at, pcm, send * 2);
    j->at += send * 2;
    j->have = have - send;
    memcpy(j->carry, &pcm[send], sizeof(j->carry));
}

void DcAica_Decode(void) {
    unsigned busy = 0;
    for (int i = 0; i < MAX_JOBS; i++)
        busy += jobs[i].busy;
    for (int i = 0; busy && i < MAX_JOBS; i++)
        if (jobs[i].busy)
            job_run(&jobs[i], NEXT_BLOCKS / busy);
}

// The sample a voice would play from start: found, or its decoding started.
static const Sample* sample_get(unsigned start, unsigned loop_reg) {
    for (int i = 0; i < MAX_SAMPLES; i++)
        if (samples[i].key == start + 1 &&
            (samples[i].loop_reg == ~0u || samples[i].loop_reg == loop_reg))
            return &samples[i];
    // Follow the blocks as the SPU does, up to the first jump back into blocks
    // already played. A jump elsewhere just continues the decoded copy there.
    unsigned addr = start, repeat = loop_reg, blocks = 0;
    unsigned lo = start, hi = start, seg_first[4], seg_addr[4], segs = 0;
    int loops = 0, reg_matters = 0, repeat_set = 0;
    unsigned loop_block = 0;
    u8 wrapped[ADPCM_BLOCK_BYTES];
    seg_first[0] = 0, seg_addr[0] = start, segs = 1;
    for (;;) {
        u8 flags = spu_block(addr, wrapped)[1];
        if (flags & 4)
            repeat = addr, repeat_set = 1;
        if (addr < lo) lo = addr;
        if (addr + ADPCM_BLOCK_BYTES > hi) hi = addr + ADPCM_BLOCK_BYTES;
        blocks++;
        if (blocks > PSYZ_SPU_RAM_SIZE / ADPCM_BLOCK_BYTES)
            return NULL; // no end: goes round SPU RAM for ever
        if (!(flags & 1)) {
            addr = (addr + ADPCM_BLOCK_BYTES) & (PSYZ_SPU_RAM_SIZE - 1);
            continue;
        }
        if (!(flags & 2))
            break; // ends here
        reg_matters |= !repeat_set;
        for (unsigned s = 0; s < segs && !loops; s++) {
            unsigned n = (s + 1 < segs ? seg_first[s + 1] : blocks) - seg_first[s];
            unsigned off = repeat - seg_addr[s];
            if (off < n * ADPCM_BLOCK_BYTES && !(off % ADPCM_BLOCK_BYTES)) {
                loop_block = seg_first[s] + off / ADPCM_BLOCK_BYTES;
                loops = 1;
            }
        }
        if (loops)
            break;
        if (segs == 4)
            return NULL;
        seg_first[segs] = blocks;
        seg_addr[segs++] = addr = repeat;
    }

    uint64_t t0 = timer_us_gettime64();
    unsigned frames = blocks * ADPCM_BLOCK_SAMPLES, step = 0x10000;
    if (frames > MAX_FRAMES) {
        if (loops)
            return NULL;
        step = (unsigned)(((uint64_t)frames << 16) / MAX_FRAMES) + 1;
        frames = (unsigned)(((uint64_t)frames << 16) / step);
    }
    Sample* out = sample_alloc((frames + 2 + (loops ? 1 : TAIL_FRAMES)) * 2);
    if (!out)
        return NULL;
    Job* j = NULL;
    for (int i = 0; i < MAX_JOBS && !j; i++)
        if (!jobs[i].busy)
            j = &jobs[i];
    if (!j)
        job_run(j = &jobs[next_sample++ % MAX_JOBS], ~0u); // none free: finish one here
    *j = (Job){.busy = 1, .at = out->at, .end = out->at + out->bytes, .segs = segs,
               .blocks = blocks, .loop_block = loop_block, .loops = loops, .step = step};
    memcpy(j->seg_addr, seg_addr, sizeof(seg_addr));
    memcpy(j->seg_first, seg_first, sizeof(seg_first));
    job_run(j, FIRST_BLOCKS);
    out->step = step;
    out->src_lo = lo;
    out->src_hi = hi;
    out->loop_reg = reg_matters ? loop_reg : ~0u;
    out->loops = loops;
    out->loop = loops ? loop_block * ADPCM_BLOCK_SAMPLES : frames;
    out->frames = loops ? frames : frames + TAIL_FRAMES;
    out->key = start + 1;
    unsigned us = (unsigned)(timer_us_gettime64() - t0);
    dc_aica_stats.decoded++;
    if (us > dc_aica_stats.decode_max_us)
        dc_aica_stats.decode_max_us = us;
    return out;
}

void DcAica_RamWritten(unsigned addr, unsigned size) {
    if (!ready)
        return;
    for (int i = 0; i < MAX_SAMPLES; i++)
        if (samples[i].key && addr < samples[i].src_hi && samples[i].src_lo < addr + size)
            samples[i].key = 0; // a voice playing the old one keeps its copy
}

// Queues the registers that follow the SPU's: pitch, pan, send and level.
static void voice_params(int v, unsigned env, int force) {
    HwVoice* h = &voice[v];
    const SPU_RXX* r = (const SPU_RXX*)&_spu_RXX->rxx;
    const int ch = channel[v][h->flip];
    unsigned pitch = r->voice[v].pitch;
    pitch = pitch > 0x3FFF ? 0x3FFF : pitch;
    if (h->step != 0x10000)
        pitch = (unsigned)(((uint64_t)pitch << 16) / h->step);
    if (pitch < 0x10)
        pitch = 0x10;
    int octave = 19 - __builtin_clz(pitch); // 0 for 0x1000..0x1FFF
    unsigned fns = octave >= -2 ? pitch >> (octave + 2) : pitch << (-2 - octave);
    unsigned reg = (unsigned)(octave & 15) << 11 | (fns & 0x3FF);
    if (force || reg != h->reg_pitch)
        put(CH_REG(ch, 0x18), h->reg_pitch = reg);

    unsigned main_l = volume(r->main_vol.left), main_r = volume(r->main_vol.right);
    unsigned l = volume(r->voice[v].volume.left) * main_l >> 15;
    unsigned rr = volume(r->voice[v].volume.right) * main_r >> 15;
    if (!(r->spucnt & SPU_CTRL_MASK_MUTE_SPU) || !enabled)
        l = rr = 0;
    unsigned big = l > rr ? l : rr, small = l > rr ? rr : l;
    unsigned level = attenuation(big * env >> 15);
    unsigned side = big ? (attenuation(small) - attenuation(big) + 4) / 8 : 0;
    reg = 0xF00 | (l > rr ? 0x10 : 0) | (side > 15 ? 15 : side);
    if (force || reg != h->reg_pan)
        put(CH_REG(ch, 0x24), h->reg_pan = reg);
    // mono reverb send: the mean of both sides, 3 dB steps
    int rev = r->rev_mode[v >> 4] >> (v & 15) & 1;
    reg = rev ? (AICA_DSP_SEND - (side >= 2) - (side >= 5)) << 4 : 0;
    if (force || reg != h->reg_send)
        put(CH_REG(ch, 0x20), h->reg_send = reg);
    if (force || level != h->reg_level) {
        h->reg_level = level;
        put(CH_REG(ch, 0x28), level << 8 | 0x24); // 0x24: filter off
    }
}

static unsigned envelope_ahead(const VoiceState* now) {
    VoiceState next = *now;
    spu_voice_envelope_advance(&next, LOOKAHEAD);
    return (unsigned)next.env_vol;
}

static void voice_release(int v) {
    HwVoice* h = &voice[v];
    if (h->sounding)
        put(CH_REG(channel[v][h->flip], 0x00), KYONEX | h->ctl); // KYONB 0: this one only
    h->sounding = h->freed = 0;
}

// Everything but the KYONEX that starts it, so a chord starts together.
static void voice_start(int v, const Sample* s) {
    HwVoice* h = &voice[v];
    if (h->sounding)
        put(CH_REG(channel[v][h->flip], 0x00), h->ctl);
    h->flip ^= 1;
    h->at = s->at;
    h->bytes = s->bytes;
    h->length = s->loops ? 0 : (unsigned)((uint64_t)s->loop * s->step >> 16);
    h->step = s->step;
    h->pos = 0;
    h->ctl = LPCTL | s->at >> 16;
    const int ch = channel[v][h->flip];
    put(CH_REG(ch, 0x04), s->at & 0xFFFF);
    put(CH_REG(ch, 0x08), s->loop);
    put(CH_REG(ch, 0x0C), s->frames);
    voice_params(v, envelope_ahead(&h->env), 1);
    put(CH_REG(ch, 0x00), KYONB | h->ctl);
    h->sounding = 1;
}

void DcAica_Update(void) {
    if (!ready)
        return;
    uint64_t now = timer_us_gettime64();
    // 44.1 ticks a ms; the remainder is carried
    uint64_t us = now - last_us;
    last_us = now;
    unsigned t = (unsigned)(us > 200000 ? 200000 : us) * 441 + tick_fraction;
    unsigned ticks = t / 10000;
    tick_fraction = t % 10000;
    SPU_RXX* r = (SPU_RXX*)&_spu_RXX->rxx;
    unsigned playing = 0;
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++) {
        HwVoice* h = &voice[v];
        if (!h->env.active) {
            if (h->bytes && !h->sounding && ++h->freed == 2) {
                // Released by now. The chip may slide between levels: leave it
                // at an audible one, so the next attack does not fade in.
                h->bytes = 0;
                put(CH_REG(channel[v][h->flip], 0x28), 0x1024);
            }
            continue;
        }
        playing++;
        h->env.adsr_lo = r->voice[v].adsr[0];
        h->env.adsr_hi = r->voice[v].adsr[1];
        spu_voice_envelope_advance(&h->env, ticks);
        unsigned pitch = r->voice[v].pitch;
        h->pos += (uint64_t)ticks * (pitch > 0x3FFF ? 0x3FFF : pitch);
        if (h->length && h->pos >> 12 >= h->length)
            h->env.active = 0, h->env.env_vol = 0, h->env.env_state = ADSR_OFF;
        r->voice[v].volumex = (u16)h->env.env_vol;
        if (!h->env.active)
            voice_release(v);
        else
            voice_params(v, h->env.env_state == ADSR_SUSTAIN ? (unsigned)h->env.env_vol
                                                             : envelope_ahead(&h->env), 0);
    }
    reverb_update(0);
    if (stream_wet && now > stream_dry_us)
        stream_send(0);
    flush();
    dc_aica_stats.playing = playing;
    dc_aica_stats.update_us += (unsigned)(timer_us_gettime64() - now);
}

unsigned DcAica_KeyOn(unsigned mask) {
    if (!ready || !(mask &= 0xFFFFFF))
        return 0;
    DcAica_Update(); // the others up to now; these start from here
    SPU_RXX* r = (SPU_RXX*)&_spu_RXX->rxx;
    unsigned fm = (r->chan_fm[0] | (unsigned)r->chan_fm[1] << 16) & 0xFFFFFE;
    unsigned soft = fm | fm >> 1 | r->noise_mode[0] | (unsigned)r->noise_mode[1] << 16;
    unsigned took = 0;
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++) {
        if (!(mask >> v & 1))
            continue;
        HwVoice* h = &voice[v];
        dc_aica_stats.key_ons++;
        h->env.active = 0;
        const Sample* s = soft >> v & 1 ? NULL
            : sample_get(((unsigned)r->voice[v].addr << 3) & (PSYZ_SPU_RAM_SIZE - 1),
                         ((unsigned)r->voice[v].loop_addr << 3) & (PSYZ_SPU_RAM_SIZE - 1));
        if (!s) {
            dc_aica_stats.software++;
            voice_release(v);
            continue;
        }
        spu_voice_key_on(&h->env, &r->voice[v]);
        voice_start(v, s);
        took |= 1u << v;
    }
    if (took) { // KYONEX, on any channel, applies the KYONB of all of them
        int v = __builtin_ctz(took);
        put(CH_REG(channel[v][voice[v].flip], 0x00), KYONEX | KYONB | voice[v].ctl);
    }
    flush();
    return took;
}

void DcAica_KeyOff(unsigned mask) {
    if (!ready)
        return;
    DcAica_Update();
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++)
        if (mask >> v & 1)
            voice[v].env.key_off = 1;
}

void DcAica_Reset(void) {
    if (!ready)
        return;
    for (int v = 0; v < PSYZ_SPU_NUM_VOICES; v++) {
        voice[v].env.active = 0;
        voice_release(v);
    }
    flush();
}

void DcAica_Enable(int on) {
    enabled = on;
    DcAica_Update(); // levels follow
}
