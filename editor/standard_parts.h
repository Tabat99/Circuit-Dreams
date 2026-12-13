/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Pin labels and classification for standard logic IC symbols. */
#ifndef ED_STANDARD_PARTS_H
#define ED_STANDARD_PARTS_H
/* Identify components that use standard IC symbol geometry. */
static inline bool ed_standard_ic(cd_type t) {
  return (t >= CD_SHIFT595 && t <= CD_SCHMITT14) || t == CD_DRIVER4511 || (t >= CD_BUFFER244 && t <= CD_LM319);
}
/* Return the requested terminal label for a standard logic IC. */
static inline const char *ed_standard_pin(cd_type t, bool out, unsigned p) {
  static const char *s95[]={"A1 (2)","A2 (4)","A3 (6)","A4 (8)","A5 (12)","A6 (14)","A7 (16)","A8 (18)","/G1 (1)","/G2 (19)"};
  static const char *q95[]={"Y1 (3)","Y2 (5)","Y3 (7)","Y4 (9)","Y5 (11)","Y6 (13)","Y7 (15)","Y8 (17)"};
  static const char *s319[]={"1+ (4)","1- (5)","2+ (9)","2- (10)","GND1 (3)","GND2 (8)","V+ (11)","V- (6)"};
  static const char *q319[]={"OUT1 (12)","OUT2 (7)"};
  if(t==CD_BUFFER95)return out?q95[p]:s95[p];
  if(t==CD_LM319)return out?q319[p]:s319[p];
  if(cd_is_parallel(t)) {
    static char labels[7][2][CD_MAX_INPUTS][32];
    unsigned a=cd_parallel_address_bits(t),index=t-CD_ROM23128;
    unsigned addr28[]={10,9,8,7,6,5,4,3,25,24,21,23,2,26,27,1};
    unsigned addr32[]={12,11,10,9,8,7,6,5,27,26,23,25,4,28,3,31,2,30,1};
    unsigned data28[]={11,12,13,15,16,17,18,19},data32[]={13,14,15,17,18,19,20,21};
    bool wide=t==CD_SRAM4008||t==CD_SRAM1008,io=t>=CD_EEPROM64;
    char*dest=labels[index][out?1:0][p];
    if(out|| (io&&p>=a&&p<a+8)){
      unsigned d=out?p:p-a;snprintf(dest,32,"D%u (%u)%s",d,wide?data32[d]:data28[d],io?" I/O":"");
    }else if(p<a)snprintf(dest,32,"A%u (%u)",p,wide?addr32[p]:addr28[p]);
    else{
      unsigned k=p-a-(io?8:0);
      if(t==CD_ROM23128)snprintf(dest,32,"CS%u (%u)",k+1,k==0?20:k==1?22:27);
      else if(t==CD_EPROM256&&k==2)snprintf(dest,32,"VPP (1)");
      else if(t==CD_SRAM1008&&k==3)snprintf(dest,32,"CE2 (30)");
      else snprintf(dest,32,"%s (%u)",k==0?"/CE":k==1?(t==CD_EPROM512?"/OE-VPP":"/OE"):"/WE",
                    k==0?(wide?22:20):k==1?(wide?24:22):(wide?29:27));
    }return dest;
  }
  static const char *s595[] = {"SER (14)", "SRCLK (11)", "RCLK (12)",
                               "/SRCLR (10)", "/OE (13)"};
  static const char *q595[] = {"QA (15)", "QB (1)", "QC (2)",
                               "QD (3)",  "QE (4)", "QF (5)",
                               "QG (6)",  "QH (7)", "QH' (9)"};
  static const char *s165[] = {
      "A (11)", "B (12)", "C (13)",   "D (14)",  "E (3)",      "F (4)",
      "G (5)",  "H (6)",  "SER (10)", "CLK (2)", "/SH_LD (1)", "CLK_INH (15)"};
  static const char *q165[] = {"QH (9)", "/QH (7)"};
  static const char *s148[] = {"/I0 (10)", "/I1 (11)", "/I2 (12)",
                               "/I3 (13)", "/I4 (1)",  "/I5 (2)",
                               "/I6 (3)",  "/I7 (4)",  "/EI (5)"};
  static const char *q148[] = {"/A0 (9)", "/A1 (7)", "/A2 (6)", "/GS (14)",
                               "/EO (15)"};
  static const char *s139[] = {"1A0 (2)",  "1A1 (3)",  "/1E (1)",
                               "2A0 (14)", "2A1 (13)", "/2E (15)"};
  static const char *q139[] = {"/1Y0 (4)",  "/1Y1 (5)",  "/1Y2 (6)",
                               "/1Y3 (7)",  "/2Y0 (12)", "/2Y1 (11)",
                               "/2Y2 (10)", "/2Y3 (9)"};
  static const char *s245[] = {
      "A1 (2) I/O",  "A2 (3) I/O",  "A3 (4) I/O",  "A4 (5) I/O",  "A5 (6) I/O",
      "A6 (7) I/O",  "A7 (8) I/O",  "A8 (9) I/O",  "B1 (18) I/O", "B2 (17) I/O",
      "B3 (16) I/O", "B4 (15) I/O", "B5 (14) I/O", "B6 (13) I/O", "B7 (12) I/O",
      "B8 (11) I/O", "DIR (1)",     "/OE (19)"};
  static const char *s14[] = {"1A (1)", "2A (3)",  "3A (5)",
                              "4A (9)", "5A (11)", "6A (13)"};
  static const char *q14[] = {"1Y (2)", "2Y (4)",  "3Y (6)",
                              "4Y (8)", "5Y (10)", "6Y (12)"};
  static const char *s4511[] = {"A (7)",   "B (1)",   "C (2)", "D (6)",
                                "/LT (3)", "/BL (4)", "LE (5)"};
  static const char *q4511[] = {"a (13)", "b (12)", "c (11)", "d (10)",
                                "e (9)",  "f (15)", "g (14)"};
  static const char *b244[]={"1A1 (2)","1A2 (4)","1A3 (6)","1A4 (8)","2A1 (11)","2A2 (13)","2A3 (15)","2A4 (17)","/1OE (1)","/2OE (19)"};
  static const char *q244[]={"1Y1 (18)","1Y2 (16)","1Y3 (14)","1Y4 (12)","2Y1 (9)","2Y2 (7)","2Y3 (5)","2Y4 (3)"};
  static const char *b541[]={"A1 (2)","A2 (3)","A3 (4)","A4 (5)","A5 (6)","A6 (7)","A7 (8)","A8 (9)","/G1 (1)","/G2 (19)"};
  static const char *q541[]={"Y1 (18)","Y2 (17)","Y3 (16)","Y4 (15)","Y5 (14)","Y6 (13)","Y7 (12)","Y8 (11)"};
  static const char *l259[]={"S0 (1)","S1 (2)","S2 (3)","D (13)","/G (14)","/CLR (15)"};
  static const char *q259[]={"Q0 (4)","Q1 (5)","Q2 (6)","Q3 (7)","Q4 (9)","Q5 (10)","Q6 (11)","Q7 (12)"};
  static const char *a283[]={"A1 (5)","A2 (3)","A3 (14)","A4 (12)","B1 (6)","B2 (2)","B3 (15)","B4 (11)","C0 (7)"};
  static const char *q283[]={"S1 (4)","S2 (1)","S3 (13)","S4 (10)","C4 (9)"};
  static const char *d159[]={"1A (4)","1B (5)","1EN (6)","2A (10)","2B (11)","2EN (9)"};
  static const char *q159[]={"1Y (3)","1Z (2)","2Y (12)","2Z (13)"};
  if(t==CD_BUFFER244||t==CD_BUFFER240)return out?q244[p]:b244[p];
  if(t==CD_BUFFER541)return out?q541[p]:b541[p];
  if(t==CD_LATCH259)return out?q259[p]:l259[p];
  if(t==CD_ADDER283)return out?q283[p]:a283[p];
  if(t==CD_DRIVER75159)return out?q159[p]:d159[p];
  if (t == CD_SHIFT595)
    return out ? q595[p] : s595[p];
  if (t == CD_SHIFT165)
    return out ? q165[p] : s165[p];
  if (t == CD_ENCODER148)
    return out ? q148[p] : s148[p];
  if (t == CD_DECODER139)
    return out ? q139[p] : s139[p];
  if (t == CD_TRANSCEIVER245)
    return s245[p];
  if (t == CD_SCHMITT14)
    return out ? q14[p] : s14[p];
  if (t == CD_DRIVER4511)
    return out ? q4511[p] : s4511[p];
  return NULL;
}
#endif
