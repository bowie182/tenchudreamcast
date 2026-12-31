// Dreamcast audio backend: the software SPU (psyz_spu.c) mixes 22050 Hz
// stereo frames (PSYZ_SPU_MIX_STEP), which a KOS sound stream feeds to the AICA. A thread polls
// the stream; the SPU state is shared with the game thread under one lock.
// Serial (DC_WARP builds): "dc: audio thread N% of the CPU ... X ms of audio in
// Y ms" every 10 s of audio (X < Y: the mixer is not keeping up).
// Every second Psyz_DcAudioStats gets where the time went (L+R+Y overlay).
// The voices themselves play on AICA channels (dc_aica.c); this stream carries
// disc audio and the few voices the chip cannot do. X+A on port A toggles all
// sound (Psyz_DcAudioToggle). -DDC_AICA_VOICES=0 mixes every voice here, as
// before; -DDC_AUDIO=0 builds with no thread and no AICA.
#include <kos/thread.h>
#include <kos/mutex.h>
#include <dc/sound/sound.h>
#include <dc/sound/sfxmgr.h>
#include <dc/sound/stream.h>
#include <arch/timer.h>
#include <psyz.h>
#include <psyz/audio.h>
#include <psyz/spu.h>
#include <stdio.h>
#include <string.h>
#include "dc_aica.h"

#ifndef DC_AUDIO
#define DC_AUDIO 1
#endif

// 6 KiB a channel: 139 ms in the AICA at 22050 Hz, refilled in halves.
#define STREAM_BYTES 6144
#define REFILL_FRAMES (STREAM_BYTES / 4)
// The registers only change between slices, and the game's sequencer writes
// them 240 times a second in real time. Mixing a whole refill at once played
// ~70-90 ms of sound with one register state: notes bunched together, volume
// slides became steps and short effects were cut (the clicks when walking or
// entering battle). So slices are mixed as time passes, into a ring the
// refills copy from.
#define SLICE_FRAMES 128
#define SPARE_FRAMES (2 * SLICE_FRAMES)              // left over after a refill
#define RING_FRAMES 4096                             // power of two
#define RING_FULL (REFILL_FRAMES + 3 * SPARE_FRAMES) // stop mixing ahead here
// Above the game, below the sequencer (dc_os.c): short slices at a steady rate,
// so a long game frame cannot leave the AICA replaying old sound. The loop
// always sleeps between slices, so the game runs even if mixing falls behind.
#define MIX_PRIO (PRIO_DEFAULT - 1)

static PsyzAudioCaptureCallback capture_callback;
static void* capture_userdata;
static volatile int is_paused, stop_requested, mixing;
// recursive: SPU calls that take the lock can nest
static mutex_t lock = RECURSIVE_MUTEX_INITIALIZER;
static snd_stream_hnd_t stream = SND_STREAM_INVALID;
static kthread_t* thread;
static short mix[REFILL_FRAMES * 2] __attribute__((aligned(32)));
// audio thread only: mixed frames waiting for the AICA, and time not mixed yet
static short ring[RING_FRAMES * 2];
static unsigned ring_read, ring_count;
static uint64_t paced_us;
// audio thread CPU time (ms, KOS accounting) and wall time at the start of
// the current report window: printed every 10 s of audio
static uint64_t win_cpu_ms, win_wall_us;
static unsigned mix_frames;
static uint64_t last_fill_us;
static unsigned late, topped_up; // refills after the AICA ran dry; slices mixed inside a refill
// psyz_spu.c: XA/CD-DA pulls, and time per mixing stage
extern uint64_t psyz_spu_cd_us;
extern unsigned psyz_spu_stage_us[4], psyz_spu_slices, psyz_spu_voices;
// Last second: thread, voices, reverb, disc audio, final mix (% of the CPU),
// game thread blocked on the audio lock (% of the time), voices playing.
static int stats[7];
static uint64_t sec_cpu_ms, sec_wall_us;
static unsigned lock_wait_us;
void Psyz_DcWatchdog(void);           // dc_gpu.c

void Psyz_AudioSetCaptureCallback(
    PsyzAudioCaptureCallback callback, void* userdata) {
    Psyz_AudioLock();
    capture_callback = callback;
    capture_userdata = userdata;
    Psyz_AudioUnlock();
}

static void stats_reset(void) {
    sec_cpu_ms = thread ? thd_get_cpu_time(thread) : 0;
    sec_wall_us = timer_us_gettime64();
    memset(psyz_spu_stage_us, 0, sizeof(psyz_spu_stage_us));
    psyz_spu_slices = psyz_spu_voices = lock_wait_us = 0;
}

