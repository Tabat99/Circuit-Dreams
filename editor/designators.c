/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Reference designator syntax, allocation, and renumbering. */
#include "designators.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static const char *keys[ED_PREFIX_COUNT]={"Resistors","ResistorNetworks","Capacitors","Inductors","Diodes","Transistors","ICs","Switches","Connectors","Batteries","Crystals","Fuses","Instruments","Transformers"};
static const char *labels[ED_PREFIX_COUNT]={"Resistors + pots","Resistor networks","Capacitors","Inductors","Diodes + LEDs","Transistors","ICs + logic gates","Switches","Connectors","Batteries","Crystals + oscillators","Fuses","Instruments","Transformers"};
static const EdPrefixes defaults={ {"R","RN","C","L","D","Q","IC","SW","J","BT","X","F","M","T"} };
static EdPrefixes active={ {"R","RN","C","L","D","Q","IC","SW","J","BT","X","F","M","T"} };
/* Save the failure message and return false. */
static bool fail(char *error,size_t cap,const char *msg){if(error&&cap)snprintf(error,cap,"%s",msg);return false;}
/* Normalise an ASCII letter to uppercase. */
static int upper(int c){return c>='a'&&c<='z'?c-'a'+'A':c;}
/* Compare two designators values for equality. */
static bool equal(const char *a,const char *b){while(*a&&*b){if(upper((unsigned char)*a++)!=upper((unsigned char)*b++))return false;}return *a==*b;}
/* Handle a key press in the prefix. */
const char *ed_prefix_key(unsigned c){return c<ED_PREFIX_COUNT?keys[c]:"";}
/* Return the displayed prefix label. */
const char *ed_prefix_label(unsigned c){return c<ED_PREFIX_COUNT?labels[c]:"";}
/* Return the visible name of a reference-designator filter. */
const char *ed_ref_filter_label(int f){return f==-1?"All components":f<0?"":f<ED_PREFIX_COUNT?labels[f]:f==ED_REF_RESISTORS_ONLY?"Ordinary resistors only":f==ED_REF_POTS_ONLY?"Pots only":f==ED_REF_BUS_ONLY?"Bussed networks only":f==ED_REF_ISOLATED_ONLY?"Isolated networks only":"";}
/* Prepare the default prefix settings. */
void ed_prefix_defaults(EdPrefixes *p){*p=defaults;}
/* Set the active prefix table for automatic designators. */
void ed_prefix_use(const EdPrefixes *p){EdPrefixes next=*p;if(ed_prefix_validate(&next,NULL,0))active=next;}
/* Return the active reference-designator prefix table. */
const EdPrefixes *ed_prefix_current(void){return &active;}
/* Validate the prefix. */
bool ed_prefix_validate(EdPrefixes *p,char *error,size_t cap){
 for(unsigned c=0;c<ED_PREFIX_COUNT;c++){
  if(!memchr(p->value[c],0,3)||!p->value[c][0]){if(error&&cap)snprintf(error,cap,"%s: use 1 or 2 letters",keys[c]);return false;}
  for(unsigned k=0;p->value[c][k];k++){int ch=upper((unsigned char)p->value[c][k]);if(ch<'A'||ch>'Z'){if(error&&cap)snprintf(error,cap,"%s: letters A-Z only",keys[c]);return false;}p->value[c][k]=(char)ch;}
  for(unsigned other=0;other<c;other++)if(equal(p->value[c],p->value[other])){if(error&&cap)snprintf(error,cap,"%s and %s both use %s",keys[c],keys[other],p->value[c]);return false;}
 }return true;
}
/* Parse only [Prefixes]; unrelated INI sections are retained by the editor writer. */
bool ed_prefix_parse(EdPrefixes *p,const char *text,char *error,size_t cap){
 EdPrefixes next=defaults;bool section=false,seen[ED_PREFIX_COUNT]={false};unsigned line_no=0;
 if(!text)return fail(error,cap,"Missing settings text");
 if(!strncmp(text,"\xef\xbb\xbf",3))text+=3;
 while(*text){char line[512];size_t n=0;line_no++;while(text[n]&&text[n]!='\n')n++;if(n>=sizeof line){if(error&&cap)snprintf(error,cap,"Settings line %u is too long",line_no);return false;}memcpy(line,text,n);line[n]=0;text+=n+!!text[n];
  char *s=line;while(*s==' '||*s=='\t'||*s=='\r')s++;char *end=s+strlen(s);while(end>s&&(end[-1]==' '||end[-1]=='\t'||end[-1]=='\r'))*--end=0;
  if(!*s||*s=='#'||*s==';')continue;
  if(*s=='['){char *close=strchr(s,']');if(!close)return fail(error,cap,"Invalid settings section");*close=0;section=equal(s+1,"Prefixes");continue;}
  if(!section)continue;
  char *eq=strchr(s,'=');if(!eq)return fail(error,cap,"Expected PrefixName=XX in [Prefixes]");*eq++=0;end=s+strlen(s);while(end>s&&(end[-1]==' '||end[-1]=='\t'))*--end=0;
  while(*eq==' '||*eq=='\t')eq++;
  char *comment=strpbrk(eq,";#");if(comment)*comment=0;end=eq+strlen(eq);while(end>eq&&(end[-1]==' '||end[-1]=='\t'||end[-1]=='\r'))*--end=0;
  unsigned c=0;while(c<ED_PREFIX_COUNT&&!equal(s,keys[c]))c++;
  if(c==ED_PREFIX_COUNT){if(error&&cap)snprintf(error,cap,"Unknown prefix entry: %.40s",s);return false;}
  if(seen[c]||strlen(eq)<1||strlen(eq)>2){if(error&&cap)snprintf(error,cap,"%s: duplicate entry or invalid prefix length",keys[c]);return false;}
  seen[c]=true;snprintf(next.value[c],3,"%s",eq);
 }
 if(!ed_prefix_validate(&next,error,cap))return false;
 *p=next;return true;
}
/* Map a component type to its reference-designator category. */
int ed_ref_category(cd_type t){
 if(cd_is_power_rail(t)||cd_is_ground_rail(t)||t==CD_SUPPLY_TAP||t==CD_GROUND_TAP||t==CD_NOTE||t==CD_NET_LABEL||t==CD_JUNCTION||!ed_available(t))return -1;
 if(cd_resistor_elements(t))return ED_REF_RN;
 if(cd_is_resistor(t)||t==CD_POTENTIOMETER)return ED_REF_R;
 if(t==CD_CAPACITOR||t==CD_CAPACITOR_POL)return ED_REF_C;
 if(cd_is_regulator(t))return ED_REF_IC;
 if(t==CD_TRANSFORMER)return ED_REF_T;
 if(t==CD_AC_SOURCE)return ED_REF_X;
 if(t==CD_INDUCTOR)return ED_REF_L;
 if(cd_is_diode(t)||t==CD_LED||t==CD_LED2||t==CD_LED8||cd_is_display7(t))return ED_REF_D;
 if(cd_is_transistor(t))return ED_REF_Q;
 if(cd_header_pins(t))return ED_REF_J;
 if(t==CD_BATTERY)return ED_REF_BT;
 if(t==CD_CRYSTAL||t==CD_CLOCK)return ED_REF_X;
 if(t==CD_SWITCH||t==CD_SWITCH2||t==CD_SWITCH3||t==CD_SPDT||cd_dip_positions(t)||cd_is_push_button(t))return ED_REF_SW;
 if(t==CD_PSG_PLAYER||t==CD_AUDIO_OUTPUT||t==CD_SPEAKER)return ED_REF_M;
 if(t==CD_SCOPE||t==CD_VOLTMETER||t==CD_AMMETER||t==CD_I2CMASTER)return ED_REF_M;
 return ED_REF_IC;
}
/* Canonicalise and validate a reference designator. */
bool ed_ref_normalize(const char *s,char out[ED_DESIGNATOR_BYTES]){
 char prefix[3]={0};unsigned k=0,number=0;
 if(!s||!*s)return false;
 while((upper((unsigned char)*s)>='A')&&(upper((unsigned char)*s)<='Z')){if(k==2)return false;prefix[k++]=(char)upper((unsigned char)*s++);}
 if(!k||!*s)return false;
 while(*s){unsigned digit=(unsigned char)*s++-'0';if(digit>9||number>(UINT_MAX-digit)/10)return false;number=number*10+digit;}
 if(!number)return false;
 snprintf(out,ED_DESIGNATOR_BYTES,"%s%u",prefix,number);return true;
}
/* Check whether the reference designator is already assigned. */
static bool used(const EdDocument *d,unsigned skip,const char *text){
 char a[ED_DESIGNATOR_BYTES],b[ED_DESIGNATOR_BYTES];if(!ed_ref_normalize(text,a))return false;
 for(unsigned n=0;n<d->nodes;n++)if(n!=skip&&memchr(d->node[n].designator,0,ED_DESIGNATOR_BYTES)&&ed_ref_normalize(d->node[n].designator,b)&&!strcmp(a,b))return true;
 return false;
}
/* Write the formatted reference designator into a node. */
static void put(EdNode *n,const char *s){memset(n->designator,0,sizeof n->designator);snprintf(n->designator,sizeof n->designator,"%s",s);}
/* Find and assign the next available designator for a component. */
bool ed_ref_next(EdDocument *d,unsigned node,char *error,size_t cap){
 /* Names are looked up in the document, so deleted/freed names need no registry. */
 if(node>=d->nodes)return fail(error,cap,"Invalid component");
 int c=ed_ref_category(d->node[node].type);if(c<0)return true;
 for(unsigned number=1;number<=d->nodes+1;number++){char value[ED_DESIGNATOR_BYTES];snprintf(value,sizeof value,"%s%u",active.value[c],number);if(!used(d,node,value)){put(&d->node[node],value);return true;}}
 return fail(error,cap,"No free designator");
}
/* Assign a validated reference designator to a node. */
bool ed_ref_assign(EdDocument *d,unsigned n,const char *text,char *error,size_t cap){
 if(n>=d->nodes||ed_ref_category(d->node[n].type)<0)return fail(error,cap,"This object has no designator");
 if(!text||!*text){put(&d->node[n],"");return true;}
 char canonical[ED_DESIGNATOR_BYTES];if(!ed_ref_normalize(text,canonical))return fail(error,cap,"Use 1-2 letters followed by a positive number");
 int c=ed_ref_category(d->node[n].type);size_t len=strspn(canonical,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");
 if(strlen(active.value[c])!=len||strncmp(active.value[c],canonical,len)){if(error&&cap)snprintf(error,cap,"Use prefix %s for %s",active.value[c],labels[c]);return false;}
 if(used(d,n,canonical)){if(error&&cap)snprintf(error,cap,"%s is already assigned",canonical);return false;}put(&d->node[n],canonical);return true;
}
/* Count missing, invalid, or repeated designators in a document. */
EdRefIssues ed_ref_issues(const EdDocument *d){
 EdRefIssues issues={0};
 for(unsigned n=0;n<d->nodes;n++){int c=ed_ref_category(d->node[n].type);const char *s=d->node[n].designator;char value[ED_DESIGNATOR_BYTES];if(c<0||!memchr(s,0,ED_DESIGNATOR_BYTES))continue;
  if(!*s){issues.missing++;continue;}
  if(!ed_ref_normalize(s,value))continue;
  size_t len=strspn(value,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");if(len!=strlen(active.value[c])||strncmp(value,active.value[c],len))issues.mismatched++;
  for(unsigned k=0;k<n;k++){char other[ED_DESIGNATOR_BYTES];if(ed_ref_normalize(d->node[k].designator,other)&&!strcmp(value,other)){issues.duplicates++;break;}}
 }return issues;
}
/* Validate the reference designator. */
bool ed_ref_validate(const EdDocument *d,char *error,size_t cap){
 for(unsigned n=0;n<d->nodes;n++){const char *s=d->node[n].designator;char value[ED_DESIGNATOR_BYTES];
  if(!memchr(s,0,ED_DESIGNATOR_BYTES)||(*s&&!ed_ref_normalize(s,value)))return fail(error,cap,"Invalid component designator");
  if(*s&&ed_ref_category(d->node[n].type)<0)return fail(error,cap,"Excluded object has a designator");
  if(*s&&used(d,n,s)){if(error&&cap)snprintf(error,cap,"Duplicate designator %s; resolve it before saving",s);return false;}
 }return true;
}
/* Test whether a component qualifies for the selected designator filter. */
static bool matches(const EdNode *n,int f){int c=ed_ref_category(n->type);if(c<0)return false;return f==ED_REF_ALL||f==c||(f==ED_REF_RESISTORS_ONLY&&n->type==CD_RESISTOR)||(f==ED_REF_POTS_ONLY&&n->type==CD_POTENTIOMETER)||(f==ED_REF_BUS_ONLY&&cd_resistor_elements(n->type)&&!cd_isolated_resistors(n->type))||(f==ED_REF_ISOLATED_ONLY&&cd_isolated_resistors(n->type));}
/* Assign sequential reference designators to the selected category. */
bool ed_ref_renumber(EdDocument *d,int filter,char *error,size_t cap){
 if(filter<-1||filter>=ED_REF_FILTER_COUNT)return fail(error,cap,"Invalid renumber category");
 EdDocument *next=malloc(sizeof *next);if(!next)return fail(error,cap,"Out of memory");*next=*d;
 unsigned order[CD_MAX_NODES],count=0;
 for(unsigned n=0;n<next->nodes;n++)if(matches(&next->node[n],filter)){order[count++]=n;put(&next->node[n],"");}
 for(unsigned i=1;i<count;i++){unsigned n=order[i],j=i;while(j&&(next->node[order[j-1]].y>next->node[n].y||(next->node[order[j-1]].y==next->node[n].y&&next->node[order[j-1]].x>next->node[n].x))){order[j]=order[j-1];j--;}order[j]=n;}
 for(unsigned i=0;i<count;i++)if(!ed_ref_next(next,order[i],error,cap)){free(next);return false;}
 *d=*next;free(next);return true;
}
/* Repair the document's designators according to the supplied flags. */
bool ed_ref_repair(EdDocument *d,unsigned flags,char *error,size_t cap){
 EdDocument *next=malloc(sizeof *next);if(!next)return fail(error,cap,"Out of memory");*next=*d;bool change[CD_MAX_NODES]={false};
 for(unsigned n=0;n<d->nodes;n++){int c=ed_ref_category(d->node[n].type);const char *s=d->node[n].designator;char value[ED_DESIGNATOR_BYTES];if(c<0||!memchr(s,0,ED_DESIGNATOR_BYTES))continue;
  if(!*s){change[n]=(flags&ED_REF_FILL)!=0;continue;}
  bool valid=ed_ref_normalize(s,value);if(!valid){free(next);return fail(error,cap,"Invalid designator");}
  size_t len=strspn(value,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");bool mismatch=len!=strlen(active.value[c])||strncmp(value,active.value[c],len);
  if((flags&ED_REF_ALIGN)&&mismatch)change[n]=true;
  if(flags&ED_REF_DEDUP)for(unsigned k=0;k<n;k++){char other[ED_DESIGNATOR_BYTES];if(ed_ref_normalize(d->node[k].designator,other)&&!strcmp(value,other)){change[n]=true;break;}}
  if(change[n])put(&next->node[n],"");
 }
 /* Preserve old numeric suffixes first; reserve all successes before filling gaps. */
 for(unsigned n=0;n<d->nodes;n++)if(change[n]&&*d->node[n].designator){char old[ED_DESIGNATOR_BYTES],value[ED_DESIGNATOR_BYTES];ed_ref_normalize(d->node[n].designator,old);const char *digits=old+strspn(old,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");int c=ed_ref_category(d->node[n].type);snprintf(value,sizeof value,"%s%s",active.value[c],digits);if(!used(next,n,value))put(&next->node[n],value);}
 for(unsigned n=0;n<d->nodes;n++)if(change[n]&&!*next->node[n].designator)if(!ed_ref_next(next,n,error,cap)){free(next);return false;}
 *d=*next;free(next);return true;
}
