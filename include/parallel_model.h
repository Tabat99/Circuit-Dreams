/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Parallel memory device configurations and capacities. */
#ifndef CD_PARALLEL_MODEL_H
#define CD_PARALLEL_MODEL_H
/* Access-time maxima are working delays; these grades do not specify typicals.
   CL/test conditions and write limits are documented in ADDED-PARTS.md. */
static void pm_model(cd_type t,cd_logic_model*m){
 static const char*names[]={"NCR23128-25","AT27C256R-70PU","AT27C512R-70PU","AT28C64B-15SU","AS6C62256-55PCN","AS6C4008-55PIN","AS6C1008-55PCN"};
 strcpy(m->id,names[t-CD_ROM23128]);strcpy(m->part,names[t-CD_ROM23128]);
 strcpy(m->manufacturer,t>=CD_SRAM256?"Alliance-Memory":t==CD_ROM23128?"Mask-ROM":"Microchip");
 m->vmin=t>=CD_SRAM256?2.7:4.5;m->vmax=5.5;m->vnom=5;m->vil=.8;m->vih=2;m->thresholds_relative=false;
 if(t==CD_SRAM256){m->vil=.6;m->vih=2.4;}
 if(t==CD_SRAM1008){m->vil=.6;m->vih=3.5;}
 if(t==CD_SRAM4008){m->vil=.8;m->vih=2.4;}
 unsigned a=cd_parallel_address_bits(t),data=t>=CD_EEPROM64?8:0;
 double access=t==CD_ROM23128?250:t==CD_EEPROM64?150:t>=CD_SRAM256?55:70;
 double oe=t==CD_ROM23128?250:t==CD_EEPROM64?70:30;
 for(unsigned p=0;p<CD_LOGIC_INPUTS;p++)m->tplh_ns[p]=m->tphl_ns[p]=m->tplh_max_ns[p]=m->tphl_max_ns[p]=access;
 if(t!=CD_ROM23128)m->tplh_ns[a+data+1]=m->tphl_ns[a+data+1]=m->tplh_max_ns[a+data+1]=m->tphl_max_ns[a+data+1]=oe;
 if(t==CD_ROM23128)for(unsigned k=0;k<3;k++)m->tplh_ns[a+k]=m->tphl_ns[a+k]=m->tplh_max_ns[a+k]=m->tphl_max_ns[a+k]=120;
 m->latch_disable_ns=t==CD_ROM23128?120:t==CD_EEPROM64?50:t>=CD_SRAM256?20:25;
}
#endif
