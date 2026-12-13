/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Parallel bus logic. Addresses and data retain unknown bits; no floating input
   is silently interpreted as zero. Read timing is the latest address/CE/OE
   deadline, so overlapping enables do not stack their delays. */
static unsigned pm_word(const unsigned*in,unsigned count,unsigned*known){
 unsigned v=0;*known=0;for(unsigned p=0;p<count;p++)if(in[p]<CD_UNKNOWN){*known|=1u<<p;v|=in[p]<<p;}return v;
}
/* Calculate elapsed time since the start of a memory operation. */
static bool pm_elapsed(double now,double then,double ns){return now-then>=ns*1e-9-1e-15;}
/* Apply a byte write during the parallel EEPROM programming cycle. */
static bool pm_eeprom_byte(cd_circuit*c,unsigned n,unsigned address,unsigned data,unsigned known){
 CdParallel*s=pm_node(c,n);double now=c->runtime.time;
 if(known!=255)return ls_fault(c,n,"unknown EEPROM programming data");
 /* AT28C64B SDP command addresses are decoded using A0..A12. */
 if(!s->loading && known==255){
  if(s->command==0&&address==0x1555&&data==0xaa){s->command=1;return true;}
  if(s->command==1&&address==0x0aaa&&data==0x55){s->command=2;return true;}
  if(s->command==2&&address==0x1555&&data==0xa0){s->command=0;s->protected_data=true;s->revision++;s->unlocked=true;return true;}
  if(s->command==2&&address==0x1555&&data==0x80){s->command=3;return true;}
  if(s->command==3&&address==0x1555&&data==0xaa){s->command=4;return true;}
  if(s->command==4&&address==0x0aaa&&data==0x55){s->command=5;return true;}
  if(s->command==5&&address==0x1555&&data==0x20){s->command=0;s->protected_data=false;s->revision++;return true;}
  s->command=0;
 }
 if(s->protected_data&&!s->unlocked)return true;
 if(!s->loading){memset(s->page_set,0,64);s->page_base=address&~63u;s->loading=true;}
 if((address&~63u)!=s->page_base)return ls_fault(c,n,"EEPROM page address changed during page load");
 s->page_set[address&63]=1;s->page[address&63]=(unsigned char)data;s->page_known[address&63]=(unsigned char)known;
 s->last_data=(unsigned char)data;s->address=address;s->load_until=now+150e-6;
 s->busy_until=now+.010;return true;
}
/* Advance parallel-memory behaviour with the current address and control pins. */
static bool pm_sim(cd_circuit*c,unsigned n,const unsigned*in,const bool*delta,bool power,bool changed){
 CdElectrical*e=c->electrical;CdParallel*s=pm_node(c,n);cd_type t=(cd_type)c->circuit.node[n].type;
 const cd_logic_model*m=&e->logic[n];double now=c->runtime.time;
 unsigned ab=cd_parallel_address_bits(t),count=c->circuit.node[n].inputs-2;
 unsigned known,address=pm_word(in,ab,&known),data_base=ab,control=ab+(t>=CD_EEPROM64?8:0);
 bool address_ok=known==((1u<<ab)-1),ce_ok=true,ce_unknown=false;
 if(t==CD_ROM23128){for(unsigned k=0;k<3;k++){if(in[control+k]>=CD_UNKNOWN)ce_unknown=true;
   else if(in[control+k]!=((s->cs_mask>>k)&1))ce_ok=false;}}
 else{ce_ok=in[control]==CD_LOW;ce_unknown=in[control]>=CD_UNKNOWN;}
 if(t==CD_SRAM1008){ce_ok&=in[control+3]==CD_HIGH;ce_unknown|=in[control+3]>=CD_UNKNOWN;}
 bool oe_ok=t==CD_ROM23128||in[control+1]==CD_LOW;
 bool writable=t>=CD_EEPROM64,write=power&&writable&&ce_ok&&in[control+2]==CD_LOW;
 if(t==CD_EEPROM64&&write&&in[control+1]!=CD_HIGH)return ls_fault(c,n,"EEPROM /OE must be HIGH while writing");
 bool address_delta=false,data_delta=false,ce_delta=false;
 for(unsigned p=0;p<count;p++)if(delta[p]||!s->seen){s->change[p]=now;if(p<ab)address_delta=true;
   if(p>=data_base&&p<data_base+8)data_delta=true;
   if(p==control||(t==CD_SRAM1008&&p==control+3))ce_delta=true;}
 if(s->seen&&t==CD_EEPROM64&&address_delta&&now<s->hold_address-1e-15)return ls_fault(c,n,"EEPROM address hold after write starts");
 if(address_delta)s->address_start=now;
 if(data_delta)s->data_start=now;
 if(ce_delta)s->ce_start=now;
 if(!power){
  if(s->seen&&t>=CD_SRAM256)memset(s->known,0,s->capacity);
  if(s->busy||s->loading){for(unsigned k=0;k<64;k++)if(s->page_set[k])s->known[s->page_base+k]=0;}
  s->busy=s->loading=s->writing=false;s->seen=false;
 }else{
  if(s->loading&&now+1e-15>=s->load_until){s->loading=false;s->busy=true;}
  if(s->busy&&now+1e-15>=s->busy_until){
   for(unsigned k=0;k<64;k++)if(s->page_set[k]){s->data[s->page_base+k]=s->page[k];s->known[s->page_base+k]=s->page_known[k];}
   s->revision++;s->busy=false;s->unlocked=false;changed=true;
  }
  if(write&&!s->writing&&!s->busy&&(!s->seen||delta[control]||delta[control+2]||(t==CD_SRAM1008&&delta[control+3]))){
   if(t>=CD_SRAM256 && s->write_end>-1e20 && !pm_elapsed(now,s->write_start,55))return ls_fault(c,n,"SRAM minimum write cycle (55ns)");
   if(t==CD_EEPROM64&&!address_ok)return ls_fault(c,n,"unknown EEPROM address at start of write");
   if(t==CD_EEPROM64 && !pm_elapsed(now,s->write_end,50))return ls_fault(c,n,"EEPROM write pulse HIGH too short");
   s->writing=true;s->write_start=now;s->latched_address=address;
   s->hold_address=t==CD_EEPROM64?now+50e-9:-1e30;
  }
  if(!write&&s->writing){
   bool terminated=in[control+2]==CD_HIGH||(!ce_ok&&!ce_unknown);
   if(!terminated)return ls_fault(c,n,"unknown control at end of memory write");
   bool ee=t==CD_EEPROM64;
   if(!pm_elapsed(now,s->write_start,ee?100:45)||!pm_elapsed(now,s->data_start,ee?50:25)||
      (!ee&&(!pm_elapsed(now,s->address_start,50)||!pm_elapsed(now,s->ce_start,50))))
     return ls_fault(c,n,"parallel memory write pulse/address/data setup");
   if(!address_ok)return ls_fault(c,n,"unknown address at memory write");
   unsigned dk,d=pm_word(in+data_base,8,&dk);
   if(ee){if(!pm_eeprom_byte(c,n,s->latched_address,d,dk))return false;}
   else{s->data[address]=(unsigned char)d;s->known[address]=(unsigned char)dk;}
   s->write_end=now;s->writing=false;
  }
  s->seen=true;
 }
 if((s->busy||s->loading)&&ce_ok&&oe_ok&&(delta[control]||delta[control+1]))s->toggle=!s->toggle;
 unsigned mask=0;
 for(unsigned o=0;o<8;o++){
  unsigned desired=CD_UNDRIVEN;double delay=0;
  if(power&&ce_ok&&oe_ok&&!write){
   desired=address_ok&&(s->known[address]&(1u<<o))?(s->data[address]>>o)&1:CD_UNKNOWN;
   if(t==CD_EPROM256){int vp=e->parent[le_pin(n,false,control+2)];if(in[control+2]!=CD_HIGH||fabs(e->voltage[vp]-e->logic_hi[n])>.5)desired=CD_UNKNOWN;}
   if(s->busy||s->loading){
    desired=o==7?((s->last_data>>7)^1)&1:o==6?s->toggle:CD_UNKNOWN;
   }
   double deadline=now;
   for(unsigned p=0;p<count;p++)if(p<ab||p>=control){
    if((t==CD_EPROM256&&p==control+2)||(writable&&p==control+2))continue;
    double d=desired==CD_HIGH?m->tplh_ns[p]:m->tphl_ns[p];
    deadline=fmax(deadline,s->change[p]+d*1e-9);
   }
   delay=fmax(0,(deadline-now)*1e9);
   /* New bus activity replaces a pending read, even if its target bit matches. */
   bool activity=address_delta||ce_delta||(t!=CD_ROM23128&&delta[control+1]);
   if(activity&&e->logic_pending[n][o])e->logic_pending[n][o]=0;
  }else if(power&&((ce_unknown&&oe_ok)|| (ce_ok&&t!=CD_ROM23128&&in[control+1]>=CD_UNKNOWN)))desired=CD_UNKNOWN;
  if(desired==CD_UNDRIVEN)delay=power?m->latch_disable_ns:0;
  changed|=ls_output(c,n,o,desired,delay);
  if(e->logic_state[n][o]==CD_HIGH)mask|=1u<<o;
 }
 for(unsigned p=0;p<count;p++)e->logic_input[n][p]=(unsigned char)in[p];
 c->runtime.output[n]=(uint16_t)mask;return changed;
}