static void stats_second(void) {
    uint64_t wall = timer_us_gettime64() - sec_wall_us;
    if (wall < 1000000 || !mixing)
        return;
    int cpu = (int)((thd_get_cpu_time(thread) - sec_cpu_ms) * 100000 / wall);
    unsigned total = 1;
    for (int i = 0; i < 4; i++)
        total += psyz_spu_stage_us[i];
    stats[0] = cpu;
    for (int i = 0; i < 4; i++) // the stages' shares of the thread's own time
        stats[1 + i] = (int)((uint64_t)psyz_spu_stage_us[i] * cpu / total);
    stats[5] = (int)((uint64_t)lock_wait_us * 100 / wall);
    stats[6] = psyz_spu_slices ? (int)(psyz_spu_voices / psyz_spu_slices) : 0;
    stats_reset();
}

// Dreamcast-only, for dc_gpu.c's overlay.
const int* Psyz_DcAudioStats(void) { return stats; }

static void mix_slice(void) {
    // RING_FRAMES is a multiple of SLICE_FRAMES: a slice never wraps
    Psyz_SpuPullSamples(
        &ring[((ring_read + ring_count) & (RING_FRAMES - 1)) * 2], SLICE_FRAMES);
    ring_count += SLICE_FRAMES;
}

// Mixes what real time has used up since the last call.
static void mix_paced(void) {
    const unsigned slice_us = SLICE_FRAMES * 1000000 / PSYZ_SPU_OUTPUT_RATE;
    uint64_t now = timer_us_gettime64();
    if (is_paused || !mixing) {
        ring_read = ring_count = 0;
        paced_us = now;
        return;
    }
    if (now - paced_us > 100000) // stalled: the refill has made up for it
        paced_us = now - slice_us;
    for (; now - paced_us >= slice_us; paced_us += slice_us)
        if (ring_count < RING_FULL)
            mix_slice();
}

// snd_stream asks for interleaved bytes; returns up to REFILL_FRAMES frames.
static void* stream_fill(snd_stream_hnd_t hnd, int bytes, int* got) {
    (void)hnd;
    int frames = bytes / 4;
    if (frames > REFILL_FRAMES)
        frames = REFILL_FRAMES;
    uint64_t now = timer_us_gettime64();
    late += mixing && now - last_fill_us >
                          2ull * REFILL_FRAMES * 1000000 / PSYZ_SPU_OUTPUT_RATE;
    last_fill_us = now;
    if (is_paused || !mixing) {
        memset(mix, 0, frames * 4);
    } else {
        // at the start, after a stall, or as the AICA clock drifts from ours
        if (ring_count < (unsigned)frames)
            while (ring_count < (unsigned)frames + SPARE_FRAMES) {
                mix_slice();
                topped_up++;
            }
        unsigned first = RING_FRAMES - ring_read;
        if (first > (unsigned)frames)
            first = frames;
        memcpy(mix, &ring[ring_read * 2], first * 4);
        memcpy(&mix[first * 2], ring, (frames - first) * 4);
        ring_read = (ring_read + frames) & (RING_FRAMES - 1);
        ring_count -= frames;
        Psyz_AudioLock();
        if (capture_callback)
            capture_callback(mix, frames, capture_userdata);
        Psyz_AudioUnlock();
    }
    mix_frames += frames;
    stats_second();
#ifdef DC_WARP // the serial port blocks, cable or not: ~25 ms a line
    if (mix_frames >= PSYZ_SPU_OUTPUT_RATE * 10 && mixing) {
        // the audio thread's CPU share of the wall time; XA/CD-DA is timed
        // around its pulls, so preemption inside them makes it an upper bound
        uint64_t cpu = thd_get_cpu_time(thd_get_current());
        uint64_t wall = timer_us_gettime64() - win_wall_us;
        printf("dc: audio thread %u%% of the CPU (XA/CD-DA <= %u%%) for %u ms of audio "
               "in %u ms, %u late refills, %u slices topped up; last second: voices %d%% (%d playing), reverb %d%%, "
               "disc %d%%, final %d%%, game waited %d%%\n",
               (unsigned)((cpu - win_cpu_ms) * 100000 / wall),
               (unsigned)(psyz_spu_cd_us * 100 / wall),
               mix_frames * 1000 / PSYZ_SPU_OUTPUT_RATE, (unsigned)(wall / 1000), late, topped_up,
               stats[1], stats[6], stats[2], stats[3], stats[4], stats[5]);
        DcAicaStats* a = &dc_aica_stats;
        printf("dc: aica: %u playing, %u key-ons (%u to the mixer), %u samples decoded (max %u us), "
               "%u evicted, updates %u us/s\n", a->playing, a->key_ons, a->software, a->decoded,
               a->decode_max_us, a->evicted, (unsigned)(a->update_us * 1000ull / (wall / 1000)));
        memset(a, 0, sizeof(*a));
        win_cpu_ms = cpu;
        win_wall_us += wall;
        psyz_spu_cd_us = 0;
        mix_frames = late = topped_up = 0;
    }
#endif
    *got = frames * 4;
    return mix;
}

