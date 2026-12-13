/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Parallel memory configuration, image access, and LG1 records. */
#include "record_scan.h"
/* Test whether the component is a parallel. */
bool cd_is_parallel(cd_type t){return t>=CD_ROM23128 && t<=CD_SRAM1008;}
/* Return the number of address bits of a parallel memory type. */
unsigned cd_parallel_address_bits(cd_type t){
 switch(t){case CD_ROM23128:return 14;case CD_EPROM256:case CD_SRAM256:return 15;
 case CD_EPROM512:return 16;case CD_EEPROM64:return 13;case CD_SRAM4008:return 19;case CD_SRAM1008:return 17;default:return 0;}
}
/* Return the byte capacity of a parallel memory type. */
unsigned cd_parallel_capacity(cd_type t){unsigned a=cd_parallel_address_bits(t);return a?1u<<a:0;}
#include "../include/parallel_model.h"
/* Find the parallel memory state belonging to a node. */
static CdParallel *pm_node(const cd_circuit*c,unsigned n){return c&&n<c->circuit.nodes?c->electrical->parallel[n]:NULL;}
/* Release storage owned by the parallel memory. */
static void pm_free(CdParallel*s){if(s){free(s->data);free(s->known);free(s->image);free(s);}}
/* Allocate and initialise a parallel memory. */
static CdParallel *pm_new(cd_type t){
 CdParallel*s=calloc(1,sizeof*s);if(!s)return NULL;s->capacity=cd_parallel_capacity(t);
 s->data=malloc(s->capacity);s->known=malloc(s->capacity);s->image=malloc(s->capacity);
 if(!s->data||!s->known||!s->image){pm_free(s);return NULL;}
 memset(s->data,255,s->capacity);memset(s->image,255,s->capacity);
 memset(s->known,t>=CD_SRAM256?0:255,s->capacity);s->write_end=-1e30;return s;
}
/* Restore the initial parallel memory state. */
static void pm_reset(CdParallel*s,cd_type t){
 s->seen=s->writing=s->loading=s->busy=s->toggle=s->unlocked=false;s->command=0;
 s->write_end=s->hold_address=-1e30;memset(s->change,0,sizeof s->change);
 if(t>=CD_SRAM256){memcpy(s->data,s->image,s->capacity);memset(s->known,0,s->capacity);memset(s->known,255,s->image_bytes);}
}
/* Read the parallel memory into caller-provided storage. */
static bool pm_read(const cd_circuit*c,unsigned n,unsigned a,void*data,size_t count,bool seed){
 CdParallel*s=pm_node(c,n);if(!s||!data||a>s->capacity||count>s->capacity-a)return false;
 memcpy(data,(seed&&c->circuit.node[n].type>=GC_SRAM256?s->image:s->data)+a,count);return true;
}
/* Import data into a parallel memory image within its capacity. */
static bool pm_import(cd_circuit*c,unsigned n,unsigned a,const void*data,size_t count){
 CdParallel*s=pm_node(c,n);if(!s||!data||!count||a>s->capacity||count>s->capacity-a)return fail(c,"Image exceeds parallel memory capacity");
 if(s->busy||s->loading||s->writing)return fail(c,"Stop/reset the memory write before importing an image");
 /* A new image starts at zero; shorter files have erased padding. */
 if(a==0){memset(s->image,255,s->capacity);memset(s->data,255,s->capacity);memset(s->known,c->circuit.node[n].type>=GC_SRAM256?0:255,s->capacity);s->image_bytes=0;}
 memcpy(s->image+a,data,count);memcpy(s->data+a,data,count);memset(s->known+a,255,count);
 if(a+count>s->image_bytes)s->image_bytes=(unsigned)(a+count);
 s->file_used=s->image_bytes;s->revision++;c->electrical->settle_valid=false;return true;
}
/* Copy the stored image for a parallel memory node. */
bool cd_parallel_image(const cd_circuit*c,unsigned n,void*data,size_t count,unsigned*used){
 CdParallel*s=pm_node(c,n);if(!s||count!=s->capacity||!pm_read(c,n,0,data,count,true))return false;
 if(used)*used=c->circuit.node[n].type>=GC_SRAM256?s->image_bytes:s->capacity;
 return true;
}
/* Copy the known-bit masks for a parallel memory range. */
bool cd_parallel_known(const cd_circuit*c,unsigned n,unsigned a,void*masks,size_t count){CdParallel*s=pm_node(c,n);if(!s||!masks||a>s->capacity||count>s->capacity-a)return false;memcpy(masks,s->known+a,count);return true;}
/* Set the parallel memory chip-select mask. */
bool cd_parallel_cs(cd_circuit*c,unsigned n,unsigned mask){
 CdParallel*s=pm_node(c,n);if(!s||c->circuit.node[n].type!=GC_ROM23128||mask>7)return false;
 s->cs_mask=mask;c->ready=false;return true;
}
/* Enable or disable EEPROM write protection. */
bool cd_parallel_protect(cd_circuit*c,unsigned n,bool enabled){CdParallel*s=pm_node(c,n);if(!s||c->circuit.node[n].type!=GC_EEPROM64||s->busy||s->loading||s->writing)return false;if(s->protected_data!=enabled)s->revision++;s->protected_data=enabled;return true;}
/* Report whether the parallel EEPROM write protection is active. */
bool cd_parallel_protected(const cd_circuit*c,unsigned n){CdParallel*s=pm_node(c,n);return s&&s->protected_data;}
/* Read the configured parallel memory chip-select mask. */
unsigned cd_parallel_get_cs(const cd_circuit*c,unsigned n){CdParallel*s=pm_node(c,n);return s?s->cs_mask:0;}
/* Write the parallel memory. */
static bool pm_write(FILE*f,unsigned n,const CdParallel*s,cd_type t){
 unsigned size=t>=CD_SRAM256?s->image_bytes:s->capacity;
 const unsigned char*data=t>=CD_SRAM256?s->image:s->data;
 if(fprintf(f,"parallel-size %u %u %u\n",n,size,s->cs_mask)<0)return false;
 if(t==CD_EEPROM64&&fprintf(f,"parallel-protect %u %u\n",n,s->protected_data?1u:0u)<0)return false;
 for(unsigned p=0;p<size;p+=64){if(fprintf(f,"parallel-data %u %u ",n,p)<0)return false;
  for(unsigned k=p;k<size&&k<p+64;k++)if(fprintf(f,"%02x",data[k])<0)return false;
  if(fputc('\n',f)==EOF)return false;
 }return true;
}
/* Parse one parallel-memory settings or data record. */
static bool pm_record(cd_circuit*c,const char*line,const char*kind){
 unsigned n,a,b;char tail,hex[130];
 if(!strcmp(kind,"parallel-protect"))return cd_record_scan(line,"parallel-protect %u %u %c",&n,&a,&tail)==2&&a<2&&cd_parallel_protect(c,n,a!=0);
 if(!strcmp(kind,"parallel-size")){
  if(cd_record_scan(line,"parallel-size %u %u %u %c",&n,&a,&b,&tail)!=3||!pm_node(c,n))return false;
  CdParallel*s=pm_node(c,n);if(a>s->capacity||b>7||s->image_declared)return false;
  s->image_declared=true;
  s->image_bytes=a;s->cs_mask=b;return true;
 }
 if(cd_record_scan(line,"parallel-data %u %u %129s %c",&n,&a,hex,&tail)!=3||!pm_node(c,n))return false;
 CdParallel*s=pm_node(c,n);size_t used=s->file_used;
 if(!av_hex_chunk(s->image,s->image_bytes,&used,a,hex))return false;
 s->file_used=(unsigned)used;memcpy(s->data+a,s->image+a,used-a);memset(s->known+a,255,used-a);return true;
}
