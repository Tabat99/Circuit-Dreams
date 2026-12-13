/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* AC properties use the existing bounded numeric editor. Apply is transactional. */
static void ac_open(App*a){
 EdNode*n=&a->doc.node[a->selected];a->modal=ED_MODAL_AC;a->hw_field=0;a->hw_message[0]=0;
 a->ac_rms_entry=n->ac_rms;
 double v[6];if(n->type==CD_AC_SOURCE){v[0]=n->ac.hz;v[1]=n->ac_rms?n->ac.peak/sqrt(2.0):n->ac.peak;v[2]=n->ac.offset;v[3]=n->ac.phase;v[4]=n->ac.resistance;v[5]=0;}
 else if(is_meter(n->type)){v[0]=n->meter_mode;v[1]=n->meter_span;v[2]=v[3]=v[4]=v[5]=0;}
 else{v[0]=n->transformer.ratio;v[1]=n->transformer.primary_h;v[2]=n->transformer.primary_r;v[3]=n->transformer.secondary_r;v[4]=n->transformer.coupling;v[5]=n->transformer.reversed;}
 for(unsigned k=0;k<6;k++)snprintf(a->hw_text[k],1100,"%.9g",v[k]);
 SDL_strlcpy(a->input,a->hw_text[0],sizeof a->input);a->caret=strlen(a->input);a->replace_text=true;SDL_StartTextInput(a->window);
}
/* Validate and apply AC settings. */
static void ac_apply(App*a){
 EdNode*n=&a->doc.node[a->selected];unsigned count=n->type==CD_AC_SOURCE?5:is_meter(n->type)?2:6;double v[6]={0};hw_focus(a,a->hw_field);
 for(unsigned k=0;k<count;k++)if(!hw_number(a->hw_text[k],&v[k])){strcpy(a->hw_message,"Enter finite numbers in every field.");return;}
 cd_ac_model ac={v[0],v[1]*(a->ac_rms_entry?sqrt(2.0):1),v[2],v[3],v[4]};
 if(ac.peak>1000&&ac.peak<1000+1e-8)ac.peak=1000;cd_transformer_model tr={v[0],v[1],v[2],v[3],v[4],v[5]==1};
 if(is_meter(n->type)){if(v[0]<0||v[0]>2||floor(v[0])!=v[0]||v[1]<.0001||v[1]>1000){strcpy(a->hw_message,"Mode 0, 1 or 2; window 0.0001..1000 simulated seconds.");return;}}
 else if(n->type==CD_AC_SOURCE?!cd_ac_valid(&ac):(!cd_transformer_valid(&tr)||(v[5]!=0&&v[5]!=1))){strcpy(a->hw_message,n->type==CD_AC_SOURCE?"Limit: 1000V peak / 707.1V RMS; offset +/-1000V; Hz .01..100k.":"Invalid/stiff model: ratio .01..100, L 1uH..1000H, R>=.01, k<=.9999.");return;}
 EdDocument before=a->doc;if(is_meter(n->type)){n->meter_mode=(unsigned)v[0];n->meter_span=v[1];}else if(n->type==CD_AC_SOURCE){n->ac=ac;n->ac_rms=a->ac_rms_entry;}else n->transformer=tr;
 if(commit(a,&before)){a->modal=0;SDL_StopTextInput(a->window);notice(a,"AC settings applied; simulation reset");}
}
/* Convert the displayed AC amplitude between peak and RMS. */
static void ac_source_units(App*a,bool rms){
 if(a->ac_rms_entry==rms)return;
 hw_focus(a,a->hw_field);double v;
 if(!hw_number(a->hw_text[1],&v)||v<0){strcpy(a->hw_message,"Enter a valid amplitude before changing units.");return;}
 snprintf(a->hw_text[1],1100,"%.12g",v*(rms?1/sqrt(2.0):sqrt(2.0)));
 a->ac_rms_entry=rms;a->hw_message[0]=0;
 if(a->hw_field==1){SDL_strlcpy(a->input,a->hw_text[1],sizeof a->input);a->caret=strlen(a->input);a->replace_text=true;}
}
/* Fill the AC source fields with the mains preset. */
static void ac_mains_preset(App*a){
 hw_focus(a,a->hw_field);
 strcpy(a->hw_text[0],"50");strcpy(a->hw_text[1],"240");strcpy(a->hw_text[2],"0");strcpy(a->hw_text[3],"0");
 a->ac_rms_entry=true;a->hw_message[0]=0;
 SDL_strlcpy(a->input,a->hw_text[a->hw_field],sizeof a->input);a->caret=strlen(a->input);a->replace_text=true;
}
/* Handle input for the AC view. */
static bool ac_event(App*a,SDL_Event*e){
 if(a->modal!=ED_MODAL_AC)return false;
 float w=fminf(720,WIDTH-24),h=ac_window_height(a),x=(WIDTH-w)/2,y=(HEIGHT-h)/2;unsigned count=a->doc.node[a->selected].type==CD_AC_SOURCE?5:is_meter(a->doc.node[a->selected].type)?2:6;
 if (e->type == SDL_EVENT_KEY_DOWN) {
  SDL_Keycode key = e->key.key;
  if (key == SDLK_ESCAPE) {
   a->modal = 0;
   SDL_StopTextInput(a->window);
  } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
   ac_apply(a);
  } else if (key == SDLK_SPACE && transformer_window(a)) {
   if (!e->key.repeat)
    run_pause(a);
  } else if (key == SDLK_TAB) {
   hw_focus(a, (a->hw_field + 1) % count);
  } else {
   hw_key(a, e, 24);
  }
 }
 else if(e->type==SDL_EVENT_TEXT_INPUT)hw_insert(a,e->text.text,24);
 else if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT){
 if(a->doc.node[a->selected].type==CD_AC_SOURCE){
  if(inside(e->button.x,e->button.y,x+16,y+288,88,28))ac_source_units(a,false);
  if(inside(e->button.x,e->button.y,x+112,y+288,88,28))ac_source_units(a,true);
  if(inside(e->button.x,e->button.y,x+304,y+288,280,28))ac_mains_preset(a);
 }
  for (unsigned f = 0; f < count; f++)
   if (inside(e->button.x, e->button.y, x + 304, y + 56 + 44 * f, w - 328, 28))
    hw_focus(a, f);
  if (inside(e->button.x, e->button.y, x + 16, y + h - 60, 120, 28))
   ac_apply(a);
  else if (inside(e->button.x, e->button.y, x + 152, y + h - 60, 120, 28)) {
   a->modal = 0;
   SDL_StopTextInput(a->window);
  }
 }
 return true;
}
/* Draw the AC window. */
/* Show RMS across each winding and use the draft ratio for the ideal estimate. */
static void draw_transformer_readings(App *a, float x, float y) {
 double primary, secondary, ratio;
 bool primary_ready = cd_transformer_rms(a->runtime, a->selected, false, &primary);
 bool secondary_ready = cd_transformer_rms(a->runtime, a->selected, true, &secondary);
 const char *draft = a->hw_field == 0 ? a->input : a->hw_text[0];
 char primary_text[24] = "--", secondary_text[24] = "--", line[90];
 if (primary_ready)
  snprintf(primary_text, sizeof primary_text, "%.4g", primary);
 if (secondary_ready)
  snprintf(secondary_text, sizeof secondary_text, "%.4g", secondary);
 snprintf(line, sizeof line, "AC RMS (V)   Primary: %s   Secondary: %s", primary_text, secondary_text);
 text(a, x, y, line);
 if (primary_ready && hw_number(draft, &ratio) && ratio >= .01 && ratio <= 100)
  snprintf(line, sizeof line, "Ideal secondary (draft ratio): %.4g V RMS", primary / ratio);
 else
  snprintf(line, sizeof line, "Ideal secondary (draft ratio): --");
 text(a, x, y + 20, line);
 text(a, x, y + 40, a->running
      ? "Space: pause   RMS window: 0.1 simulated seconds"
      : "Space: run   Readings hold while paused");
}

