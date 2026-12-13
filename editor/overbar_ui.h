/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* A deliberate conversion: older text is never silently reinterpreted. */
static void overbar_open(App *a) {
    wire_abort(a);a->file_menu=a->file_export_menu=false;a->modal=32;SDL_StopTextInput(a->window);
}
/* Validate and apply overbar settings. */
static void overbar_apply(App *a,bool enabled) {
    EdDocument *before=malloc(sizeof *before);
    if(!before){notice(a,"Not enough memory to change text formatting");return;}
    *before=a->doc;
    for(unsigned n=0;n<a->doc.nodes;n++)a->doc.node[n].text_overbars=enabled;
    if(memcmp(before,&a->doc,sizeof *before))checkpoint(a,before);
    free(before);a->modal=0;
    notice(a,enabled?"Overbars enabled. Use // for literal slashes; save to keep this change":"Existing component text is now literal; save to keep this change");
}
/* Handle input for the overbar view. */
static bool overbar_event(App *a,SDL_Event *e) {
    if(a->modal!=32)return false;
    if(e->type==SDL_EVENT_QUIT)return false;
    if(e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE){a->modal=0;return true;}
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT) {
        float w=fminf(720,WIDTH-24),h=360,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
        if(inside(e->button.x,e->button.y,x+24,y+h-48,184,28))overbar_apply(a,true);
        else if(inside(e->button.x,e->button.y,x+224,y+h-48,184,28))overbar_apply(a,false);
        else if(inside(e->button.x,e->button.y,x+w-136,y+h-48,112,28))a->modal=0;
    }
    return e->type==SDL_EVENT_KEY_DOWN||e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_INPUT||
        e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_BUTTON_UP||e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_WHEEL;
}
/* Draw the overbar window. */
static void draw_overbar_window(App *a) {
    float w=fminf(720,WIDTH-24),h=360,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
    fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
    text(a,x+24,y+24,"TEXT OVERBARS - ENTIRE DESIGN");
    text(a,x+24,y+64,"New components support slash formatting. Older ones stay literal.");
    text(a,x+24,y+96,"/CLR     bars CLR; ends at whitespace or punctuation.");
    text(a,x+24,y+124,"/{Output Enable}     bars a phrase.    //     shows a slash.");
    text(a,x+24,y+156,"Preview:");formatted_text(a,x+112,y+156,"/CLR    /Y0    /{Output Enable}    //",true);
    text(a,x+24,y+198,"Enabling reinterprets slashes in every existing component.");
    text(a,x+24,y+222,"Review paths, fractions and HC/HCT; escape literal slashes as //.");
    text(a,x+24,y+250,"Text editors show the source. Undo restores the previous mode.");
    text(a,x+24,y+274,"Matching net labels still require exactly the same source name.");
    button(a,x+24,y+h-48,184,"Enable overbars",false);
    button(a,x+224,y+h-48,184,"Use literal text",false);
    button(a,x+w-136,y+h-48,112,"Cancel",false);
}
