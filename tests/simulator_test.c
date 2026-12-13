/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
#include "circuit_dreams.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *suite;
#define CHECK(x) do { if(!(x)){fprintf(stderr,"%s:%d [%s] %s\n",__FILE__,__LINE__,suite,#x);exit(1);} } while(0)
typedef struct {cd_circuit *c;unsigned node,power,ground,input[20],count;} Fixture;
static Fixture fixture(cd_type type,unsigned signals) {
 Fixture f={0};f.c=cd_create();CHECK(f.c);f.count=signals;
 int n=cd_add(f.c,CD_PWR,0,false,0);CHECK(n>=0);f.power=(unsigned)n;
 n=cd_add(f.c,CD_GND,0,false,0);CHECK(n>=0);f.ground=(unsigned)n;
 n=cd_add(f.c,type,signals+2,false,0);CHECK(n>=0);f.node=(unsigned)n;
 CHECK(cd_connect(f.c,f.power,0,f.node,signals));CHECK(cd_connect(f.c,f.ground,0,f.node,signals+1));
 for(unsigned p=0;p<signals;++p){n=cd_add(f.c,CD_PWR,0,false,0);CHECK(n>=0);f.input[p]=(unsigned)n;CHECK(cd_connect(f.c,f.input[p],0,f.node,p));}
 return f;
}
static void pattern(Fixture *f,unsigned bits) {
 for(unsigned p=0;p<f->count;++p)CHECK(cd_power_configure(f->c,f->input[p],(bits&(1u<<p))?5:0));
 CHECK(cd_reset(f->c));CHECK(cd_step(f->c,1e-6));
}
static unsigned output(Fixture *f,unsigned bits) {
 unsigned value=0;for(unsigned p=0;p<bits;++p){bool v;CHECK(cd_get_output(f->c,f->node,p,&v));CHECK(cd_terminal_state(f->c,f->node,true,p)<CD_UNKNOWN);if(v)value|=1u<<p;}return value;
}
static void gates(void) {
 suite="gate truth tables";
 const cd_type types[]={CD_AND,CD_OR,CD_XOR,CD_NAND,CD_NOR,CD_XNOR,CD_NOT};
 for(unsigned k=0;k<sizeof types/sizeof *types;++k){unsigned count=types[k]==CD_NOT?1:3;Fixture f=fixture(types[k],count);
  for(unsigned bits=0;bits<(1u<<count);++bits){pattern(&f,bits);unsigned parity=0;for(unsigned p=0;p<count;++p)parity^=(bits>>p)&1;
   unsigned expected=types[k]==CD_AND?bits==7:types[k]==CD_OR?bits!=0:types[k]==CD_XOR?parity:types[k]==CD_NAND?bits!=7:types[k]==CD_NOR?bits==0:types[k]==CD_XNOR?!parity:!bits;
   CHECK(output(&f,1)==expected);
  }cd_destroy(f.c);
 }
}
static void combinational(void) {
 suite="283 exhaustive addition";Fixture f=fixture(CD_ADDER283,9);
 for(unsigned bits=0;bits<512;++bits){pattern(&f,bits);CHECK(output(&f,5)==(bits&15)+((bits>>4)&15)+(bits>>8));}cd_destroy(f.c);
 suite="138 decoder enables";f=fixture(CD_DECODER138,6);
 /* A/B/C, active-LOW /G2A and /G2B, active-HIGH G1. */
 for(unsigned bits=0;bits<64;++bits){pattern(&f,bits);unsigned expected=(bits&32)&&!(bits&24)?255u^(1u<<(bits&7)):255u;CHECK(output(&f,8)==expected);}cd_destroy(f.c);
 suite="244 enabled and tri-state outputs";f=fixture(CD_BUFFER244,10);
 pattern(&f,0x55);CHECK(output(&f,8)==0x55);
 pattern(&f,0x355);for(unsigned p=0;p<8;++p)CHECK(cd_terminal_state(f.c,f.node,true,p)==CD_UNDRIVEN);cd_destroy(f.c);
}
static Fixture live_fixture(cd_type type,unsigned signals) {
 Fixture f={0};f.c=cd_create();CHECK(f.c);f.count=signals;
 int n=cd_add(f.c,CD_PWR,0,false,0);CHECK(n>=0);f.power=(unsigned)n;
 n=cd_add(f.c,CD_GND,0,false,0);CHECK(n>=0);f.ground=(unsigned)n;
 n=cd_add(f.c,type,signals+(cd_is_logic(type)?2:0),false,0);CHECK(n>=0);f.node=(unsigned)n;
 if(cd_is_logic(type)){CHECK(cd_connect(f.c,f.power,0,f.node,signals));CHECK(cd_connect(f.c,f.ground,0,f.node,signals+1));}
 else {CHECK(cd_rail_define(f.c,f.power,1,"VCC"));CHECK(cd_rail_define(f.c,f.ground,2,"GND"));CHECK(cd_rail_assign(f.c,f.node,1,2));}
 for(unsigned p=0;p<signals;++p){n=cd_add(f.c,CD_SWITCH,0,false,0);CHECK(n>=0);f.input[p]=(unsigned)n;
  int pull=cd_add(f.c,CD_RESISTOR,0,false,10000);CHECK(pull>=0);
  CHECK(cd_connect(f.c,f.power,0,n,0));CHECK(cd_connect(f.c,n,0,f.node,p));
  CHECK(cd_connect(f.c,n,0,pull,0));CHECK(cd_join(f.c,pull,true,0,f.ground,true,0));
 }return f;
}
static void timing_and_storage(void) {
 suite="inertial propagation boundaries";Fixture f=live_fixture(CD_NOT,1);cd_logic_model model;cd_logic_generic(&model);
 model.tplh_ns[0]=10;model.tphl_ns[0]=20;CHECK(cd_logic_configure(f.c,f.node,&model));CHECK(cd_reset(f.c));CHECK(cd_step(f.c,1e-6));CHECK(output(&f,1)==1);
 CHECK(cd_set_input(f.c,f.input[0],true));CHECK(cd_step(f.c,0));CHECK(cd_step(f.c,19e-9));CHECK(output(&f,1)==1);
 CHECK(cd_step(f.c,2e-9));CHECK(output(&f,1)==0);
 CHECK(cd_set_input(f.c,f.input[0],false));CHECK(cd_step(f.c,0));CHECK(cd_step(f.c,9e-9));CHECK(output(&f,1)==0);
 CHECK(cd_step(f.c,2e-9));CHECK(output(&f,1)==1);
 /* A pulse shorter than the falling delay must be rejected. */
 CHECK(cd_set_input(f.c,f.input[0],true));CHECK(cd_step(f.c,5e-9));CHECK(cd_set_input(f.c,f.input[0],false));CHECK(cd_step(f.c,100e-9));CHECK(output(&f,1)==1);cd_destroy(f.c);
 suite="D flip-flop edge capture and hold";f=live_fixture(CD_DFF,2);CHECK(cd_reset(f.c));CHECK(cd_step(f.c,1e-6));
 CHECK(cd_set_input(f.c,f.input[1],true));CHECK(cd_step(f.c,1e-6));CHECK(cd_set_input(f.c,f.input[0],true));CHECK(cd_step(f.c,1e-6));CHECK(output(&f,1)==1);
 CHECK(cd_set_input(f.c,f.input[1],false));CHECK(cd_step(f.c,1e-6));CHECK(output(&f,1)==1);
 CHECK(cd_set_input(f.c,f.input[0],false));CHECK(cd_step(f.c,1e-6));CHECK(cd_set_input(f.c,f.input[0],true));CHECK(cd_step(f.c,1e-6));CHECK(output(&f,1)==0);cd_destroy(f.c);
}
static void analogue(void) {
 suite="DC divider";cd_circuit *c=cd_create();CHECK(c);
 int supply=cd_add(c,CD_PWR,0,false,0),ground=cd_add(c,CD_GND,0,false,0);
 int upper=cd_add(c,CD_RESISTOR,0,false,1000),lower=cd_add(c,CD_RESISTOR,0,false,2000);
 CHECK(supply>=0&&ground>=0&&upper>=0&&lower>=0);
 CHECK(cd_connect(c,supply,0,upper,0));CHECK(cd_connect(c,upper,0,lower,0));CHECK(cd_join(c,lower,true,0,ground,true,0));CHECK(cd_reset(c));
 double voltage;CHECK(cd_get_voltage(c,upper,true,0,&voltage));CHECK(fabs(voltage-10.0/3.0)<1e-5);cd_destroy(c);
 suite="RC charging";c=cd_create();CHECK(c);
 supply=cd_add(c,CD_PWR,0,false,0);ground=cd_add(c,CD_GND,0,false,0);upper=cd_add(c,CD_RESISTOR,0,false,1000);lower=cd_add(c,CD_CAPACITOR,0,false,1e-6);
 CHECK(cd_power_configure(c,supply,1));CHECK(cd_connect(c,supply,0,upper,0));CHECK(cd_connect(c,upper,0,lower,0));CHECK(cd_join(c,lower,true,0,ground,true,0));CHECK(cd_reset(c));
 for(unsigned i=0;i<100;++i)CHECK(cd_step(c,1e-5));
 CHECK(cd_get_voltage(c,lower,false,0,&voltage));CHECK(fabs(voltage-(1-exp(-1)))<0.01);cd_destroy(c);
}
/* Verify winding measurements with an isolated secondary and a switched monitor. */
static void transformer_rms(void) {
 suite="transformer winding RMS";
 cd_circuit *c=cd_create();CHECK(c);
 int source=cd_add(c,CD_AC_SOURCE,0,false,0);
 int transformer=cd_add(c,CD_TRANSFORMER,2,false,0);
 int load=cd_add(c,CD_RESISTOR,1,false,1000);
 CHECK(source>=0&&transformer>=0&&load>=0);
 cd_ac_model ac=cd_ac_default();
 ac.offset=1;
 CHECK(cd_ac_configure(c,source,&ac));
 CHECK(cd_connect(c,source,0,transformer,0));
 CHECK(cd_join(c,source,false,0,transformer,false,1));
 CHECK(cd_connect(c,transformer,0,load,0));
 CHECK(cd_join(c,transformer,true,1,load,true,0));
 CHECK(cd_reset(c));
 CHECK(cd_transformer_monitor(c,transformer));
 double primary,secondary;
 CHECK(!cd_transformer_rms(c,transformer,false,&primary));
 for(unsigned i=0;i<14;i++)CHECK(cd_step(c,.01));
 CHECK(cd_transformer_rms(c,transformer,false,&primary));
 CHECK(cd_transformer_rms(c,transformer,true,&secondary));
 CHECK(fabs(primary-10/sqrt(2.0))<.08);
 CHECK(fabs(secondary-primary*.5)<.08);
 CHECK(cd_transformer_monitor(c,transformer));
 CHECK(cd_transformer_rms(c,transformer,true,&secondary));
 CHECK(cd_reset(c));
 CHECK(!cd_transformer_rms(c,transformer,true,&secondary));
 CHECK(cd_transformer_monitor(c,-1));
 CHECK(!cd_transformer_monitor(c,source));
 cd_destroy(c);
}
static void memory(void) {
 suite="memory import bounds and reset";
 const cd_type types[]={CD_EEPROM1026,CD_ROM23128,CD_EPROM256,CD_EPROM512,CD_EEPROM64,CD_SRAM256,CD_SRAM4008,CD_SRAM1008};
 for(unsigned k=0;k<sizeof types/sizeof *types;++k){cd_circuit *c=cd_create();CHECK(c);int n=cd_add(c,types[k],0,false,0);CHECK(n>=0);
  unsigned capacity=types[k]==CD_EEPROM1026?131072:cd_parallel_capacity(types[k]);
  unsigned char expected[]={0x00,0x55,0xaa,0xff},actual[4];CHECK(capacity>=sizeof expected);
  CHECK(cd_eeprom_write_memory(c,n,capacity-sizeof expected,expected,sizeof expected));
  CHECK(cd_eeprom_read_memory(c,n,capacity-sizeof actual,actual,sizeof actual));CHECK(!memcmp(expected,actual,sizeof actual));
  CHECK(!cd_eeprom_write_memory(c,n,capacity-1,expected,sizeof expected));
  CHECK(cd_eeprom_read_memory(c,n,capacity-sizeof actual,actual,sizeof actual));CHECK(!memcmp(expected,actual,sizeof actual));
  CHECK(cd_reset(c));CHECK(cd_eeprom_read_memory(c,n,capacity-sizeof actual,actual,sizeof actual));CHECK(!memcmp(expected,actual,sizeof actual));cd_destroy(c);
 }
}
static void audio(void) {
 suite="VGM demos and malformed input";
 for(unsigned i=0;i<4;++i){size_t count;const char *name;const unsigned char *bytes=cd_audio_demo(i,&count,&name);CHECK(bytes&&name&&count>=64);
  cd_vgm_program program;char error[256];CHECK(cd_vgm_parse(bytes,count,&program,error,sizeof error));CHECK(program.count>0&&program.clock>0);cd_vgm_free(&program);
  CHECK(!cd_vgm_parse(bytes,16,&program,error,sizeof error));
  unsigned char *bad=malloc(count);CHECK(bad);memcpy(bad,bytes,count);bad[0]='!';CHECK(!cd_vgm_parse(bad,count,&program,error,sizeof error));free(bad);
 }
}
int main(void){gates();combinational();timing_and_storage();analogue();transformer_rms();memory();audio();puts("Simulator tests passed: gates, 512 sums, 64 decoder patterns, tri-state, propagation, DFF, DC/RC, transformer RMS, eight memories, VGM");return 0;}