/* Draw the shared properties window for AC sources, transformers and meters. */
static void draw_ac_window(App*a){
 float w=fminf(720,WIDTH-24),h=ac_window_height(a),x=(WIDTH-w)/2,y=(HEIGHT-h)/2;EdNode*n=&a->doc.node[a->selected];bool source=n->type==CD_AC_SOURCE;
 fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);text(a,x+16,y+20,source?"AC SINE SOURCE":is_meter(n->type)?"METER MEASUREMENT MODE":"LINEAR TWO-WINDING TRANSFORMER");
 const char*src[]={"Frequency (Hz)","Amplitude (V peak, not RMS)","DC offset (V)","Phase (degrees)","Source resistance (ohm)"};
 const char*tr[]={"Turns ratio primary:secondary n:1","Primary inductance (H)","Primary resistance (ohm)","Secondary resistance (ohm)","Coupling k (0..0.9999)","Reverse secondary (0=no, 1=yes)"};
 const char*meter[]={"Mode: 0=instant, 1=AC, 2=AC+DC","RMS window (simulated seconds)"};
 for(unsigned f=0;f<(source?5u:is_meter(n->type)?2u:6u);f++){text(a,x+16,y+64+44*f,source?(f==1?(a->ac_rms_entry?"Amplitude (V RMS)":"Amplitude (V peak)"):src[f]):is_meter(n->type)?meter[f]:tr[f]);hw_box(a,x+304,y+56+44*f,w-328,f);}
 if(source){button(a,x+16,y+288,88,"Peak",!a->ac_rms_entry);button(a,x+112,y+288,88,"RMS",a->ac_rms_entry);button(a,x+304,y+288,280,"240V RMS / 50Hz preset",false);}
 char b[110];if(is_meter(n->type))snprintf(b,sizeof b,"RMS: allow one full window. Include whole cycles for stable readings.");else if(source)snprintf(b,sizeof b,"Sine AC RMS = peak / sqrt(2). Vpp = 2 x peak.");else snprintf(b,sizeof b,"Ls = %.5g H. Linear core: no saturation, heating or safety rating.",n->transformer.primary_h/(n->transformer.ratio*n->transformer.ratio));
 text(a,x+16,y+332,b);
 if(transformer_window(a))draw_transformer_readings(a,x+16,y+356);
 button(a,x+16,y+h-60,120,"Apply",false);button(a,x+152,y+h-60,120,"Cancel",false);text(a,x+16,y+h-20,a->hw_message);
}
