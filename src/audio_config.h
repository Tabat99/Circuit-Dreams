/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Simulator audio configuration, VGM ownership, and sample access. */

/* Check that the node has an allocated audio device. */
static bool aa_node(const cd_circuit*c,unsigned n){return c&&n<c->circuit.nodes&&c->electrical->audio[n];
    }
/* Set the simulated audio configuration. */
bool cd_audio_configure(cd_circuit*c,unsigned n,double volume,bool mute,bool loop,bool autoplay,unsigned demo){
 if(!aa_node(c,n)||!isfinite(volume)||volume<0||volume>1||demo>4)return fail(c,"Invalid audio settings");
 CdAudio*a=c->electrical->audio[n];
 if(c->circuit.node[n].type==GC_PSG_PLAYER&&demo<4&&demo!=a->demo){size_t bytes;
        const unsigned char*d=cd_audio_demo(demo,&bytes,NULL);
        cd_vgm_program p={0};
  if(!cd_vgm_parse(d,bytes,&p,c->error,sizeof c->error))return false;
        cd_vgm_free(&a->program);
        a->program=p;
        free(a->file);
        a->file=NULL;
        a->file_size=a->file_used=0;
        }
 a->volume=volume;
    a->mute=mute;
    a->loop=loop;
    a->autoplay=autoplay;
    a->demo=demo;
    return true;
}
/* Set the simulated VGM configuration. */
bool cd_vgm_configure(cd_circuit*c,unsigned n,const void*bytes,size_t count){
 if(!aa_node(c,n)||c->circuit.node[n].type!=GC_PSG_PLAYER)return fail(c,"VGM requires a PSG PLAYER");
 cd_vgm_program p={0};
    if(!cd_vgm_parse(bytes,count,&p,c->error,sizeof c->error))return false;
 unsigned char*copy=malloc(count);
    if(!copy){cd_vgm_free(&p);
        return fail(c,"Not enough memory for VGM");
        }memcpy(copy,bytes,count);
 CdAudio*a=c->electrical->audio[n];
    free(a->file);
    cd_vgm_free(&a->program);
    a->program=p;
    a->file=copy;
    a->file_size=a->file_used=count;
    a->demo=4;
    c->ready=false;
    return true;
}
/* Start, stop, or restart the simulated audio player. */
bool cd_psg_player_control(cd_circuit*c,unsigned n,bool play,bool restart){
 if(!aa_node(c,n)||c->circuit.node[n].type!=GC_PSG_PLAYER)return false;
    CdAudio*a=c->electrical->audio[n];
 if(restart){a->index=a->stage=0;
        a->base=c->runtime.time;
        a->due=c->runtime.time;
        a->stop=false;
        }
 if(!play){a->stop=true;
        a->stage=0;a->due=c->runtime.time;a->seen_busy=false;
        a->stop_index=0;
        }else a->stop=false;
 a->playing=true;
    c->electrical->settle_valid=false;
    return true;
}
/* Return the PSG player status. */
bool cd_psg_player_status(const cd_circuit*c,unsigned n,bool*playing,unsigned*index,double*clock){
 if(!aa_node(c,n)||c->circuit.node[n].type!=GC_PSG_PLAYER)return false;
    const CdAudio*a=c->electrical->audio[n];
 if(playing)*playing=a->playing;
    if(index)*index=a->index;
    if(clock)*clock=a->program.clock;
    return true;
}
/* Read the tone, attenuation, noise, and ready state of a PSG. */
bool cd_psg_registers(const cd_circuit*c,unsigned n,unsigned tone[3],unsigned volume[4],unsigned*noise,bool*ready){
 if(!aa_node(c,n)||c->circuit.node[n].type!=GC_SN76489)return false;
    const CdAudio*a=c->electrical->audio[n];
 if(tone)memcpy(tone,a->tone,sizeof a->tone);
    if(volume)memcpy(volume,a->atten,sizeof a->atten);
    if(noise)*noise=a->noise;
    if(ready)*ready=a->powered&&!a->busy;
    return true;
}
/* Read the audio into caller-provided storage. */
unsigned cd_audio_read(cd_circuit*c,float*out,unsigned cap){
 if(!c||!out)return 0;
    CdElectrical*e=c->electrical;
    unsigned count=e->audio_used<cap?e->audio_used:cap;
 for(unsigned k=0;k<count;k++)out[k]=e->audio_ring[(e->audio_head+8192-e->audio_used+k)%8192];
    e->audio_used-=count;
    return count;
}

/* Read estimated speaker power and overload state. */
bool cd_speaker_status(const cd_circuit*c,unsigned n,double*watts,bool*overloaded){
 if(watts)*watts=0;
 if(overloaded)*overloaded=false;
 if(!aa_node(c,n)||c->circuit.node[n].type!=GC_SPEAKER)return false;
 const CdAudio*a=c->electrical->audio[n];
 if(!a->speaker_valid)return false;
 if(watts)*watts=a->speaker_power;
 if(overloaded)*overloaded=a->speaker_overload;
 return true;
}
