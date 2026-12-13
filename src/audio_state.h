/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* State structures for audio generation and playback. */
#ifndef CD_AUDIO_STATE_H
#define CD_AUDIO_STATE_H
#include "../include/audio_model.h"
typedef struct {
 unsigned mode,region;bool valid;double accepted,accepted_time,target,retry_time;unsigned source;
 int ids[8];double coeff[8],constant;unsigned count;
} CdAmp;
typedef struct {
 double volume;bool mute,loop,autoplay;unsigned demo;
 unsigned char *file;size_t file_size,file_used;
 cd_vgm_program program;
 bool powered,playing,stop,seen_busy;unsigned index,stage,stop_index,data;
 double base,due,clock,last;
 double speaker_power,speaker_time,speaker_previous;
 bool speaker_seen,speaker_valid,speaker_overload;
 unsigned tone[3],atten[4],noise,latch,pending;
 double phase[4],busy_cycles;
 unsigned bits[3],lfsr,clock_previous;bool busy,write_low;
 CdAmp amp[2];
} CdAudio;
#endif
