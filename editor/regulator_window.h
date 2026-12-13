/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Fixed parts: properties describe the model; no hidden source or rail binding. */
static bool regulator_event(App*a,SDL_Event*e) {
 if(a->modal!=ED_MODAL_REGULATOR)return false;
 float w=fminf(720,WIDTH-24),h=360,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
 if((e->type==SDL_EVENT_KEY_DOWN&&(e->key.key==SDLK_ESCAPE||e->key.key==SDLK_RETURN)) ||
    (e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT&&inside(e->button.x,e->button.y,x+16,y+h-52,120,28)))a->modal=0;
 return true;
}
/* Draw the regulator window. */
static void draw_regulator_window(App*a) {
 EdNode*n=&a->doc.node[a->selected];
 float w=fminf(720,WIDTH-24),h=360,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
 fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
 char s[160];snprintf(s,sizeof s,"%s - FIXED VOLTAGE REGULATOR",component_full(n->type));text(a,x+16,y+24,s);
 snprintf(s,sizeof s,"Output: %+.4g V relative to its GND pin",cd_regulator_voltage(n->type));text(a,x+16,y+64,s);
 text(a,x+16,y+96,"Wire IN, GND and OUT. No assigned rails or internal supply.");
 text(a,x+16,y+128,"Model: 2 V dropout, 1 A limit, 0.1 ohm output slope.");
 text(a,x+16,y+160,"5 mA ground current. Input must have the correct polarity.");
 text(a,x+16,y+192,"Input rating: 35 V maximum relative to the GND pin.");
 text(a,x+16,y+224,"Add bypass capacitors as described in Help.");
 text(a,x+16,y+256,"Simplified model: no heat, startup, noise or stability simulation.");
 button(a,x+16,y+h-52,120,"Close",false);
}
