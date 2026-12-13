/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Default propagation and electrical parameters for LS logic devices. */
#ifndef CD_LS_DEVICE_MODEL_H
#define CD_LS_DEVICE_MODEL_H
/* Return the model path. */
static void ls_model_path(cd_logic_model*m,unsigned p,double r,double f,double rm,double fm){m->tplh_ns[p]=r;m->tphl_ns[p]=f;m->tplh_max_ns[p]=rm;m->tphl_max_ns[p]=fm;}
/* Return the device model. */
static void ls_device_model(cd_type t,cd_logic_model*m){
 const char*part=t==CD_BUFFER244?"SN74LS244":t==CD_BUFFER240?"SN74LS240":t==CD_BUFFER541?"SN74LS541":t==CD_BUFFER95?"DM81LS95A":t==CD_LATCH259?"SN74LS259B":t==CD_ADDER283?"SN74LS283":t==CD_DRIVER75159?"SN75159":NULL;
 if(!part)return;
 strcpy(m->part,part);strcpy(m->id,part);strcpy(m->manufacturer,t==CD_BUFFER95?"Fairchild":"Texas-Instruments");
 m->vmin=4.75;m->vmax=5.25;m->vil=t==CD_BUFFER541?.6:.8;m->vih=2;m->vnom=5;
 double r=10,f=10,rm=10,fm=10;
 if(t==CD_BUFFER244){r=f=12;rm=fm=18;}
 if(t==CD_BUFFER240){r=9;f=12;rm=14;fm=18;}
 if(t==CD_BUFFER541){r=9;f=10;rm=15;fm=18;}
 if(t==CD_BUFFER95){r=rm=16;f=fm=28;}
 if(t==CD_LATCH259){r=17;f=14;rm=27;fm=20;}
 if(t==CD_ADDER283){r=f=15;rm=fm=24;}
 if(t==CD_DRIVER75159){r=16;f=11;rm=25;fm=20;}
 for(unsigned p=0;p<CD_LOGIC_INPUTS;p++)ls_model_path(m,p,r,f,rm,fm);
 if(t==CD_BUFFER244||t==CD_BUFFER240){ls_model_path(m,8,15,20,23,30);ls_model_path(m,9,15,20,23,30);m->disable_ns[0][0]=10;m->disable_ns[1][0]=15;m->disable_ns[0][1]=20;m->disable_ns[1][1]=25;}
 if(t==CD_BUFFER541){ls_model_path(m,8,20,25,32,38);ls_model_path(m,9,20,25,32,38);m->disable_ns[0][0]=10;m->disable_ns[1][0]=18;m->disable_ns[0][1]=18;m->disable_ns[1][1]=29;}
 if(t==CD_BUFFER95){ls_model_path(m,8,25,30,25,30);ls_model_path(m,9,25,30,25,30);m->disable_ns[0][0]=m->disable_ns[0][1]=27;m->disable_ns[1][0]=m->disable_ns[1][1]=20;}
 if(t==CD_DRIVER75159){ls_model_path(m,2,7,14,20,40);ls_model_path(m,5,7,14,20,40);m->disable_ns[0][0]=17;m->disable_ns[1][0]=10;m->disable_ns[0][1]=35;m->disable_ns[1][1]=30;}
 if(t==CD_LATCH259){ls_model_path(m,3,19,13,30,20);ls_model_path(m,4,15,15,24,24);ls_model_path(m,5,12,12,18,18);m->latch_setup_ns=20;m->serial_stage_setup_ns=17;m->latch_pulse_ns=17;m->serial_clear_pulse_ns=10;}
 if(t==CD_ADDER283){ls_model_path(m,8,16,15,24,24);m->compare_typ_ns[0]=m->compare_typ_ns[1]=m->compare_typ_ns[3]=11;m->compare_typ_ns[2]=12;m->compare_max_ns[0]=m->compare_max_ns[2]=17;m->compare_max_ns[1]=17;m->compare_max_ns[3]=22;}
 m->latch_disable_ns=fmax(m->disable_ns[0][0],m->disable_ns[1][0]);if(m->latch_disable_ns<0)m->latch_disable_ns=0;
}
#endif
