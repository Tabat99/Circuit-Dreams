/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Bus connectivity, validation, and design-file metadata. */
#include "../src/record_scan.h"
/* Included by document.c. Bus trunks carry no electrical signal themselves. */
static bool eb_name(const char *name) {
 size_t n=0;for(;name[n];++n) {
  unsigned char c=(unsigned char)name[n];if(n>=31||!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_'||(n&&c>='0'&&c<='9')))return false;
 }return n&&!(name[n-1]>='0'&&name[n-1]<='9');
}
/* Parse a bit index from a net name with the bus prefix. */
static int eb_member(const char *name,const char *prefix) {
 size_t n=strlen(prefix);if(strncmp(name,prefix,n)||!name[n])return -1;
 const char *p=name+n;if(p[0]=='0'&&p[1])return -1;
 unsigned value=0;for(;*p;++p){if(*p<'0'||*p>'9')return -1;value=value*10+(unsigned)(*p-'0');if(value>=ED_BUS_MEMBERS)return -1;}
 return (int)value;
}
/* Find the wire associated with a stored bus segment identifier. */
static const EdWire *eb_segment(const EdDocument *d,unsigned id) {
 for(unsigned i=0;i<d->wires;++i)if(d->wire[i].bus&&d->wire[i].bus_segment==id)return &d->wire[i];
 return NULL;
}
/* Calculate a position on the bus route from a fractional distance. */
static void eb_point(EdPoint *p,unsigned *count,float x,float y) {
 if(*count&&fabsf(p[*count-1].x-x)<.001f&&fabsf(p[*count-1].y-y)<.001f)return;
 if(*count<ED_WIRE_VERTICES)p[(*count)++]=(EdPoint){x,y};
}
/* Expand a stored bus route into schematic points. */
unsigned ed_bus_path(const EdDocument *d,const EdWire *w,EdPoint p[ED_WIRE_VERTICES]) {
 if(w->source>=d->nodes||w->target>=d->nodes||w->points>ED_WIRE_POINTS)return 0;
 const EdNode *a=&d->node[w->source],*b=&d->node[w->target];unsigned count=0;eb_point(p,&count,a->x,a->y);
 if(w->points) {
  for(unsigned i=0;i<=w->points;++i) {
   EdPoint next=i<w->points?w->point[i]:(EdPoint){b->x,b->y};
   eb_point(p,&count,next.x,p[count-1].y);eb_point(p,&count,next.x,next.y);
  }
 } else if(w->route_axis==2) {eb_point(p,&count,a->x,w->route);eb_point(p,&count,b->x,w->route);eb_point(p,&count,b->x,b->y);}
 else if(fabsf(a->x-b->x)<.001f||fabsf(a->y-b->y)<.001f)eb_point(p,&count,b->x,b->y);
 else {float x=w->route_axis==1?w->route:roundf((a->x+b->x)/32)*16;
  eb_point(p,&count,x,a->y);eb_point(p,&count,x,b->y);eb_point(p,&count,b->x,b->y);}
 return count;
}
/* Compute the position of a connector along its bus trunk. */
static void eb_attach(const EdDocument *d,const EdNode *node,float *x,float *y,float *dx,float *dy) {
 const EdWire *w=eb_segment(d,node->bus_segment);*x=node->x;*y=node->y+44;*dx=0;*dy=1;if(!w)return;
 EdPoint p[ED_WIRE_VERTICES];unsigned n=ed_bus_path(d,w,p);double total=0;
 for(unsigned i=1;i<n;++i)total+=hypot(p[i].x-p[i-1].x,p[i].y-p[i-1].y);
 double position=total*node->bus_fraction;
 for(unsigned i=1;i<n;++i) {
  double length=hypot(p[i].x-p[i-1].x,p[i].y-p[i-1].y);if(!length)continue;
  if(position<=length||i==n-1){*dx=(p[i].x-p[i-1].x)/(float)length;*dy=(p[i].y-p[i-1].y)/(float)length;
   double t=fmin(1,position/length);*x=p[i-1].x+(float)t*(p[i].x-p[i-1].x);*y=p[i-1].y+(float)t*(p[i].y-p[i-1].y);return;}
  position-=length;
 }
}
/* Calculate a connector's position on its trunk and the local route direction. */
void ed_bus_connection(const EdDocument *d,unsigned n,float *x,float *y,float *dx,float *dy){eb_attach(d,&d->node[n],x,y,dx,dy);}
/* Synchronise the bus with its saved or runtime state. */
void ed_bus_sync(EdDocument *d) {
 for(unsigned n=0;n<d->nodes;++n)if(d->node[n].bus_segment) {
  EdNode *node=&d->node[n];float x,y,dx,dy;eb_attach(d,node,&x,&y,&dx,&dy);
  /* Ordinary-wire pin is 32 units normal and 32 units along the trunk. */
  float side=(float)node->bus_side;node->x=x+32*side*dy-32*dx;node->y=y-32*side*dx-32*dy-44;
  node->rotation=node->mirror=0;
 }
}
/* Check whether the bus meets its limits. */
bool ed_bus_valid(const EdDocument *d,int *bad_node,char *error,size_t cap) {
 if(bad_node)*bad_node=-1;
 if(!d||d->nodes>CD_MAX_NODES||d->wires>CD_MAX_WIRES)return bad(error,cap,"Invalid document limits");
 for(unsigned id=0;id<ED_MAX_BUSES;++id)if(*d->bus[id].name) {
  if(!memchr(d->bus[id].name,0,sizeof d->bus[id].name)||!eb_name(d->bus[id].name)||d->bus[id].maximum>=ED_BUS_MEMBERS)return bad(error,cap,"Invalid bus name or range");
  for(unsigned j=0;j<id;++j)if(!strcmp(d->bus[id].name,d->bus[j].name))return bad(error,cap,"Duplicate bus declaration");
 }
 for(unsigned i=0;i<d->wires;++i) {
  const EdWire *w=&d->wire[i];if(w->source>=d->nodes||w->target>=d->nodes||w->points>ED_WIRE_POINTS)return bad(error,cap,"Invalid wire endpoint or path");
  if(w->bus) {
   if(w->bus>ED_MAX_BUSES||!*d->bus[w->bus-1].name||!w->bus_segment||w->bus_segment==~0u||
      d->node[w->source].bus_anchor!=w->bus||d->node[w->target].bus_anchor!=w->bus)return bad(error,cap,"Invalid bus trunk endpoints");
   for(unsigned j=0;j<i;++j)if(d->wire[j].bus_segment==w->bus_segment)return bad(error,cap,"Duplicate bus segment id");
  } else if(d->node[w->source].bus_anchor||d->node[w->target].bus_anchor)return bad(error,cap,"Use a bus connector; ordinary wires cannot join a bus trunk");
 }
 for(unsigned i=0;i<d->nodes;++i) {
  const EdNode *n=&d->node[i];if(n->bus_anchor && (n->type!=CD_JUNCTION||n->bus_anchor>ED_MAX_BUSES||!*d->bus[n->bus_anchor-1].name))return bad(error,cap,"Invalid bus anchor");
  if(n->bus_segment) {
   const EdWire *w=eb_segment(d,n->bus_segment);char name[48];
   if(!w||n->type!=CD_NET_LABEL||n->bus_member>d->bus[w->bus-1].maximum||!isfinite(n->bus_fraction)||n->bus_fraction<0||n->bus_fraction>1||(n->bus_side!=-1&&n->bus_side!=1)) {
    if(bad_node)*bad_node=(int)i;
    return bad(error,cap,"Bus connector is missing its trunk or is outside its range");
   }
   snprintf(name,sizeof name,"%s%u",d->bus[w->bus-1].name,n->bus_member);
   if(strcmp(name,n->net_label))return bad(error,cap,"Bus connector label disagrees with its member");
  }
 }
 if(d->analyser.mode>2||d->analyser.trigger>=8||!isfinite(d->analyser.span)||(d->analyser.span!=0&&(d->analyser.span<1e-9||d->analyser.span>100)))return bad(error,cap,"Invalid analyser settings");
 for(unsigned i=0;i<8;++i) {
  const EdAnalyserSlot *s=&d->analyser.slot[i];
  if(!memchr(s->net,0,sizeof s->net)||(*s->net&&!cd_net_name_valid(s->net)))return bad(error,cap,"Invalid analyser net name");
  if(s->bus&&(s->bus>ED_MAX_BUSES||!*d->bus[s->bus-1].name||s->member>d->bus[s->bus-1].maximum))return bad(error,cap,"Analyser bus member outside the declared range");
  if(s->bus){char name[48];snprintf(name,sizeof name,"%s%u",d->bus[s->bus-1].name,s->member);if(s->terminal||strcmp(name,s->net))return bad(error,cap,"Analyser bus label disagrees with its assigned member");}
 }
 return true;
}
/* Create or update a named bus declaration. */
bool ed_bus_define(EdDocument *d,unsigned *id,const char *name,unsigned maximum,int *offender,char *error,size_t cap) {
 if(offender)*offender=-1;
 if(!d||!id||!eb_name(name)||maximum>=ED_BUS_MEMBERS)return bad(error,cap,"Bus: use a name ending in a letter/underscore, and a last index 0..255");
 char target_name[32];snprintf(target_name,sizeof target_name,"%s",name);name=target_name;
 unsigned at=*id;
 for(unsigned i=0;i<ED_MAX_BUSES;++i)if(*d->bus[i].name&&!strcmp(d->bus[i].name,name)&&i+1!=at) {
  if(!at){if(d->bus[i].maximum!=maximum)return bad(error,cap,"This named bus already has a different range");*id=i+1;return true;}
  return bad(error,cap,"Bus name already exists; implicit merging is not allowed");
 }
 if(!at){for(unsigned i=0;i<ED_MAX_BUSES;++i)if(!*d->bus[i].name){at=i+1;break;}}
 if(!at||at>ED_MAX_BUSES)return bad(error,cap,"Bus declaration limit reached");
 EdBus old=d->bus[at-1];
 for(unsigned i=0;i<d->nodes;++i)if(d->node[i].type==CD_NET_LABEL) {
  int member=*old.name?eb_member(d->node[i].net_label,old.name):-1;
  if(member>=0&&(unsigned)member<=old.maximum&&(unsigned)member>maximum){if(offender)*offender=(int)i;return bad(error,cap,"Range would exclude this connected member; select a larger range");}
  if(*old.name&&strcmp(old.name,name)&&eb_member(d->node[i].net_label,name)>=0)return bad(error,cap,"Rename would merge with existing named nets");
 }
 for(unsigned i=0;i<8;++i) {
  const EdAnalyserSlot *s=&d->analyser.slot[i];int m=*old.name?eb_member(s->net,old.name):-1;
  if((s->bus==at&&s->member>maximum)||(m>=0&&(unsigned)m<=old.maximum&&(unsigned)m>maximum))return bad(error,cap,"Range would exclude an assigned analyser channel");
 }
 snprintf(d->bus[at-1].name,sizeof d->bus[at-1].name,"%s",name);d->bus[at-1].maximum=maximum;
 for(unsigned i=0;i<d->nodes;++i)if(d->node[i].type==CD_NET_LABEL&&*old.name) {
  int m=eb_member(d->node[i].net_label,old.name);if(m>=0&&(unsigned)m<=old.maximum)snprintf(d->node[i].net_label,sizeof d->node[i].net_label,"%s%u",name,(unsigned)m);
 }
 for(unsigned i=0;i<8;++i) {
  EdAnalyserSlot *s=&d->analyser.slot[i];int m=*old.name?eb_member(s->net,old.name):-1;
  if(s->bus==at||(m>=0&&(unsigned)m<=old.maximum)){if(!s->bus)s->member=(unsigned)m;s->bus=at;snprintf(s->net,sizeof s->net,"%s%u",name,s->member);}
 }
 *id=at;return true;
}
/* Add a bus trunk with its endpoint nodes. */
bool ed_bus_add(EdDocument *d,unsigned id,float x,float y,float tx,float ty,unsigned *wire,char *error,size_t cap) {
 if(!d||!id||id>ED_MAX_BUSES||!*d->bus[id-1].name)return bad(error,cap,"Invalid bus declaration");
 if(!ed_limits_check(d->nodes + 2, d->wires + 1, error, cap))return false;
 if(!isfinite(x)||!isfinite(y)||!isfinite(tx)||!isfinite(ty)||fabs(x)>100000||fabs(y)>100000||fabs(tx)>100000||fabs(ty)>100000)return bad(error,cap,"Invalid bus geometry");
 if(fabsf(x-tx)<.001f&&fabsf(y-ty)<.001f)return bad(error,cap,"Bus endpoints must be different");
 if(d->next_bus_segment>=~0u-1u)return bad(error,cap,"Bus segment id limit reached");
 unsigned a=d->nodes;ed_add(d,CD_JUNCTION,x,y);ed_add(d,CD_JUNCTION,tx,ty);d->node[a].bus_anchor=d->node[a+1].bus_anchor=id;
 EdWire w={0};w.source=a;w.target=a+1;w.flags=2;w.bus=id;w.bus_segment=++d->next_bus_segment;
 if(wire)*wire=d->wires;
 d->wire[d->wires++]=w;return true;
}
/* Add a bus connector at the specified position and bit. */
bool ed_bus_entry(EdDocument *d,unsigned wire,double fraction,int side,unsigned member,unsigned *node,char *error,size_t cap) {
 if(!d||wire>=d->wires||!d->wire[wire].bus||d->wire[wire].bus>ED_MAX_BUSES||!d->wire[wire].bus_segment||!isfinite(fraction)||fraction<0||fraction>1||(side!=-1&&side!=1))return bad(error,cap,"A bus connector must be attached to a bus trunk");
 EdWire *w=&d->wire[wire];char prefix[32];memcpy(prefix,d->bus[w->bus-1].name,sizeof prefix);
 if(!memchr(prefix,0,sizeof prefix)||!*prefix)return bad(error,cap,"Bus declaration is missing");
 if(member>d->bus[w->bus-1].maximum)return bad(error,cap,"Member is outside this bus range");
 if(!ed_limits_check(d->nodes + 1, d->wires, error, cap))return false;
 if(!ed_add(d,CD_NET_LABEL,0,0))return bad(error,cap,"No room for bus connector");
 unsigned n=d->nodes-1;EdNode *entry=&d->node[n];entry->bus_segment=w->bus_segment;entry->bus_member=member;entry->bus_fraction=fraction;entry->bus_side=side;
 snprintf(entry->net_label,sizeof entry->net_label,"%s%u",prefix,member);ed_bus_sync(d);if(node)*node=n;return true;
}
/* Assign a contiguous range of bus bits to analyser channels. */
bool ed_analyser_bus(EdDocument *d,unsigned bus,unsigned first,unsigned last,unsigned slot,char *error,size_t cap) {
 if(!bus||bus>ED_MAX_BUSES||!*d->bus[bus-1].name||first>last||last>d->bus[bus-1].maximum||slot>=8||last-first+1>8-slot)return bad(error,cap,"Bus range does not fit the eight analyser slots");
 char prefix[32];memcpy(prefix,d->bus[bus-1].name,sizeof prefix);
 for(unsigned i=first;i<=last;++i){EdAnalyserSlot *s=&d->analyser.slot[slot+i-first];memset(s,0,sizeof *s);s->bus=bus;s->member=i;snprintf(s->net,sizeof s->net,"%s%u",prefix,i);}return true;
}
/* Build simulator probe assignments from the configured editor channels. */
void ed_analyser_channels(const EdDocument *d,cd_analyser_channel channel[8]) {
 memset(channel,0,8*sizeof *channel);
 for(unsigned i=0;i<8;++i){const EdAnalyserSlot *s=&d->analyser.slot[i];
  if(s->terminal&&s->node<d->nodes&&!d->node[s->node].bus_anchor&&s->pin<(s->output?ed_outputs(d->node[s->node].type):d->node[s->node].inputs))channel[i]=(cd_analyser_channel){s->node,s->pin,s->output,true,false};
  else if(!s->terminal&&*s->net) {
   for(unsigned n=0;n<d->nodes;++n)if(d->node[n].type==CD_NET_LABEL&&!strcmp(d->node[n].net_label,s->net)){channel[i]=(cd_analyser_channel){n,0,false,true,false};break;}
   if(!channel[i].connected)for(unsigned b=0;b<ED_MAX_BUSES;++b)if(*d->bus[b].name){int member=eb_member(s->net,d->bus[b].name);if(member>=0&&(unsigned)member<=d->bus[b].maximum)channel[i].floating=true;}
  }
 }
}
/* Remove unused bus entries. */
void ed_bus_prune(EdDocument *d) {
 /* A deleted trunk removes its connector symbol; retain attached ordinary wires as loose ends. */
 for(unsigned i=d->nodes;i>0;--i)if(d->node[i-1].bus_segment&&!eb_segment(d,d->node[i-1].bus_segment)) {
  EdNode *n=&d->node[i-1];n->bus_segment=n->bus_member=0;n->bus_side=0;n->bus_fraction=0;n->type=CD_JUNCTION;n->inputs=1;
  n->y+=44;n->net_label[0]=0;
 }
 for(unsigned n=0;n<d->nodes;++n)if(d->node[n].bus_anchor) {
  bool used=false;for(unsigned w=0;w<d->wires;++w)used|=d->wire[w].bus&&(d->wire[w].source==n||d->wire[w].target==n);
  if(!used)d->node[n].bus_anchor=0;
 }
 for(unsigned b=0;b<ED_MAX_BUSES;++b)if(*d->bus[b].name) {
  bool used=false;
  for(unsigned w=0;w<d->wires;++w)used|=d->wire[w].bus==b+1;
  for(unsigned n=0;n<d->nodes;++n)if(d->node[n].type==CD_NET_LABEL){int member=eb_member(d->node[n].net_label,d->bus[b].name);used|=member>=0&&(unsigned)member<=d->bus[b].maximum;}
  for(unsigned i=0;i<8;++i){int member=eb_member(d->analyser.slot[i].net,d->bus[b].name);used|=d->analyser.slot[i].bus==b+1||(member>=0&&(unsigned)member<=d->bus[b].maximum);}
  if(!used)memset(&d->bus[b],0,sizeof d->bus[b]);
 }
}
/* Read the bus into caller-provided storage. */
static int eb_read(EdDocument *d,const char *line,unsigned *seen) {
 unsigned a,b,c,e,f,g,h;int side;double t;char name[48],tail;
 if(!strncmp(line,"# bus-def ",10)) {
  if(cd_record_scan(line,"# bus-def %u %31s %u %c",&a,name,&b,&tail)!=3||!a||a>ED_MAX_BUSES||*d->bus[a-1].name||!eb_name(name)||b>=ED_BUS_MEMBERS)return -1;
  snprintf(d->bus[a-1].name,sizeof d->bus[a-1].name,"%.31s",name);d->bus[a-1].maximum=b;return 1;
 }
 if(!strncmp(line,"# bus-trunk ",12)) {
  if(cd_record_scan(line,"# bus-trunk %u %u %u %c",&a,&b,&c,&tail)!=3||a>=d->wires||!b||b>ED_MAX_BUSES||!c||c==~0u||d->wire[a].bus)return -1;
  EdWire *w=&d->wire[a];if(w->source>=d->nodes||w->target>=d->nodes||d->node[w->source].type!=CD_JUNCTION||d->node[w->target].type!=CD_JUNCTION)return -1;
  w->bus=b;w->bus_segment=c;d->node[w->source].bus_anchor=d->node[w->target].bus_anchor=b;
  if(c>d->next_bus_segment)d->next_bus_segment=c;
  return 1;
 }
 if(!strncmp(line,"# bus-entry ",12)) {
  if(cd_record_scan(line,"# bus-entry %u %u %u %lf %d %c",&a,&b,&c,&t,&side,&tail)!=5||a>=d->nodes||d->node[a].bus_segment||!b)return -1;
  d->node[a].bus_segment=b;d->node[a].bus_member=c;d->node[a].bus_fraction=t;d->node[a].bus_side=side;return 1;
 }
 if(!strncmp(line,"# analyser ",11)) {
  if((*seen&256)||cd_record_scan(line,"# analyser %u %u %lf %c",&a,&b,&t,&tail)!=3)return -1;
  *seen|=256;d->analyser.mode=a;d->analyser.trigger=b;d->analyser.span=t;return 1;
 }
 if(!strncmp(line,"# analyser-slot ",16)) {
  if(cd_record_scan(line,"# analyser-slot %u %u %u %u %u %u %u %47s %c",&a,&b,&c,&e,&f,&g,&h,name,&tail)!=8||a>=8||b>1||f>1||(*seen&(1u<<a)))return -1;
  *seen|=1u<<a;EdAnalyserSlot *s=&d->analyser.slot[a];s->terminal=b!=0;s->node=c;s->pin=e;s->output=f!=0;s->bus=g;s->member=h;
  if(strcmp(name,"-"))snprintf(s->net,sizeof s->net,"%s",name);
  return 1;
 }
 if(!strncmp(line,"# bus-",6)||!strncmp(line,"# analyser",10))return -1;
 return 0;
}
/* Write the bus. */
static bool eb_write(const EdDocument *d,FILE *f) {
 bool ok=true;
 for(unsigned i=0;i<ED_MAX_BUSES;++i)if(*d->bus[i].name)ok&=fprintf(f,"# bus-def %u %s %u\n",i+1,d->bus[i].name,d->bus[i].maximum)>0;
 for(unsigned i=0;i<d->wires;++i)if(d->wire[i].bus)ok&=fprintf(f,"# bus-trunk %u %u %u\n",i,d->wire[i].bus,d->wire[i].bus_segment)>0;
 for(unsigned i=0;i<d->nodes;++i)if(d->node[i].bus_segment)ok&=fprintf(f,"# bus-entry %u %u %u %.17g %d\n",i,d->node[i].bus_segment,d->node[i].bus_member,d->node[i].bus_fraction,d->node[i].bus_side)>0;
 bool configured=d->analyser.span!=0;for(unsigned i=0;i<8;++i)configured|=*d->analyser.slot[i].net||d->analyser.slot[i].terminal;
 if(configured) {
  ok&=fprintf(f,"# analyser %u %u %.17g\n",d->analyser.mode,d->analyser.trigger,d->analyser.span>0?d->analyser.span:.01)>0;
  for(unsigned i=0;i<8;++i){const EdAnalyserSlot *s=&d->analyser.slot[i];ok&=fprintf(f,"# analyser-slot %u %u %u %u %u %u %u %s\n",i,s->terminal?1:0,s->node,s->pin,s->output?1:0,s->bus,s->member,*s->net?s->net:"-")>0;}
 }
 return ok;
}
