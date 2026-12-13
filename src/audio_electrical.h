/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Deterministic behavioural audio devices. The PSG is clocked by a wired
   oscillator/player CLK net; the file player never writes its registers directly. */
static int la_pin(const cd_circuit*c,unsigned n,bool out,unsigned p){return c->electrical->parent[le_pin(n,out,p)];
    }
/* Read voltage at an audio device terminal. */
static double la_v(const cd_circuit*c,int pin){return c->electrical->voltage[pin];
    }
/* Read the digital level at an audio component terminal. */
static int la_level(const cd_circuit*c,unsigned n,unsigned p){int pin=la_pin(c,n,false,p);
    CdElectrical*e=c->electrical;
 if(e->floating[pin]||e->unknown[pin])return -1;
    double v=e->voltage[pin]-e->voltage[la_pin(c,n,false,c->circuit.node[n].inputs-1)];
    return v<=.8?0:v>=2?1:-1;
    }
/* Check whether an audio device has a valid supply. */
static bool la_supply(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;
    unsigned count=c->circuit.node[n].inputs;
 int hi=la_pin(c,n,false,count-2),lo=la_pin(c,n,false,count-1);
    double v=la_v(c,hi)-la_v(c,lo);
    int t=c->circuit.node[n].type;
 double min=cd_is_opamp((cd_type)t)?cd_opamp_spec((cd_type)t)->vmin:t==GC_LM386?4:4.5,max=cd_is_opamp((cd_type)t)?cd_opamp_spec((cd_type)t)->vmax:t==GC_LM386?12:5.5;
 return !e->power_off&&!e->floating[hi]&&!e->floating[lo]&&!e->unknown[hi]&&!e->unknown[lo]&&v>=min&&v<=max;
}
/* Find the effective clock rate used by an audio device. */
static double la_clock(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;
    int net=le_root(e->rail_parent,le_pin(n,false,10));
    double hz=0;
    unsigned sources=0;
 LE_EACH(e, LE_CLOCK_NODES, k) {
  if(c->circuit.node[k].type==GC_PSG_PLAYER&&le_root(e->rail_parent,le_pin(k,true,10))==net&&e->audio[k]->powered){hz=e->audio[k]->program.clock;
            sources++;
            }
  if(c->circuit.node[k].type==GC_CLOCK&&c->circuit.node[k].inputs==3&&le_root(e->rail_parent,le_pin(k,true,0))==net&&e->clock_wired[k]&&e->clock_grounded[k]&&!e->power_off&&
     la_v(c,la_pin(c,k,false,1))-la_v(c,la_pin(c,k,false,2))>1e-7&&
     !e->floating[la_pin(c,k,false,0)]&&la_v(c,la_pin(c,k,false,0))-la_v(c,la_pin(c,k,false,2))>=2.5){hz=e->parameter[k];
            sources++;
            }
 }
 return sources==1&&hz>0&&hz<=4000000?hz:0;
}
/* Write the audio PSG. */
static void la_psg_write(CdAudio*a,unsigned d){
 if(d&128){a->latch=(d>>4)&7;
        unsigned ch=a->latch>>1;
  if(a->latch&1)a->atten[ch]=d&15;
  else if(ch<3)a->tone[ch]=(a->tone[ch]&0x3f0)|(d&15);
  else {a->noise=d&7;
            a->lfsr=0x4000;
            a->phase[3]=0;
            }
 }else {unsigned ch=a->latch>>1;
  if(a->latch&1)a->atten[ch]=d&15;
        else if(ch<3)a->tone[ch]=(a->tone[ch]&15)|((d&63)<<4);
  else {a->noise=d&7;
            a->lfsr=0x4000;
            a->phase[3]=0;
            }}
}
/* Calculate the PSG noise generator's clock period. */
static double la_noise_period(const CdAudio*a){unsigned rate=a->noise&3;
    return rate==3?32.0*(a->tone[2]?a->tone[2]:1024):(double)(512u<<rate);
    }
