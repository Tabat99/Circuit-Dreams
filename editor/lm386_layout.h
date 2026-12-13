/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* LM386 symbol dimensions and terminal placement. */
#ifndef ED_LM386_LAYOUT_H
#define ED_LM386_LAYOUT_H
#include <stdbool.h>
/* Editor pin IDs are unchanged: +, -, GAIN1, GAIN8, BYPASS, VS, GND;
   output 0 is physical pin 5. Coordinates are shared by drawing and routing. */
enum { ED_LM386_WIDTH=192, ED_LM386_HEIGHT=176,
       ED_LM386_BASE=48, ED_LM386_TIP=144,
       ED_LM386_TOP=44, ED_LM386_BOTTOM=140, ED_LM386_CENTRE=92 };
/* Return the position of a terminal on the LM386 symbol. */
static inline void ed_lm386_pin(bool output,unsigned p,float*x,float*y) {
    static const float xy[7][2]={{0,76},{0,108},{64,28},{96,28},
                                {64,156},{128,28},{96,156}};
    if(output){*x=ED_LM386_WIDTH;*y=ED_LM386_CENTRE;}
    else if(p<7){*x=xy[p][0];*y=xy[p][1];}
    else {*x=0;*y=0;}
}
/* Return the outward direction of an LM386 terminal. */
static inline void ed_lm386_normal(bool output,unsigned p,float*x,float*y) {
    *x=output?1:p<2?-1:0;
    *y=output||p<2?0:(p==4||p==6)?1:-1;
}
#endif
