/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Included beside the other unboxed analogue symbols. */
static void speaker_caption(App*a,const EdNode*n,float x,float y,const char*label,float size){
    float font=size*a->zoom;
    SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
    text(a,sx(a,n->x+x)/font,sy(a,n->y+y)/font,label);
    SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);
}
/* Draw the speaker. */
static void draw_speaker(App*a,const EdNode*n,unsigned index,bool selected){
    double watts=0;bool over=false;
    bool valid=cd_speaker_status(a->runtime,index,&watts,&over);
    color(a,over?245:selected?73:201,over?170:selected?217:213,over?55:selected?192:229);
    gate_line(a,n,0,44,32,44);gate_line(a,n,0,76,32,76);
    gate_line(a,n,32,36,56,36);gate_line(a,n,32,36,32,84);
    gate_line(a,n,32,84,56,84);gate_line(a,n,56,36,56,84);
    gate_line(a,n,56,36,96,12);gate_line(a,n,96,12,96,108);
    gate_line(a,n,96,108,56,84);
    if(a->zoom>=.5f){
        speaker_caption(a,n,8,28,"+",.8f);speaker_caption(a,n,8,60,"-",.8f);
        float size=fminf(.85f,44/(8*fmaxf(1,(float)strlen(n->designator))));
        speaker_caption(a,n,8,4,n->designator,size);
        speaker_caption(a,n,8,112,"8 ohm  0.5W",.75f);
        char label[48];
        if(valid)snprintf(label,sizeof label,over?"OVER %.3gW":"%.3gW",watts);
        else snprintf(label,sizeof label,"OFF / no ref");
        speaker_caption(a,n,8,128,label,.75f);
    }
}
