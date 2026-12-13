/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Default model parameters for the LM319 comparator. */
#ifndef CD_LM319_MODEL_H
#define CD_LM319_MODEL_H
/* Return the LM319 model. */
static void lm319_model(cd_logic_model*m){
 strcpy(m->id,"LM319");strcpy(m->part,"LM319");strcpy(m->manufacturer,"Texas-Instruments");
 m->vmin=5;m->vmax=30;m->vnom=5;m->vil=.8;m->vih=2;m->open_collector=true;
 /* 5V behavioural response estimate; 80ns is specified typically only at
    +/-15V, 100mV step / 5mV overdrive. No guaranteed maximum is published. */
 for(unsigned p=0;p<CD_LOGIC_INPUTS;p++){m->tplh_ns[p]=m->tphl_ns[p]=200;m->tplh_max_ns[p]=m->tphl_max_ns[p]=-1;}
}
#endif
