/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
#include "document.h"
#include "defaults.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern const char *cd_test_directory;
static const char *context;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d [%s] %s\n",__FILE__,__LINE__,context,#x);exit(1);}}while(0)
static void buses(const char *directory) {
 context="bus declarations, attachment and connectivity";EdDocument *d=calloc(1,sizeof *d),*loaded=calloc(1,sizeof *loaded);CHECK(d&&loaded);
 char error[256];unsigned id=0,w0,w1,n0,n7,alias0;int offender;
 CHECK(ed_bus_define(d,&id,"D",7,&offender,error,sizeof error));CHECK(id==1);
 unsigned same=0;CHECK(ed_bus_define(d,&same,"D",7,&offender,error,sizeof error)&&same==id);
 same=0;CHECK(!ed_bus_define(d,&same,"D",3,&offender,error,sizeof error));
 unsigned invalid=0;CHECK(!ed_bus_define(d,&invalid,"D1",7,&offender,error,sizeof error));
 CHECK(ed_bus_add(d,id,100,0,100,320,&w0,error,sizeof error));
 CHECK(ed_bus_add(d,id,300,0,300,320,&w1,error,sizeof error));
 CHECK(ed_bus_entry(d,w0,.25,-1,0,&n0,error,sizeof error));CHECK(ed_bus_entry(d,w0,.75,1,7,&n7,error,sizeof error));
 CHECK(ed_bus_entry(d,w1,.5,-1,0,&alias0,error,sizeof error));
 CHECK(!ed_bus_entry(d,w0,.5,1,8,NULL,error,sizeof error));
 CHECK(!ed_bus_entry(d,CD_MAX_WIRES,.5,1,0,NULL,error,sizeof error));
 float previous=d->node[n0].x;d->node[d->wire[w0].source].x+=64;d->node[d->wire[w0].target].x+=64;ed_bus_sync(d);CHECK(fabsf(d->node[n0].x-previous-64)<.001f);
 CHECK(!ed_bus_define(d,&id,"DATA",3,&offender,error,sizeof error));CHECK(offender==(int)n7&&!strcmp(d->bus[id-1].name,"D"));
 unsigned power=d->nodes;CHECK(ed_place(d,CD_PWR,0,0,error,sizeof error));unsigned ground=d->nodes;CHECK(ed_place(d,CD_GND,0,400,error,sizeof error));
 CHECK(!ed_join(d,power,true,0,d->wire[w0].source,true,0,error,sizeof error));
 CHECK(ed_join(d,power,true,0,n0,false,0,error,sizeof error));CHECK(ed_join(d,ground,true,0,n7,false,0,error,sizeof error));
 unsigned label=d->nodes;CHECK(ed_add(d,CD_NET_LABEL,500,100));strcpy(d->node[label].net_label,"D0");
 CHECK(ed_analyser_bus(d,id,4,7,4,error,sizeof error));EdAnalyser snapshot=d->analyser;
 CHECK(!ed_analyser_bus(d,id,0,7,1,error,sizeof error));CHECK(!memcmp(&snapshot,&d->analyser,sizeof snapshot));
 CHECK(ed_bus_define(d,&id,"DATA",7,&offender,error,sizeof error));CHECK(!strcmp(d->node[n0].net_label,"DATA0")&&!strcmp(d->node[label].net_label,"DATA0"));
 CHECK(!strcmp(d->analyser.slot[7].net,"DATA7"));
 CHECK(ed_bus_valid(d,&offender,error,sizeof error));cd_circuit *c=ed_build(d,error,sizeof error);CHECK(c);CHECK(cd_step(c,0));
 double value;CHECK(cd_get_voltage(c,alias0,false,0,&value));CHECK(fabs(value-5)<1e-6);
 CHECK(cd_get_voltage(c,n7,false,0,&value));CHECK(fabs(value)<1e-6);CHECK(cd_get_voltage(c,label,false,0,&value));CHECK(fabs(value-5)<1e-6);
 cd_analyser_channel channels[8];ed_analyser_channels(d,channels);CHECK(channels[7].connected&&!channels[6].connected&&channels[6].floating);
 cd_destroy(c);d->analyser.span=.001;strcpy(d->title,"Bus regression");
 context="bus save/load and transactional validation";char path[ED_PATH_MAX];snprintf(path,sizeof path,"%s/bus-roundtrip.lg",directory);
 CHECK(ed_save(d,path,error,sizeof error));CHECK(ed_load(loaded,path,error,sizeof error));CHECK(loaded->wire[w0].bus==id&&loaded->node[n7].bus_member==7);
 CHECK(!strcmp(loaded->bus[id-1].name,"DATA"));CHECK(!memcmp(&loaded->analyser,&d->analyser,sizeof d->analyser));
 const char invalid_data[]="LG1\nnode NET_LABEL 1 0 0\nnet-label 0 D0\n# bus-entry 0 7 0 0.5 -1\n";
 CHECK(!ed_load_bytes(loaded,invalid_data,sizeof invalid_data-1,error,sizeof error));CHECK(!strcmp(loaded->title,"Bus regression"));
 unsigned extra=0;CHECK(ed_bus_define(d,&extra,"B",15,&offender,error,sizeof error));CHECK(ed_analyser_bus(d,extra,8,15,0,error,sizeof error));
 CHECK(!ed_bus_define(d,&extra,"B",7,&offender,error,sizeof error));
 /* Deleting a trunk converts its connector contacts to loose junctions. */
 memmove(&d->wire[w0],&d->wire[w0+1],(--d->wires-w0)*sizeof d->wire[0]);ed_bus_prune(d);CHECK(!d->node[n0].bus_segment&&d->node[n0].type==CD_JUNCTION);
 CHECK(ed_bus_valid(d,&offender,error,sizeof error));remove(path);free(loaded);free(d);
}
static cd_circuit *clock_circuit(unsigned *clock,unsigned *invert,unsigned *floating) {
 cd_circuit *c=cd_create();CHECK(c);int p=cd_add(c,CD_PWR,0,false,0),g=cd_add(c,CD_GND,0,false,0);
 int clk=cd_add(c,CD_CLOCK,3,false,1000000),inv=cd_add(c,CD_NOT,3,false,0),fl=cd_add(c,CD_NET_LABEL,1,false,0);CHECK(p>=0&&g>=0&&clk>=0&&inv>=0&&fl>=0);
 cd_logic_model model;cd_logic_generic(&model);for(unsigned pin=0;pin<CD_LOGIC_INPUTS;++pin)model.tplh_ns[pin]=model.tphl_ns[pin]=0;CHECK(cd_logic_configure(c,inv,&model));
 for(unsigned pin=0;pin<2;++pin)CHECK(cd_connect(c,p,0,clk,pin));
 CHECK(cd_connect(c,g,0,clk,2));
 CHECK(cd_connect(c,clk,0,inv,0));CHECK(cd_connect(c,p,0,inv,1));CHECK(cd_connect(c,g,0,inv,2));CHECK(cd_reset(c));
 *clock=(unsigned)clk;*invert=(unsigned)inv;*floating=(unsigned)fl;return c;
}
static void capture(void) {
 context="solver-event capture and four-state channels";unsigned clock,invert,floating;cd_circuit *c=clock_circuit(&clock,&invert,&floating);
 int uncertain=cd_add(c,CD_NOT,3,false,0),mid=cd_add(c,CD_PWR,0,false,0);CHECK(uncertain>=0&&mid>=0);
 CHECK(cd_power_configure(c,mid,2.5));CHECK(cd_connect(c,mid,0,uncertain,0));CHECK(cd_connect(c,0,0,uncertain,1));CHECK(cd_connect(c,1,0,uncertain,2));CHECK(cd_reset(c));
 cd_analyser_channel channel[8]={{0}};channel[0]=(cd_analyser_channel){clock,0,true,true,false};channel[1]=(cd_analyser_channel){invert,0,true,true,false};channel[2]=(cd_analyser_channel){floating,0,false,true,false};channel[4]=(cd_analyser_channel){(unsigned)uncertain,0,true,true,false};channel[5].floating=true;
 CHECK(cd_analyser_configure(c,channel,0,0,.001));CHECK(cd_analyser_arm(c));CHECK(cd_step(c,10e-6));
 cd_analyser_event *events=malloc(CD_ANALYSER_EVENTS*sizeof *events);CHECK(events);cd_analyser_info info;
 unsigned n=cd_analyser_read(c,events,CD_ANALYSER_EVENTS,&info);CHECK(n>=19&&info.running&&!info.overflow);CHECK(info.resolution<=.50001e-6);
 for(unsigned i=0;i<n;++i){CHECK(((events[i].states&3)^((events[i].states>>2)&3))==1);CHECK(((events[i].states>>4)&3)==CD_UNDRIVEN);CHECK(events[i].missing&(1u<<3));CHECK(((events[i].states>>8)&3)==CD_UNKNOWN);CHECK(((events[i].states>>10)&3)==CD_UNDRIVEN&&!(events[i].missing&(1u<<5)));if(i)CHECK(events[i].time>events[i-1].time);}
 context="propagation transitions inside one caller step";cd_logic_model delayed;cd_logic_generic(&delayed);CHECK(cd_logic_configure(c,invert,&delayed));CHECK(cd_reset(c));
 CHECK(cd_analyser_configure(c,channel,0,0,.001));CHECK(cd_analyser_arm(c));CHECK(cd_step(c,10e-6));
 n=cd_analyser_read(c,events,CD_ANALYSER_EVENTS,&info);bool ten_ns=false;
 for(unsigned i=1;i<n;++i)if(fabs(events[i].time-events[i-1].time-10e-9)<1e-12)ten_ns=true;
 CHECK(ten_ns);
 context="single edge trigger and stop/reset semantics";CHECK(cd_analyser_configure(c,channel,1,0,4e-6));CHECK(cd_analyser_arm(c));CHECK(cd_step(c,10e-6));
 cd_analyser_read(c,events,CD_ANALYSER_EVENTS,&info);CHECK(info.triggered&&!info.running);CHECK(fabs(info.now-info.trigger_time-2e-6)<1e-9);
 double stopped=info.now;CHECK(cd_step(c,5e-6));cd_analyser_read(c,NULL,0,&info);CHECK(info.now==stopped);
 CHECK(!cd_analyser_configure(c,channel,0,0,NAN));cd_analyser_read(c,NULL,0,&info);CHECK(info.now==stopped);
 CHECK(cd_analyser_configure(c,channel,1,0,1.25e-6));CHECK(cd_analyser_arm(c));CHECK(cd_step(c,10e-6));
 cd_analyser_read(c,NULL,0,&info);CHECK(info.triggered&&!info.running&&fabs(info.now-info.trigger_time-.625e-6)<1e-12);
 context="bounded capture overflow is explicit";CHECK(cd_analyser_configure(c,channel,0,0,.1));CHECK(cd_analyser_arm(c));CHECK(cd_step(c,.003));
 CHECK(cd_analyser_read(c,events,CD_ANALYSER_EVENTS,&info)==CD_ANALYSER_EVENTS&&info.overflow);CHECK(cd_reset(c));cd_analyser_read(c,NULL,0,&info);CHECK(!info.running&&info.count==0&&!info.overflow);
 free(events);cd_destroy(c);
}
int main(int argc,char **argv){context="arguments";CHECK(argc==2);cd_test_directory=argv[1];ed_defaults_reset();buses(argv[1]);capture();puts("Bus/analyser tests passed: declarations, ranges, movement, isolation, aliases, roundtrip, transition capture, trigger, X/Z/missing and overflow");return 0;}
