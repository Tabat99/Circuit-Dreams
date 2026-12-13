/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Bounded VGM reader. Validate the entire stream before changing live state. */
static uint32_t av_u32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
    }
/* Record a VGM parse failure and return false. */
static bool av_bad(char*e,size_t cap,const char*s){if(e&&cap)snprintf(e,cap,"%s",s);
    return false;
    }
/* Release decoded VGM events and clear the program structure. */
void cd_vgm_free(cd_vgm_program*p){if(p){free(p->event);
        memset(p,0,sizeof *p);
        }}
/* Validate a VGM stream and decode timed PSG register writes. */
bool cd_vgm_parse(const void*bytes,size_t size,cd_vgm_program*out,char*error,size_t cap){
 if(!out||!bytes||size<64||size>CD_VGM_MAX_BYTES)return av_bad(error,cap,"VGM must be 64..65536 bytes (uncompressed .vgm)");
 const unsigned char*d=bytes;
    uint32_t ver=av_u32(d+8),clock=av_u32(d+12);
 if(memcmp(d,"Vgm ",4)||ver<0x110||ver>0x171||!clock||clock>4000000)return av_bad(error,cap,"Use VGM 1.10..1.71, one SN76489AN, clock <=4MHz");
 size_t end=4u+(size_t)av_u32(d+4),start=ver>=0x150&&av_u32(d+0x34)?0x34u+(size_t)av_u32(d+0x34):64u;
 if(end>size||end<64||start<64||start>=end||d[0x28]!=3||d[0x29]!=0||d[0x2a]!=15||
    (d[0x2b]&~5u)||av_u32(d+0x10)||av_u32(d+0x2c)||av_u32(d+0x30))return av_bad(error,cap,"Not a mono TI SN76489AN VGM (15-bit noise, feedback 0003 required)");
 /* Longer headers must not request another chip. Reject, rather than silently skip it. */
 for(size_t k=0x38;k<start;k++)if(d[k])return av_bad(error,cap,"Only a single-chip SN76489AN VGM header is supported");
 size_t loop=av_u32(d+0x1c)?0x1cu+(size_t)av_u32(d+0x1c):0;
 if(loop&&(loop<start||loop>=end))return av_bad(error,cap,"Invalid VGM loop offset");
 cd_vgm_program p={0};
    p.clock=clock;
    p.loop_event=~0u;
 size_t writes = (end - start) / 2;
 if (writes > CD_VGM_MAX_WRITES) writes = CD_VGM_MAX_WRITES;
 if (!writes) return av_bad(error,cap,"Missing VGM commands");
 p.event=calloc(writes,sizeof *p.event);
    if(!p.event)return av_bad(error,cap,"Not enough memory for VGM commands");
 uint64_t samples=0;
    bool finished=false,loop_seen=!loop;
    size_t k=start;
 while(k<end){if(k==loop){p.loop_event=p.count;
            p.loop_time=samples/44100.0;
            loop_seen=true;
            }
  unsigned op=d[k++],wait=0;
  if(op==0x50){if(k>=end||p.count==writes)goto invalid;
            p.event[p.count++]=(cd_vgm_event){samples/44100.0,d[k++]};
            }
  else if(op==0x61){if(end-k<2)goto invalid;
            wait=d[k]|(unsigned)d[k+1]<<8;
            k+=2;
            }
  else if(op==0x62)wait=735;
        else if(op==0x63)wait=882;
        else if(op>=0x70&&op<=0x7f)wait=(op&15)+1;
  else if(op==0x66){finished=true;
            break;
            }else goto invalid;
  samples+=wait;
        if(samples>44100ull*3600)goto invalid;
 }
 if(!finished||!loop_seen||!p.count||!samples||(loop&&samples/44100.0<=p.loop_time))goto invalid;
 p.duration=samples/44100.0;
    *out=p;
    if(error&&cap)*error=0;
    return true;
invalid:cd_vgm_free(&p);
    return av_bad(error,cap,"Unsupported/truncated VGM command, invalid loop or duration (max 1h)");
}
#include "audio_demos.h"
/* Return the bytes and name of an embedded audio demonstration. */
const unsigned char*cd_audio_demo(unsigned n,size_t*size,const char**name){
 if(n>=4)return NULL;
    if(size)*size=av_demo_sizes[n];
    if(name)*name=av_demo_names[n];
    return av_demo_bytes[n];
}
