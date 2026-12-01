#ifndef FNF_PS2_AUDIO_H
#define FNF_PS2_AUDIO_H

#include <stdint.h>

/* Initialize SPU2 streaming. Returns 1 on success. */
int fnf_audio_init(void);

/* Stream 48 kHz, signed 16-bit, stereo PCM from an already-mounted path.
 * Run this blocking function from a dedicated EE audio worker thread.
 */
int fnf_audio_stream_pcm_file(const char *path, uint64_t start_offset_us);

/* Start PCM streaming on a dedicated EE thread. Returns immediately. */
int fnf_audio_play_async(const char *path);
void fnf_audio_stop(void);
int fnf_audio_pause(void);
int fnf_audio_resume(void);
int fnf_audio_is_paused(void);
int fnf_audio_set_volume(uint8_t volume);
int fnf_audio_is_playing(void);
int fnf_audio_last_result(void);

/* Estimated playback clock based on submitted PCM bytes minus audsrv's queue. */
uint64_t fnf_audio_get_time_us(void);

#endif