/* Advance the audio PSG in simulated time. */
static void la_psg_advance(CdAudio*a,double cycles){
 for(unsigned k=0;k<3;k++){double half=16.0*(a->tone[k]?a->tone[k]:1024);
        double phase=a->phase[k]+cycles;
  double edges=floor(phase/half);
        if(fmod(edges,2)>=1)a->bits[k]^=1;
        a->phase[k]=fmod(phase,half);
        }
 a->phase[3]+=cycles;
    double period=la_noise_period(a);
    unsigned steps=(unsigned)fmin(100000,floor(a->phase[3]/period));
    a->phase[3]=fmod(a->phase[3],period);
 for(unsigned k=0;k<steps;k++){unsigned feedback=(a->noise&4)?((a->lfsr^(a->lfsr>>1))&1):(a->lfsr&1);
        a->lfsr=(a->lfsr>>1)|(feedback<<14);
        }
}
/* Evaluate digital transitions for audio devices. */
static bool la_digital(cd_circuit*c){CdElectrical*e=c->electrical;
    bool changed=false;
    double now=c->runtime.time;
 /* Chip first: READY is available before the transport decides its next step. */
 LE_EACH(e, LE_AUDIO_NODES, n)if(c->circuit.node[n].type==GC_SN76489){CdAudio*a=e->audio[n];
        bool power=la_supply(c,n);
        changed|=power!=a->powered;
  if(!power&&a->powered){for(unsigned k=0;k<4;k++)a->atten[k]=15;
            a->busy=false;
            a->write_low=false;
            }
  a->powered=power;
        double hz=power?la_clock(c,n):0,cycles=fmax(0,now-a->last)*hz;
        int clock_level=power?la_level(c,n,10):-1;
        if(power&&!hz&&clock_level>=0)cycles=a->clock_previous==0&&clock_level==1?1:0;
        a->clock_previous=clock_level>=0?(unsigned)clock_level:2;
        a->last=now;
        a->clock=hz;
  if(power&&cycles>0){unsigned oldbits[3];
            memcpy(oldbits,a->bits,sizeof oldbits);
            unsigned oldnoise=a->lfsr;
            la_psg_advance(a,cycles);
            changed|=memcmp(oldbits,a->bits,sizeof oldbits)!=0||oldnoise!=a->lfsr;
            if(a->busy){a->busy_cycles-=cycles;
                if(a->busy_cycles<=1e-7){la_psg_write(a,a->pending);
                    a->busy=false;
                    changed=true;
                    }}}
  bool low=power&&la_level(c,n,8)==0&&la_level(c,n,9)==0;
  if(low&&!a->write_low&&!a->busy){unsigned d=0;
            bool valid=true;
            for(unsigned p=0;p<8;p++){int b=la_level(c,n,p);
                if(b<0)valid=false;
                else d|=(unsigned)b<<p;
                }
   if(valid){a->pending=d;
                a->busy_cycles=32;
                a->busy=true;
                changed=true;
                }}
  a->write_low=low;
        unsigned bits=power&&!a->busy?1:0;
        changed|=c->runtime.output[n]!=bits;
        c->runtime.output[n]=(uint16_t)bits;
 }
 LE_EACH(e, LE_AUDIO_NODES, n)if(c->circuit.node[n].type==GC_PSG_PLAYER){CdAudio*a=e->audio[n];
        bool power=la_supply(c,n);
        changed|=power!=a->powered;
  if(power&&!a->powered){a->base=now;
            a->index=a->stage=0;
            a->due=now;
            a->playing=a->autoplay;
            a->stop=false;
            }
  if(!power){a->stage=0;
            a->playing=false;
            }
  a->powered=power;
        int ready=power?la_level(c,n,0):-1;
  if(a->playing&&power&&a->program.count){
   if(!a->stop&&a->index>=a->program.count&&now>=a->base+a->program.duration){
    if(a->loop){a->base+=a->program.duration-(a->program.loop_event!=~0u?a->program.loop_time:0);
                    a->index=a->program.loop_event!=~0u?a->program.loop_event:0;
                    }
    else a->playing=false;
                }
   if(a->stage==0&&a->playing){bool due=a->stop|| (a->index<a->program.count&&now+1e-12>=a->base+a->program.event[a->index].time);
    if(due&&ready==1){a->data=a->stop?(0x9f|(a->stop_index<<5)):a->program.event[a->index].data;
                    a->stage=1;
                    a->due=now+1e-6;
                    a->seen_busy=false;
                    changed=true;
                    }}
   else if(a->stage==1&&now+1e-12>=a->due){a->stage=2;
                changed=true;
                }
   else if(a->stage==2){if(ready==0)a->seen_busy=true;
                if(a->seen_busy&&ready==1){a->stage=0;
                    a->due=now+1e-6;
     if(a->stop){if(++a->stop_index==4){a->playing=false;
                            a->stop=false;
                            }}else a->index++;
                    changed=true;
                    }}
  }
  unsigned output=a->data|0x300u;
  if(a->playing&&a->stage==1)output&=~0x100u;
  if(a->playing&&a->stage==2)output&=~0x300u;
  if(power&&fmod(floor(now*a->program.clock*2),2)>=1)output|=0x400u;
  if(!power)output=0;
        changed|=c->runtime.output[n]!=output;
        c->runtime.output[n]=(uint16_t)output;
 }
 return changed;
}
/* Quanta stop at PSG tone/noise/bus edges; no 4MHz analogue solve per CLK tick. */
static double la_quantum(const cd_circuit*c){const CdElectrical*e=c->electrical;double h=1e99,now=c->runtime.time;
 LE_EACH(e, LE_AUDIO_NODES, n){const CdAudio*a=c->electrical->audio[n];
        if(!a)continue;
        int t=c->circuit.node[n].type;
  if(t==GC_AUDIO_OUTPUT||t==GC_SPEAKER)h=fmin(h,1.0/CD_AUDIO_RATE);
  if(t==GC_SN76489&&a->powered&&a->clock>0){for(unsigned k=0;k<3;k++)if(a->atten[k]<15)h=fmin(h,fmax(1e-12,(16.0*(a->tone[k]?a->tone[k]:1024)-a->phase[k])/a->clock));
   if(a->atten[3]<15)h=fmin(h,fmax(1e-12,(la_noise_period(a)-a->phase[3])/a->clock));
   if(a->busy)h=fmin(h,fmax(1e-12,a->busy_cycles/a->clock));
            }
  if(t==GC_PSG_PLAYER&&a->powered&&a->playing){double due=a->stage==1?a->due:
    a->stage==0?(a->index<a->program.count?a->base+a->program.event[a->index].time:a->base+a->program.duration):1e99;
   if(due>now+1e-12)h=fmin(h,due-now);
            else if(a->stage==0)h=fmin(h,1e-6);
            }
 }
 return h;
}
/* Behavioural dominant-pole op-amp with a piecewise-linear output stage. */
static void la_amp_target(cd_circuit*c,unsigned n,unsigned ch,int ids[8],double coeff[8],unsigned*count,double*constant){
 CdElectrical*e=c->electrical;
    CdAudio*a=e->audio[n];
    CdAmp*s=&a->amp[ch];
    int t=c->circuit.node[n].type;
 unsigned inputs=c->circuit.node[n].inputs;
    int ref=la_pin(c,n,false,inputs-1),hi=la_pin(c,n,false,inputs-2);
 double w=6.283185307179586*(t==GC_LM386?60:cd_opamp_spec((cd_type)t)->gbw/100000),alpha=e->dt>0?e->dt*w/(1+e->dt*w):0,A=alpha*100000;
 *count=0;
    *constant=(1-alpha)*s->accepted;
 ids[(*count)]=le_pin(n,false,ch*2);
    coeff[(*count)++]=A;
    ids[*count]=le_pin(n,false,ch*2+1);
    coeff[(*count)++]=-A;
 if(t==GC_LM386){*constant=(1-alpha)*s->accepted;
        ids[*count]=le_pin(n,false,4);
        coeff[(*count)++]=1+A/200;
  ids[*count]=le_pin(n,true,0);
        coeff[(*count)++]=-A/200;
  ids[*count]=le_pin(n,false,2);
        coeff[(*count)++]=-A;
        ids[*count]=le_pin(n,false,3);
        coeff[(*count)++]=A;
 }
 double v=*constant;
    for(unsigned k=0;k<*count;k++)v+=coeff[k]*(la_v(c,e->parent[ids[k]])-la_v(c,ref));
 double supply=la_v(c,hi)-la_v(c,ref),low=t==GC_LM386?.2:cd_opamp_spec((cd_type)t)->out_low,high=supply-(t==GC_LM386?.2:cd_opamp_spec((cd_type)t)->out_high);
 double slew=(t==GC_LM386?1e6:cd_opamp_spec((cd_type)t)->slew)*e->dt;
 double minimum=fmax(low,s->accepted-slew),maximum=fmin(high,s->accepted+slew);
 if(t==GC_LM386){/* accepted is the dynamic term, not the output's DC bias. */minimum=low;
        maximum=high;
        }
 if(e->dt<=0&&t!=GC_LM386){minimum=low;
        maximum=high;
        v=s->accepted;
        *count=0;
        *constant=v;
        }
 unsigned previous_region=s->region;
    s->region=0;
 if(v<minimum&&previous_region!=2){*count=0;
        *constant=minimum;
        s->region=1;
        }
 else if(v>maximum&&previous_region!=1){*count=0;
        *constant=maximum;
        s->region=2;
        }
 s->target=*constant;
    for(unsigned k=0;k<*count;k++)s->target+=coeff[k]*(la_v(c,e->parent[ids[k]])-la_v(c,ref));
 s->count=*count;
    s->constant=*constant;
    memcpy(s->ids,ids,*count*sizeof *ids);
    memcpy(s->coeff,coeff,*count*sizeof *coeff);
}
/* Add the audio contribution to the electrical equations. */
static void la_stamp(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;
    CdAudio*a=e->audio[n];
    int t=c->circuit.node[n].type;
 if(t==GC_AUDIO_OUTPUT||t==GC_SPEAKER){le_stamp(e,la_pin(c,n,false,0),la_pin(c,n,false,1),1.0/CD_SPEAKER_OHMS,0);
        return;
        }
 unsigned inputs=c->circuit.node[n].inputs;
    int ref=la_pin(c,n,false,inputs-1),hi=la_pin(c,n,false,inputs-2);
 le_stamp(e,hi,ref,1e-9,0);
 if(t==GC_PSG_PLAYER){for(unsigned p=0;p<11;p++)le_stamp(e,la_pin(c,n,true,p),ref,1e-9,0);
        le_stamp(e,la_pin(c,n,false,0),ref,1e-12,0);
        return;
        } /* Contacts resolved before fixed drivers. */
 if(t==GC_SN76489){for(unsigned p=0;p<11;p++)le_stamp(e,la_pin(c,n,false,p),ref,1e-12,0);
        le_stamp(e,la_pin(c,n,true,0),ref,1e-9,0);
        int out=la_pin(c,n,true,1);
        double v=0;
  if(a->powered){v=1;
            for(unsigned k=0;k<4;k++)if(a->atten[k]<15)v+=.2*(k==3?(a->lfsr&1):a->bits[k])*pow(10,-.1*a->atten[k]);
   le_stamp(e,hi,ref,0,-.025);
            le_control(e,hi,out,ref,out,.001,-.001*v);
  }else {le_stamp(e,out,ref,1e-9,0);}
        return;
 }
 bool valid=a->powered;
    if(valid)le_stamp(e,hi,ref,0,-(t==GC_LM386?.004:cd_opamp_spec((cd_type)t)->iq*cd_opamp_sections((cd_type)t)));
 if(t==GC_LM386){int b=la_pin(c,n,false,4),g1=la_pin(c,n,false,2),g8=la_pin(c,n,false,3),out=la_pin(c,n,true,0);
  le_stamp(e,hi,b,1.0/15000,0);
        le_stamp(e,b,ref,1.0/15000,0);
        le_stamp(e,g8,ref,1.0/15000,0);
  le_stamp(e,g1,g8,1.0/1350,0);
        le_control(e,g8,g1,out,b,.045/1350,0);
  le_stamp(e,la_pin(c,n,false,0),ref,1.0/50000,0);
        le_stamp(e,la_pin(c,n,false,1),ref,1.0/50000,0);
 }
 for(unsigned ch=0;ch<cd_opamp_sections((cd_type)t);ch++){
  CdAmp*s=&a->amp[ch];
        int out=la_pin(c,n,true,ch);
        le_stamp(e,out,ref,1e-9,0);
  if(t!=GC_LM386){le_stamp(e,la_pin(c,n,false,2*ch),ref,1e-12,0);
            le_stamp(e,la_pin(c,n,false,2*ch+1),ref,1e-12,0);
            }
  if(!valid||!s->valid){e->unknown[out]=1;
            continue;
            }
  int port=s->source?hi:ref;
        double resistance=t==GC_LM386?.5:10,limit=t==GC_LM386?.3:cd_opamp_spec((cd_type)t)->current;
  if(s->mode==1||s->mode==2){le_stamp(e,port,out,0,s->mode==1?-limit:limit);
            continue;
            }
  le_control(e,port,out,ref,out,1/resistance,-s->constant/resistance);
  for(unsigned k=0;k<s->count;k++)le_control(e,port,out,e->parent[s->ids[k]],ref,s->coeff[k]/resistance,0);
 }
}
/* Update the audio amp model during a solver iteration. */
static bool la_amp_iterate(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;
    CdAudio*a=e->audio[n];
    int t=c->circuit.node[n].type;
 if(!cd_is_opamp((cd_type)t)&&t!=GC_LM386)return false;
    bool power=la_supply(c,n),changed=power!=a->powered;
    bool starting=power&&!a->powered&&cd_is_opamp_section((cd_type)t);
    a->powered=power;
    unsigned in=c->circuit.node[n].inputs;
    int ref=la_pin(c,n,false,in-1),hi=la_pin(c,n,false,in-2);
 for(unsigned ch=0;ch<cd_opamp_sections((cd_type)t);ch++){CdAmp*s=&a->amp[ch];
        bool valid=power;
        double low=la_v(c,ref),high=la_v(c,hi);
        bool minus_valid=true;
  for(unsigned k=0;k<2;k++){
            double v=la_v(c,la_pin(c,n,false,2*ch+k));
            bool within=isfinite(v)&&v>=low+(t==GC_LM386?-.4:cd_opamp_spec((cd_type)t)->cm_low)&&v<=(t==GC_LM386?low+.4:high-cd_opamp_spec((cd_type)t)->cm_high);
            if(k==1&&cd_is_opamp_section((cd_type)t))minus_valid=within;
            else valid&=starting||within;
        }
        bool initialise=starting||(valid&&!minus_valid&&!s->valid&&
            cd_is_opamp_section((cd_type)t)&&s->retry_time!=c->runtime.time);
        /* A mid-supply initial guess starts feedback inside common mode.
           Retry once per time point after an invalid input recovers, so a
           released feedback node cannot permanently lock an amplifier off. */
        if(initialise){s->accepted=s->target=(high-low)*.5;s->region=0;s->retry_time=c->runtime.time;}
        bool was_valid=s->valid;
        if(!valid){changed|=was_valid;s->valid=false;s->mode=0;continue;}
        int ids[8];
        double coeff[8],constant;
        unsigned count;
        double previous=s->target, old_constant=s->constant;
        unsigned old_count=s->count;
        int old_ids[8]; double old_coeff[8];
        memcpy(old_ids,s->ids,old_count*sizeof *old_ids);
        memcpy(old_coeff,s->coeff,old_count*sizeof *old_coeff);
        la_amp_target(c,n,ch,ids,coeff,&count,&constant);
        bool stamp_changed=old_count!=count || old_constant!=constant ||
            memcmp(old_ids,ids,count*sizeof *ids) || memcmp(old_coeff,coeff,count*sizeof *coeff);
        /* Feedback input voltages are Newton unknowns. Enforce their range
           once the output target settles, not on an intermediate rail clamp.
           This also handles feedback through resistors, without recognising
           or bypassing any particular circuit topology. */
        valid&=minus_valid||((was_valid||initialise)&&(e->dt<=0||fabs(previous-s->target)>1e-7));
        changed|=was_valid!=valid;
        s->valid=valid;
        if(!valid){s->mode=0;continue;}
  double resistance=t==GC_LM386?.5:10,limit=t==GC_LM386?.3:cd_opamp_spec((cd_type)t)->current;
  double current=(s->target-(la_v(c,la_pin(c,n,true,ch))-low))/resistance;
  unsigned mode=s->mode;
        if(!mode&&!stamp_changed){if(current>limit+1e-7)mode=1;
            else if(current < -limit-1e-7)mode=2;
            }
  else if((mode==1&&current<limit-1e-7)||(mode==2&&current>-limit+1e-7))mode=0;
  unsigned source=s->source;
        if(current>1e-8)source=1;
        else if(current< -1e-8)source=0;
  /* A changed target alone is not a changed equation: the solved
           controlled source already includes input-voltage coefficients. */
        changed|=mode!=s->mode||source!=s->source||stamp_changed||(!minus_valid&&e->dt>0);
        s->mode=mode;
        s->source=source;
 }
 return changed;
}
/* Restore the initial audio state. */
static void la_reset(cd_circuit*c){CdElectrical*e=c->electrical;
    e->audio_head=e->audio_used=0;
    e->audio_seen=false;
    e->audio_area=e->audio_dc=0;
 for(unsigned n=0;n<c->circuit.nodes;n++)if(e->audio[n]){CdAudio*a=e->audio[n];
        a->powered=a->busy=a->write_low=false;
        a->last=0;
        a->speaker_power=a->speaker_time=a->speaker_previous=0;
        a->speaker_seen=a->speaker_valid=a->speaker_overload=false;
        a->index=a->stage=0;
        a->base=a->due=0;
        a->playing=a->autoplay;
        a->stop=false;
        a->lfsr=0x4000;
        a->clock_previous=2;
        a->latch=a->noise=0;
        a->clock=0;
  memset(a->amp,0,sizeof a->amp);
        memset(a->tone,0,sizeof a->tone);
        memset(a->phase,0,sizeof a->phase);
        memset(a->bits,0,sizeof a->bits);
        for(unsigned k=0;k<4;k++)a->atten[k]=15;
        }
}
/* Commit the audio after validation. */
static void la_accept(cd_circuit*c){CdElectrical*e=c->electrical;
    double value=0,now=c->runtime.time;
    bool monitor=false;
 LE_EACH(e, LE_AUDIO_NODES, n){CdAudio*a=e->audio[n];
        if(!a)continue;
        int t=c->circuit.node[n].type;
  if(cd_is_opamp((cd_type)t)||t==GC_LM386)for(unsigned ch=0;ch<cd_opamp_sections((cd_type)t);ch++)if(a->amp[ch].valid){
   double target=a->amp[ch].target;
            if(t==GC_LM386)target-=la_v(c,la_pin(c,n,false,4))-la_v(c,la_pin(c,n,false,6));
            a->amp[ch].accepted=target;
            a->amp[ch].accepted_time=now;
            }
  if(t==GC_AUDIO_OUTPUT||t==GC_SPEAKER){monitor=true;
            int p=la_pin(c,n,false,0),q=la_pin(c,n,false,1);
            double v=la_v(c,p)-la_v(c,q),power=v*v/CD_SPEAKER_OHMS;
            bool referenced=!e->floating[p]&&!e->floating[q];
            /* Like the differential meters, a speaker can use a solved AC,
               battery or transformer island without an absolute GROUND. */
            if(!referenced&&t==GC_SPEAKER)referenced=
                le_root(e->island,p)==le_root(e->island,q)&&le_analogue_island(c,p);
            bool valid=!e->power_off&&referenced&&
                       !e->unknown[p]&&!e->unknown[q]&&isfinite(power);
            if(t==GC_SPEAKER){
                /* Same accepted sample-and-hold waveform used for playback;
                   use elapsed simulated time, not UI frames or solver retries. */
                double dt=a->speaker_seen?fmax(0,now-a->speaker_time):0;
                a->speaker_power+=-expm1(-dt/CD_SPEAKER_POWER_SECONDS)*
                                  (a->speaker_previous-a->speaker_power);
                a->speaker_time=now;a->speaker_seen=true;
                a->speaker_previous=valid?power:0;
                a->speaker_valid=valid;
                if(!valid)a->speaker_overload=false;
                else if(a->speaker_power>CD_SPEAKER_WATTS*1.01)a->speaker_overload=true;
                else if(a->speaker_power<CD_SPEAKER_WATTS*.99)a->speaker_overload=false;
            }
            if(!a->mute&&valid)value+=v*a->volume;
            }
 }
 if(!monitor)return;
 if(!e->audio_seen){e->audio_seen=true;
        e->audio_time=now;
        e->audio_next=now+1.0/CD_AUDIO_RATE;
        e->audio_last=value;
        return;
        }
 /* Integrate accepted piecewise-constant voltages, instead of point sampling a
    square wave. Bounded ring drops oldest samples when a consumer falls behind. */
 while(e->audio_next<=now+1e-12){double interval=fmax(0,e->audio_next-e->audio_time);
        e->audio_area+=e->audio_last*interval;
  double sample=e->audio_area*CD_AUDIO_RATE;
        e->audio_dc+=(1-exp(-6.283185307179586*20/CD_AUDIO_RATE))*(sample-e->audio_dc);
  e->audio_ring[e->audio_head]=(float)(.8*tanh((sample-e->audio_dc)/.8));
        e->audio_head=(e->audio_head+1)%8192;
        if(e->audio_used<8192)e->audio_used++;
  e->audio_area=0;
        e->audio_time=e->audio_next;
        e->audio_next+=1.0/CD_AUDIO_RATE;
        }
 e->audio_area+=e->audio_last*fmax(0,now-e->audio_time);
    e->audio_time=now;
    e->audio_last=value;
}
/* Identify clock signals that can be folded into the audio timestep. */
static void la_fold_clocks(cd_circuit*c){CdElectrical*e=c->electrical;
 for(unsigned n=0;n<c->circuit.nodes;n++)if(c->circuit.node[n].type==GC_CLOCK&&c->circuit.node[n].inputs==3){int net=le_root(e->rail_parent,le_pin(n,true,0));
        bool used=false,safe=true;
  for(unsigned k=0;k<c->circuit.nodes;k++)for(unsigned side=0;side<2;side++)for(unsigned p=0;p<(side?(unsigned)gr_gate_outputs(c->circuit.node[k].type):c->circuit.node[k].inputs);p++)if(le_root(e->rail_parent,le_pin(k,side!=0,p))==net){int t=c->circuit.node[k].type;
   if(k==n&&side&&p==0)continue;
            if(t==GC_JUNCTION||t==GC_NET_LABEL)continue;
            if(t==GC_SN76489&&!side&&p==10){used=true;
                continue;
                }safe=false;
            }
  c->runtime.clock_folded[n]=(unsigned char)(used&&safe);
        }
}
