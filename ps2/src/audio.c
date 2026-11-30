/*
 * SPU2 streaming backend built on PS2SDK audsrv.
 * The audio file is raw 48 kHz, signed 16-bit, stereo PCM.
 */
#include "audio.h"

#include <audsrv.h>
#include <loadfile.h>
#include <kernel.h>
#include <sbv_patches.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define FNF_AUDIO_RATE 48000u
#define FNF_AUDIO_CHANNELS 2u
#define FNF_AUDIO_BYTES_PER_SAMPLE 2u
#define FNF_AUDIO_BYTES_PER_SECOND (FNF_AUDIO_RATE * FNF_AUDIO_CHANNELS * FNF_AUDIO_BYTES_PER_SAMPLE)
#define FNF_AUDIO_CHUNK_BYTES 4096

extern unsigned char _binary_build_audsrv_irx_start[] __attribute__((aligned(64)));
extern unsigned char _binary_build_audsrv_irx_end[];

static int audio_ready;
static volatile int audio_thread_running;
static volatile int audio_stop_requested;
static int audio_thread_id = -1;
static int audio_done_sema = -1;
static int audio_stream_result;
static char audio_path[256];
static ee_thread_t audio_thread;
static unsigned char audio_thread_stack[8192] __attribute__((aligned(16)));
static uint64_t submitted_bytes;
static uint64_t audio_start_offset_us;
static uint64_t audio_paused_time_us;
static int audio_paused;
static unsigned char pcm_buffer[FNF_AUDIO_CHUNK_BYTES] __attribute__((aligned(64)));

int fnf_audio_init(void)
{
    int module_result = 0;
    int module_id;
    struct audsrv_fmt_t format;
    ee_sema_t done_sema;

    audio_ready = 0;
    audio_stop_requested = 0;
    audio_thread_running = 0;
    audio_thread_id = -1;
    submitted_bytes = 0;

    /* Enable loading an IOP module from an EE memory buffer. */
    sbv_patch_enable_lmb();

    if (SifSearchModuleByName("libsd") < 0) {
        module_id = SifLoadModule("rom0:LIBSD", 0, NULL);
        if (module_id < 0) return 0;
    }

    if (SifSearchModuleByName("audsrv") < 0) {
        module_id = SifExecModuleBuffer(
            _binary_build_audsrv_irx_start,
            (uint32_t)(_binary_build_audsrv_irx_end - _binary_build_audsrv_irx_start),
            0,
            NULL,
            &module_result
        );
        if (module_id < 0 || module_result < 0) return 0;
    }

    if (audsrv_init() != AUDSRV_ERR_NOERROR) return 0;

    format.freq = FNF_AUDIO_RATE;
    format.bits = 16;
    format.channels = FNF_AUDIO_CHANNELS;
    if (audsrv_set_format(&format) != AUDSRV_ERR_NOERROR) return 0;
    if (audsrv_set_volume(85) != AUDSRV_ERR_NOERROR) return 0;

    done_sema.init_count = 0;
    done_sema.max_count = 1;
    done_sema.attr = 0;
    done_sema.option = 0;
    audio_done_sema = CreateSema(&done_sema);
    if (audio_done_sema < 0) return 0;

    audio_ready = 1;
    return 1;
}

