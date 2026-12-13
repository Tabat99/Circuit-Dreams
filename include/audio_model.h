/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Public VGM program types and the simulator's audio limits. */
#ifndef CD_AUDIO_MODEL_H
#define CD_AUDIO_MODEL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define CD_VGM_MAX_BYTES 65536u
#define CD_VGM_MAX_WRITES 16384u
#define CD_AUDIO_RATE 48000u
#define CD_SPEAKER_OHMS 8.0
#define CD_SPEAKER_WATTS 0.5
#define CD_SPEAKER_POWER_SECONDS 0.1
/* TI SN76489AN, mono VGM command subset; no PCM or other sound chips. */
typedef struct {double time;unsigned char data;} cd_vgm_event;
typedef struct {cd_vgm_event *event;unsigned count;double duration,clock;unsigned loop_event;double loop_time;} cd_vgm_program;
#ifdef __cplusplus
extern "C" {
#endif
/* Pass an empty output. A successful call transfers ownership of event to
 * the caller. Release it with cd_vgm_free before reusing the output. */
bool cd_vgm_parse(const void*,size_t,cd_vgm_program*,char*,size_t);
/* Release decoded VGM events and clear the program structure. */
void cd_vgm_free(cd_vgm_program*);
/* Return the bytes and name of an embedded audio demonstration. */
const unsigned char *cd_audio_demo(unsigned,size_t*,const char**);
#ifdef __cplusplus
}
#endif
#endif