static void* audio_thread(void* param) {
    (void)param;
    while (!stop_requested) {
        mix_paced();
#if DC_AICA_VOICES
        Psyz_AudioLock();
        DcAica_Update();
        DcAica_Decode();
        Psyz_AudioUnlock();
#endif
        snd_stream_poll(stream);
        Psyz_DcWatchdog();
        thd_sleep(DC_AICA_VOICES ? 4 : 5);
    }
    return NULL;
}

// Failures leave the SPU silent but report success: movie playback gives up
// when this fails, and pictures matter more than sound.
int Psyz_AudioInit(void) {
    static int tried;
    Psyz_SpuInit();
    if (!DC_AUDIO || tried)
        return 0;
    tried = 1;
    if (snd_stream_init() < 0) {
        printf("dc: audio: snd_stream_init failed\n");
        return 0;
    }
    // the two the stream takes next: KOS does not tell which
    int stream_ch[2] = {snd_sfx_chn_alloc(), snd_sfx_chn_alloc()};
    snd_sfx_chn_free(stream_ch[0]);
    snd_sfx_chn_free(stream_ch[1]);
    stream = snd_stream_alloc(stream_fill, STREAM_BYTES);
    if (stream == SND_STREAM_INVALID) {
        printf("dc: audio: no stream\n");
        return 0;
    }
#if DC_AICA_VOICES
    if (!DcAica_Init(stream_ch))
        printf("dc: audio: no hardware voices, mixing them\n");
#endif
    snd_stream_start(stream, PSYZ_SPU_OUTPUT_RATE, 1);
    stop_requested = 0;
    thread = thd_create(false, audio_thread, NULL);
    if (thread)
        thd_set_prio(thread, MIX_PRIO);
    if (!thread) {
        snd_stream_stop(stream);
        snd_stream_destroy(stream);
        stream = SND_STREAM_INVALID;
        printf("dc: audio: no thread\n");
        return 0;
    }
    printf("dc: audio stream started\n");
    return 0;
}

void Psyz_AudioDestroy(void) {
    if (thread) {
        stop_requested = 1;
        thd_join(thread, NULL);
        thread = NULL;
    }
    if (stream != SND_STREAM_INVALID) {
        snd_stream_stop(stream);
        snd_stream_destroy(stream);
        stream = SND_STREAM_INVALID;
    }
    capture_callback = NULL;
    capture_userdata = NULL;
}

int Psyz_DcAudioOn(void) { return mixing; }

// Dreamcast-only, from dc_gpu.c's pad poll: returns 1 when mixing is now on.
int Psyz_DcAudioToggle(void) {
    if (mixing) // the partial report window being closed
        printf("dc: audio window: %u ms of audio in %u ms, %u late refills\n",
               mix_frames * 1000 / PSYZ_SPU_OUTPUT_RATE,
               (unsigned)((timer_us_gettime64() - win_wall_us) / 1000), late);
    late = topped_up = 0;
    mixing = stream != SND_STREAM_INVALID && !mixing;
#if DC_AICA_VOICES
    Psyz_AudioLock();
    DcAica_Enable(mixing);
    Psyz_AudioUnlock();
#endif
    win_cpu_ms = thread ? thd_get_cpu_time(thread) : 0;
    win_wall_us = timer_us_gettime64();
    psyz_spu_cd_us = 0;
    mix_frames = 0;
    stats_reset();
    memset(stats, 0, sizeof(stats));
    printf("dc: audio mixing %s\n", mixing ? "on" : "off");
    return mixing;
}

void Psyz_AudioLock(void) {
    if (!mutex_trylock(&lock))
        return;
    uint64_t t0 = timer_us_gettime64();
    mutex_lock(&lock);
    if (thd_get_current() != thread)
        lock_wait_us += (unsigned)(timer_us_gettime64() - t0);
}
void Psyz_AudioUnlock(void) { mutex_unlock(&lock); }

void Psyz_AudioPause(void) { is_paused = 1; }
void Psyz_AudioUnpause(void) { is_paused = 0; }

int Psyz_AudioWaitForTimer(void) { return 0; }
