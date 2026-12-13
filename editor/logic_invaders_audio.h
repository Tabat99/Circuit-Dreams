/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Synthesised sound effects and SDL audio playback for Logic Invaders. */
#ifndef CD_LOGIC_INVADERS_AUDIO_H
#define CD_LOGIC_INVADERS_AUDIO_H
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
typedef struct {float age,phase,filtered;unsigned kind,priority;bool active;} LiVoice;
typedef struct {
    SDL_AudioStream *stream;bool initialized,enabled,attempted,unavailable;
    LiVoice voice[6];uint32_t noise;Uint64 last[5];
} LiAudio;
/* Stop the active arcade audio. */
static void li_audio_stop(LiAudio *a) {
    memset(a->voice,0,sizeof a->voice);if(a->stream){SDL_PauseAudioStreamDevice(a->stream);SDL_ClearAudioStream(a->stream);}
}
/* Open the audio dialog. */
static void li_audio_open(LiAudio *a) {
    if(a->stream||a->attempted||!a->enabled)return;
    a->attempted=true;
    if(!a->initialized){if(!SDL_InitSubSystem(SDL_INIT_AUDIO)){a->unavailable=true;return;}a->initialized=true;}
    SDL_AudioSpec spec={SDL_AUDIO_F32,1,22050};
    a->stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,NULL,NULL);
    a->unavailable=a->stream==NULL;a->noise=0x123abcdu;
}
/* Toggle the selected arcade audio. */
static void li_audio_toggle(LiAudio *a) {
    a->enabled=!a->enabled;li_audio_stop(a);if(a->enabled){a->attempted=false;li_audio_open(a);}
}
/* Release resources owned by the arcade audio. */
static void li_audio_destroy(LiAudio *a) {
    if(a->stream)SDL_DestroyAudioStream(a->stream);
    if(a->initialized)SDL_QuitSubSystem(SDL_INIT_AUDIO);
    memset(a,0,sizeof *a);
}
/* Return the duration of the selected sound effect. */
static float li_voice_duration(unsigned kind){return kind==0?.10f:kind==1?.13f:kind==2?.30f:kind==3?.14f:.64f;}
/* Sample the arcade audio at the current timepoint. */
static float li_audio_sample(LiAudio *a) {
    float mixed=0,step=1.f/22050;
    for(unsigned n=0;n<6;n++) {
        LiVoice *v=&a->voice[n];if(!v->active)continue;float duration=li_voice_duration(v->kind);
        float t=v->age/duration,frequency=0,signal=0;
        if(v->kind==0)frequency=1040-600*t;
        else if(v->kind==1)frequency=390-190*t;
        else if(v->kind==3)frequency=1400-800*t;
        else if(v->kind==4){static const float notes[]={440,554.37f,659.25f,880};frequency=notes[(unsigned)(v->age/.16f)%4];}
        if(v->kind==2) {
            a->noise^=a->noise<<13;a->noise^=a->noise>>17;a->noise^=a->noise<<5;
            float noise=(float)(a->noise&65535)/32768.f-1;v->filtered+=.18f*(noise-v->filtered);signal=v->filtered*2;
        } else {v->phase+=frequency*step;v->phase-=floorf(v->phase);signal=sinf(v->phase*6.283185307f);}
        float attack=fminf(1,v->age/.003f),envelope=attack*(1-t)*(1-t);
        mixed+=signal*envelope*(v->kind==4?.12f:.11f);v->age+=step;if(v->age>=duration)v->active=false;
    }
    return fmaxf(-.6f,fminf(.6f,mixed))*.45f;
}
/* Translate game events into synthesised audio voices. */
static void li_audio_events(LiAudio *a,unsigned events) {
    if(!a->enabled||!a->stream)return;
    static const unsigned priority[]={2,1,3,2,4};Uint64 now=SDL_GetTicks();
    for(unsigned kind=0;kind<5;kind++)if(events&(1u<<kind)) {
        if(a->last[kind]&&now-a->last[kind]<(kind==1?90u:45u))continue;
        int slot=-1;for(unsigned n=0;n<6;n++)if(!a->voice[n].active){slot=(int)n;break;}
        if(slot<0){unsigned low=0;for(unsigned n=1;n<6;n++)if(a->voice[n].priority<a->voice[low].priority)low=n;
            if(a->voice[low].priority>priority[kind])continue;
            slot=(int)low;}
        LiVoice *v=&a->voice[slot];memset(v,0,sizeof *v);v->kind=kind;v->priority=priority[kind];v->active=true;a->last[kind]=now;
    }
}
/* Generate and submit the next batch of sound samples to SDL. */
static void li_audio_service(LiAudio *a,unsigned events,bool playing) {
    if(!playing||!a->enabled){li_audio_stop(a);return;}
    li_audio_open(a);if(!a->stream)return;li_audio_events(a,events);
    SDL_ResumeAudioStreamDevice(a->stream);
    int queued=SDL_GetAudioStreamQueued(a->stream);if(queued<0)return;
    while(queued<1024*(int)sizeof(float)) {
        float samples[256];for(unsigned i=0;i<256;i++)samples[i]=li_audio_sample(a);
        if(!SDL_PutAudioStreamData(a->stream,samples,sizeof samples)){a->unavailable=true;li_audio_stop(a);return;}
        queued+=(int)sizeof samples;
    }
}
#endif