int fnf_audio_stream_pcm_file(const char *path, uint64_t start_offset_us)
{
    FILE *file;

    if (!audio_ready || path == NULL) return 0;
    uint64_t start_offset_bytes;
    audsrv_stop_audio();
    start_offset_bytes = (start_offset_us * (uint64_t)FNF_AUDIO_BYTES_PER_SECOND) / 1000000ull;
    start_offset_bytes -= start_offset_bytes % (FNF_AUDIO_CHANNELS * FNF_AUDIO_BYTES_PER_SAMPLE);
    submitted_bytes = start_offset_bytes;
    file = fopen(path, "rb");
    if (file == NULL) return 0;
    if (start_offset_bytes > 0 && fseek(file, (long)start_offset_bytes, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    for (;;) {
        size_t bytes_read;
        if (audio_stop_requested) break;
        bytes_read = fread(pcm_buffer, 1, sizeof(pcm_buffer), file);
        int offset = 0;

        if (bytes_read == 0) break;

        while (offset < (int)bytes_read && !audio_stop_requested) {
            int sent = audsrv_play_audio(
                (const char *)pcm_buffer + offset,
                (int)bytes_read - offset
            );

            if (sent < 0) {
                fclose(file);
                return 0;
            }

            if (sent == 0) {
                int remaining = (int)bytes_read - offset;
                if (audsrv_wait_audio(remaining) != AUDSRV_ERR_NOERROR) {
                    fclose(file);
                    return 0;
                }
            } else {
                offset += sent;
                submitted_bytes += (uint32_t)sent;
            }
        }
    }

    if (ferror(file)) {
        fclose(file);
        return 0;
    }

    fclose(file);
    return audio_stop_requested ? 0 : 1;
}

static void fnf_audio_worker(void *arg)
{
    (void)arg;
    audio_stream_result = fnf_audio_stream_pcm_file(audio_path, audio_start_offset_us);
    audio_thread_running = 0;
    SignalSema(audio_done_sema);
    ExitThread();
}

int fnf_audio_play_async_from(const char *path, uint64_t start_offset_us)
{
    size_t length;

    if (!audio_ready || path == NULL) return 0;
    fnf_audio_stop();
    audio_stop_requested = 0;
    length = strlen(path);
    if (length == 0 || length >= sizeof(audio_path)) return 0;

    memcpy(audio_path, path, length + 1);
    audio_start_offset_us = start_offset_us;
    audio_thread.func = fnf_audio_worker;
    audio_thread.stack = audio_thread_stack;
    audio_thread.stack_size = sizeof(audio_thread_stack);
    audio_thread.gp_reg = &_gp;
    audio_thread.initial_priority = 40;
    audio_thread.attr = 0;
    audio_thread.option = 0;

    audio_thread_id = CreateThread(&audio_thread);
    if (audio_thread_id < 0) return 0;

    audio_thread_running = 1;
    if (StartThread(audio_thread_id, NULL) < 0) {
        audio_thread_running = 0;
        DeleteThread(audio_thread_id);
        audio_thread_id = -1;
        return 0;
    }
    return 1;
}

int fnf_audio_play_async(const char *path)
{
    return fnf_audio_play_async_from(path, 0);
}

void fnf_audio_stop(void)
{
    ee_thread_status_t thread_status;
    if (!audio_ready) return;
    audio_stop_requested = 1;
    audsrv_stop_audio();
    if (audio_thread_id >= 0) {
        /* Wait for the worker to exit before reclaiming its static stack. */
        WaitSema(audio_done_sema);
        while (ReferThreadStatus(audio_thread_id, &thread_status) >= 0 &&
               thread_status.status != THS_DORMANT) { }
        DeleteThread(audio_thread_id);
        audio_thread_id = -1;
    }
    audio_thread_running = 0;
    submitted_bytes = 0;
    audio_stop_requested = 0;
    audio_paused = 0;
}

int fnf_audio_pause(void)
{
    if (!audio_ready || audio_paused || audio_thread_id < 0) return 0;
    audio_paused_time_us = fnf_audio_get_time_us();
    fnf_audio_stop();
    audio_paused = 1;
    return 1;
}

int fnf_audio_resume(void)
{
    char resume_path[sizeof(audio_path)];
    uint64_t resume_time;
    if (!audio_ready || !audio_paused) return 0;
    memcpy(resume_path, audio_path, sizeof(resume_path));
    resume_path[sizeof(resume_path) - 1] = '\0';
    resume_time = audio_paused_time_us;
    audio_paused = 0;
    if (!fnf_audio_play_async_from(resume_path, resume_time)) {
        audio_paused = 1;
        return 0;
    }
    return 1;
}

int fnf_audio_is_paused(void)
{
    return audio_paused;
}

int fnf_audio_set_volume(uint8_t volume)
{
    if (!audio_ready) return 0;
    if (volume > 100) volume = 100;
    return audsrv_set_volume(volume) == AUDSRV_ERR_NOERROR;
}

int fnf_audio_is_playing(void)
{
    return audio_thread_running && !audio_paused;
}

int fnf_audio_last_result(void)
{
    return audio_stream_result;
}

uint64_t fnf_audio_get_time_us(void)
{
    int queued;

    if (!audio_ready) return 0;
    if (audio_paused) return audio_paused_time_us;
    queued = audsrv_queued();
    if (queued < 0) return 0;
    if ((uint64_t)queued > submitted_bytes) return 0;

    return ((submitted_bytes - (uint64_t)queued) * 1000000ull) /
        (uint64_t)FNF_AUDIO_BYTES_PER_SECOND;
}
