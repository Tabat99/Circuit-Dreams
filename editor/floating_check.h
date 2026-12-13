/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Distinguish a floating analogue loop from an omitted return connection.
   Use resolved net IDs, so live contacts, zero-ohm links and net labels agree
   with the solver. Exclude the candidate source/winding when seeking a return. */
static int fc_root(int*p,int n){while(p[n]!=n){p[n]=p[p[n]];n=p[n];}return n;}
/* Merge two connectivity sets. */
static void fc_union(int*p,int a,int b){if(a>=0&&b>=0){a=fc_root(p,a);b=fc_root(p,b);if(a!=b)p[b]=a;}}
/* Classify a component as part of an electrical branch. */
static void fc_branch(const cd_circuit*c,int*p,unsigned n,bool a,unsigned ap,bool b,unsigned bp){fc_union(p,cd_terminal_net(c,n,a,ap),cd_terminal_net(c,n,b,bp));}
/* Identify components treated as two-terminal branches. */
static bool fc_two_terminal(cd_type t){return t==CD_RESISTOR||cd_is_diode(t)||t==CD_CAPACITOR||t==CD_CAPACITOR_POL||t==CD_INDUCTOR||t==CD_BATTERY||t==CD_AC_SOURCE||t==CD_LED2||t==CD_VOLTMETER||t==CD_AMMETER;}
static bool fc_wired(const EdDocument*d,unsigned n,bool out,unsigned p);
/* Check whether a branch forms a closed path. */
static bool fc_closed(const EdDocument*d,const cd_circuit*c,unsigned source,bool winding){
 int parent[ED_GROUND_PINS];for(int i=0;i<ED_GROUND_PINS;i++)parent[i]=i;
 for(unsigned n=0;n<d->nodes;n++){
  cd_type t=d->node[n].type;
  if(t==CD_TRANSFORMER){for(unsigned side=0;side<2;side++)if(n!=source||side!=(unsigned)winding)fc_branch(c,parent,n,side!=0,0,side!=0,1);}
  else if(n==source)continue;
  else if(fc_two_terminal(t))fc_branch(c,parent,n,false,0,true,0);
  else if(cd_resistor_elements(t))for(unsigned k=0;k<cd_resistor_elements(t);k++)fc_branch(c,parent,n,false,cd_isolated_resistors(t)?k:0,true,k);
  else if(t==CD_SCOPE&&fc_wired(d,n,false,0)&&fc_wired(d,n,false,1))fc_branch(c,parent,n,false,0,false,1);
  else if(cd_is_regulator(t)){fc_branch(c,parent,n,false,0,false,1);fc_branch(c,parent,n,true,0,false,1);}
  else if(cd_is_transistor(t)){fc_branch(c,parent,n,false,0,true,1);fc_branch(c,parent,n,true,0,true,1);}
  else if(t==CD_POTENTIOMETER){fc_branch(c,parent,n,false,0,true,0);fc_branch(c,parent,n,false,1,true,0);}
  else if(t==CD_LED8||cd_is_display7(t))for(unsigned k=0;k<8;k++)fc_branch(c,parent,n,false,k,false,8);
 }
 bool tr=d->node[source].type==CD_TRANSFORMER;
 int a=cd_terminal_net(c,source,tr?winding:false,0),b=cd_terminal_net(c,source,tr?winding:true,tr?1:0);
 return a>=0&&b>=0&&a!=b&&fc_root(parent,a)==fc_root(parent,b);
}
/* Check whether a terminal has a wire attached. */
static bool fc_wired(const EdDocument*d,unsigned n,bool out,unsigned p){
 for(unsigned w=0;w<d->wires;w++){const EdWire*x=&d->wire[w];if((x->source==n&&!(x->flags&1)==out&&x->output==p)||(x->target==n&&((x->flags&2)!=0)==out&&x->input==p))return true;}return false;
}
/* Identify a dangling terminal in the connectivity check. */
static bool fc_dangling(const EdDocument*d,unsigned n,bool a,unsigned ap,bool b,unsigned bp){return fc_wired(d,n,a,ap)!=fc_wired(d,n,b,bp);}
/* Classify a branch using the editor's connectivity information. */
static void fc_classify(const EdDocument*d,const cd_circuit*c,bool*autonomous,bool*closed,bool*incomplete,bool*needs_reference){
 for(unsigned n=0;n<d->nodes;n++){
  cd_type t=d->node[n].type;
  if(t==CD_AC_SOURCE||t==CD_BATTERY||t==CD_TRANSFORMER){
   for(unsigned side=0;side<(t==CD_TRANSFORMER?2u:1u);side++){
    int s=ground_unreferenced(c,n,t==CD_TRANSFORMER?side!=0:false,0);if(s<0)continue;
    autonomous[s]=true;closed[s]|=fc_closed(d,c,n,side!=0);
   }
  }
  for(unsigned side=0;side<2;side++)for(unsigned p=0;p<(side?ed_outputs(t):d->node[n].inputs);p++){
   int s=ground_unreferenced(c,n,side!=0,p);if(s<0)continue;
   needs_reference[s]|=cd_needs_rails(t)||t==CD_LED||t==CD_LED8||cd_is_display7(t);
   if(cd_is_transistor(t)){
    bool b=fc_wired(d,n,false,0),collector=fc_wired(d,n,true,0),emitter=fc_wired(d,n,true,1);
    incomplete[s]|=(b||collector||emitter)&&!(b&&collector&&emitter);
   }
   if(fc_two_terminal(t))incomplete[s]|=fc_dangling(d,n,false,0,true,0);
   else if(t==CD_TRANSFORMER)incomplete[s]|=fc_dangling(d,n,side!=0,0,side!=0,1);
  }
 }
}

/* Look for the reference path used by an indicator. */
static bool fc_indicator_reference(const EdDocument*d,const cd_circuit*c,unsigned n){
 if(!fc_wired(d,n,false,0)||!fc_wired(d,n,true,0)||!fc_closed(d,c,n,false))return false;
 int section=ground_unreferenced(c,n,false,0);if(section<0)return false;
 for(unsigned k=0;k<d->nodes;k++) {
  cd_type t=d->node[k].type;
  if((t==CD_AC_SOURCE||t==CD_BATTERY)&&ground_unreferenced(c,k,false,0)==section)return true;
  if(t==CD_TRANSFORMER&&(ground_unreferenced(c,k,false,0)==section||ground_unreferenced(c,k,true,0)==section))return true;
 }
 return false;
}
