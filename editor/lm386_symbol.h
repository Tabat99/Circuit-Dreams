/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Schematic rendering for the LM386 audio amplifier. */
#include "lm386_layout.h"
/* Included after gate_line() and the ordinary canvas text helpers. */
static void lm386_caption(App*a,const EdNode*n,float x,float y,const char*label,float size) {
    float font=size*a->zoom;
    SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
    text(a,sx(a,n->x+x)/font,sy(a,n->y+y)/font,label);
    SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
}
/* Draw the LM386. */
static void draw_lm386(App*a,const EdNode*n,bool selected) {
    color(a,selected?73:201,selected?217:213,selected?192:229);
    gate_line(a,n,ED_LM386_BASE,ED_LM386_TOP,ED_LM386_BASE,ED_LM386_BOTTOM);
    gate_line(a,n,ED_LM386_BASE,ED_LM386_TOP,ED_LM386_TIP,ED_LM386_CENTRE);
    gate_line(a,n,ED_LM386_BASE,ED_LM386_BOTTOM,ED_LM386_TIP,ED_LM386_CENTRE);
    for(unsigned p=0;p<ed_visible_inputs(n);p++) {
        float x,y;ed_lm386_pin(false,p,&x,&y);
        if(p<2)gate_line(a,n,x,y,ED_LM386_BASE,y);
        else {
            bool lower=p==4||p==6;
            float edge=lower?ED_LM386_BOTTOM-(x-ED_LM386_BASE)*.5f:
                             ED_LM386_TOP+(x-ED_LM386_BASE)*.5f;
            gate_line(a,n,x,y,x,edge);
        }
    }
    gate_line(a,n,ED_LM386_TIP,ED_LM386_CENTRE,ED_LM386_WIDTH,ED_LM386_CENTRE);
    gate_line(a,n,55,76,65,76);gate_line(a,n,60,71,60,81);
    gate_line(a,n,55,108,65,108);
    if(a->zoom>=.5f) {
        lm386_caption(a,n,8,62,"3",.75f);
        lm386_caption(a,n,8,94,"2",.75f);
        lm386_caption(a,n,172,78,"5",.75f);
        lm386_caption(a,n,72,24,"1",.75f);
        lm386_caption(a,n,104,24,"8",.75f);
        lm386_caption(a,n,4,158,"BYPASS 7",.75f);
        if(!n->rail_managed) {
            lm386_caption(a,n,136,24,"VS 6",.75f);
            lm386_caption(a,n,104,158,"GND 4",.75f);
        }
        lm386_caption(a,n,56,87,"LM386N-1",.6f);
        float size=fminf(.85f,44/(8*fmaxf(1,(float)strlen(n->designator))));
        lm386_caption(a,n,8,8,n->designator,size);
    }
}
