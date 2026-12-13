/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Events are appended only after successful settled solver observations. */
struct CdAnalyser {
 cd_analyser_channel channel[8];
 cd_analyser_event event[CD_ANALYSER_EVENTS];
 cd_analyser_info info;
 unsigned head,used;
 bool seen;
 unsigned short previous;
 double previous_time;
};
/* Restore the initial analyser state. */
static void da_reset(cd_circuit *c) {
 if(!c||!c->analyser)return;
 CdAnalyser *a=c->analyser;a->head=a->used=0;a->seen=false;
 a->info.running=a->info.triggered=a->info.overflow=false;
 a->info.count=0;a->info.now=a->info.trigger_time=a->info.resolution=0;
}
/* Set the simulated analyser configuration. */
bool cd_analyser_configure(cd_circuit *c,const cd_analyser_channel channels[8],unsigned mode,unsigned trigger,double span) {
 if(!c||!channels||mode>2||trigger>=8||!isfinite(span)||span<1e-9||span>100)return fail(c,"Invalid logic analyser settings");
 for(unsigned i=0;i<8;++i)if((channels[i].connected&&channels[i].floating)||(channels[i].connected && (channels[i].node>=cd_node_count(c)||
   channels[i].pin>=(channels[i].output?cd_type_outputs(cd_node_type(c,channels[i].node)):c->circuit.node[channels[i].node].inputs))))return fail(c,"Invalid logic analyser channel");
 if(!c->analyser)c->analyser=calloc(1,sizeof *c->analyser);
 if(!c->analyser)return fail(c,"Cannot allocate logic analyser capture");
 memcpy(c->analyser->channel,channels,sizeof c->analyser->channel);
 c->analyser->info.mode=mode;c->analyser->info.trigger_channel=trigger;c->analyser->info.span=span;da_reset(c);
 if(c->ready)la_fold_clocks(c);
 return true;
}
/* Arm the logic analyser for a new capture. */
bool cd_analyser_arm(cd_circuit *c) {
 if(!c||!c->analyser)return fail(c,"Configure the logic analyser first");
 da_reset(c);memset(c->runtime.clock_folded,0,sizeof c->runtime.clock_folded);c->analyser->info.running=true;return true;
}
/* Stop the active analyser. */
void cd_analyser_stop(cd_circuit *c){if(c&&c->analyser){c->analyser->info.running=false;if(c->ready)la_fold_clocks(c);}}
/* Sample the analyser at the current timepoint. */
static void da_sample(cd_circuit *c) {
 CdAnalyser *a=c->analyser;if(!a||!a->info.running)return;
 double now=c->runtime.time;unsigned short states=0;unsigned char missing=0;
 for(unsigned i=0;i<8;++i) {
   cd_analyser_channel *ch=&a->channel[i];cd_signal_state value=CD_UNKNOWN;
   if(!ch->connected){if(ch->floating)value=CD_UNDRIVEN;else missing|=(unsigned char)(1u<<i);}
   else value=cd_terminal_state(c,ch->node,ch->output,ch->pin);
   states|=(unsigned short)((unsigned)value<<(2*i));
 }
 if(a->seen) {
   a->info.resolution=fmax(a->info.resolution,now-a->previous_time);
   unsigned old=(a->previous>>(2*a->info.trigger_channel))&3u,level=(states>>(2*a->info.trigger_channel))&3u;
   if(a->info.mode&&!a->info.triggered&&!(missing&(1u<<a->info.trigger_channel))&&
      (a->info.mode==1?(old==CD_LOW&&level==CD_HIGH):(old==CD_HIGH&&level==CD_LOW))) {
     a->info.triggered=true;a->info.trigger_time=now;
   }
 }
 a->info.now=now;
 if(!a->seen||a->previous!=states||(a->used&&a->event[(a->head+CD_ANALYSER_EVENTS-1)%CD_ANALYSER_EVENTS].missing!=missing)) {
   unsigned last=(a->head+CD_ANALYSER_EVENTS-1)%CD_ANALYSER_EVENTS;
   if(a->used&&a->event[last].time==now)a->event[last]=(cd_analyser_event){now,states,missing};
   else {
     if(a->used==CD_ANALYSER_EVENTS)a->info.overflow=true;else ++a->used;
     a->event[a->head]=(cd_analyser_event){now,states,missing};a->head=(a->head+1)%CD_ANALYSER_EVENTS;
   }
 }
 a->seen=true;a->previous=states;a->previous_time=now;
 /* Keep one predecessor so a quiet level still covers the left edge. */
 double start=now-a->info.span;
 if(a->info.triggered)start=a->info.trigger_time-a->info.span/2;
 while(a->used>1) {
   unsigned second=(a->head+CD_ANALYSER_EVENTS-a->used+1)%CD_ANALYSER_EVENTS;
   if(a->event[second].time>start)break;
   --a->used;
 }
 a->info.count=a->used;
 if(a->info.triggered&&now>=a->info.trigger_time+a->info.span/2)cd_analyser_stop(c);
}
/* Read the analyser into caller-provided storage. */
unsigned cd_analyser_read(const cd_circuit *c,cd_analyser_event *events,unsigned capacity,cd_analyser_info *info) {
 if(!c||!c->analyser){if(info)memset(info,0,sizeof *info);return 0;}
 const CdAnalyser *a=c->analyser;if(info)*info=a->info;
 unsigned count=a->used<capacity?a->used:capacity;
 if(events)for(unsigned i=0;i<count;++i)events[i]=a->event[(a->head+CD_ANALYSER_EVENTS-a->used+i)%CD_ANALYSER_EVENTS];
 return count;
}
