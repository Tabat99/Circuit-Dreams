/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Section boxes are visual NOTE objects. Edges select/move; interiors do not
   intercept circuitry, route wires, or imply electrical/group connections. */
static const unsigned char section_rgb[8][3] = {
  {255,255,255},{250,211,91},{91,219,235},{107,222,149},
  {245,164,92},{128,170,255},{226,142,215},{158,170,186}
};
static const char *section_colours[8] = {"White","Yellow","Cyan","Green","Orange","Blue","Pink","Grey"};
static const char *section_styles[4] = {"Short dots","Dot-dash","Dashes","Solid"};
/* Apply the current section-box resize drag. */
static void section_resize(App *a,float x,float y) {
  if(a->drag<0 || !a->section_resizing)return;
  EdNode*n=&a->doc.node[a->drag];const EdNode*old=&a->drag_start.node[a->drag];
  float px=snap(wx(a,x)),py=snap(wy(a,y));
  float left=old->x,top=old->y,right=left+old->section_width,bottom=top+old->section_height;
  if(a->section_corner&1)right=fmaxf(left+64,fminf(left+200000,px));
  else left=fmaxf(-100000,fminf(right-64,fmaxf(right-200000,px)));
  if(a->section_corner&2)bottom=fmaxf(top+64,fminf(top+200000,py));
  else top=fmaxf(-100000,fminf(bottom-64,fmaxf(bottom-200000,py)));
  n->x=left;n->y=top;n->section_width=right-left;n->section_height=bottom-top;
}
/* Start resizing a section box from its selected corner. */
static bool section_begin_resize(App*a,float x,float y) {
  if(a->modal || a->help || a->tool>=0 || a->source>=0 || a->selected<0 || !canvas(a,x,y))return false;
  EdNode*n=&a->doc.node[a->selected];if(!n->section_box)return false;
  for(unsigned k=0;k<4;k++) {
    float hx=sx(a,n->x+((k&1)?n->section_width:0));
    float hy=sy(a,n->y+((k&2)?n->section_height:0));
    if(fabsf(x-hx)<=8 && fabsf(y-hy)<=8) {
      a->drag=a->selected;a->drag_start=a->doc;a->section_corner=k;a->section_resizing=true;
      SDL_CaptureMouse(true);return true;
    }
  }
  return false;
}
/* Handle input for the section view. */
static bool section_event(App*a,SDL_Event*e) {
  if(a->section_resizing && ((e->type==SDL_EVENT_KEY_DOWN && e->key.key==SDLK_ESCAPE) ||
     e->type==SDL_EVENT_WINDOW_FOCUS_LOST || e->type==SDL_EVENT_WINDOW_RESIZED ||
     e->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e->type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED)) {
    a->doc=a->drag_start;a->section_resizing=false;a->drag=-1;SDL_CaptureMouse(false);return true;
  }
  if(a->modal!=ED_MODAL_SECTION)return false;
  if(a->selected<0 || (unsigned)a->selected>=a->doc.nodes || !a->doc.node[a->selected].section_box){a->modal=0;return true;}
  if(e->type==SDL_EVENT_KEY_DOWN && e->key.key==SDLK_ESCAPE){a->modal=0;return true;}
  if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button==SDL_BUTTON_LEFT) {
    float w=fminf(720,WIDTH-24),h=400,x=(WIDTH-w)/2,y=(HEIGHT-h)/2;
    float cell=(w-32)/4,px=e->button.x,py=e->button.y;
    EdDocument before=a->doc;EdNode*n=&a->doc.node[a->selected];
    for(unsigned k=0;k<4;k++)if(inside(px,py,x+16+cell*k,y+92,cell-8,28))n->section_style=k;
    for(unsigned k=0;k<8;k++)if(inside(px,py,x+16+cell*(k%4),y+182+44*(k/4),cell-8,28))n->section_colour=k;
    if(memcmp(&before,&a->doc,sizeof before))checkpoint(a,&before);
    if(inside(px,py,x+16,y+h-64,180,28)){note_open(a);return true;}
    if(inside(px,py,x+w-108,y+h-64,92,28))a->modal=0;
  }
  return true;
}
/* Draw the section window. */
static void draw_section_window(App*a) {
  float w=fminf(720,WIDTH-24),h=400,x=(WIDTH-w)/2,y=(HEIGHT-h)/2,cell=(w-32)/4;
  EdNode*n=&a->doc.node[a->selected];fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
  text(a,x+16,y+24,"SECTION BOX - VISUAL ONLY");text(a,x+16,y+68,"Line style");
  for(unsigned k=0;k<4;k++)button(a,x+16+cell*k,y+92,cell-8,section_styles[k],n->section_style==k);
  text(a,x+16,y+156,"Colour");
  for(unsigned k=0;k<8;k++)button(a,x+16+cell*(k%4),y+182+44*(k/4),cell-8,section_colours[k],n->section_colour==k);
  text(a,x+16,y+284,"Drag a border to move; drag a corner handle to resize.");
  text(a,x+16,y+308,"Objects inside remain independent. Changes apply immediately.");
  button(a,x+16,y+h-64,180,"Edit caption...",false);button(a,x+w-108,y+h-64,92,"Close",false);
}
/* Draw the visible portion of a styled section-box edge. */
static void section_edge(App*a,float x,float y,float end,bool vertical,unsigned style) {
  SDL_Rect clip;SDL_GetRenderClipRect(a->renderer,&clip);
  float clip_start = vertical ? clip.y : clip.x;
  float clip_end = clip_start + (vertical ? clip.h : clip.w);
  float fixed=vertical?x:y;
  if(fixed<(vertical?clip.x:clip.y)-2 || fixed>(vertical?clip.x+clip.w:clip.y+clip.h)+2)return;
  float start=vertical?y:x,length=end-start;
  static const float pattern[3][4]={{2,6,0,0},{10,5,2,5},{12,8,0,0}};
  if(style==3){SDL_RenderLine(a->renderer,x,y,vertical?x:end,vertical?end:y);return;}
  unsigned count=style==1?4:2;float period=0;
  for(unsigned k=0;k<count;k++)period+=pattern[style][k]*a->zoom;
  period=fmaxf(2,period);
  float first=floorf(fmaxf(0,clip_start-start-period)/period)*period;
  float last=fminf(length,clip_end-start+period);
  for(float p=first;p<=last;p+=period) {
    float q=p;
    for(unsigned k=0;k<count;k++) {
      float run=pattern[style][k]*a->zoom;
      if(!(k&1) && q<length) {
        float lo=fmaxf(0,q),hi=fminf(length,q+fmaxf(1,run));
        SDL_RenderLine(a->renderer,vertical?x:x+lo,vertical?y+lo:y,vertical?x:x+hi,vertical?y+hi:y);
      }
      q+=run;
    }
  }
}
/* Draw the sections. */
static void draw_sections(App*a) {
  for(unsigned i=0;i<a->doc.nodes;i++) {
    EdNode*n=&a->doc.node[i];if(!n->section_box)continue;
    float x=sx(a,n->x),y=sy(a,n->y),w=n->section_width*a->zoom,h=n->section_height*a->zoom;
    const unsigned char*c=section_rgb[n->section_colour];color(a,c[0],c[1],c[2]);
    section_edge(a,x,y,x+w,false,n->section_style);section_edge(a,x,y+h,x+w,false,n->section_style);
    section_edge(a,x,y,y+h,true,n->section_style);section_edge(a,x+w,y,y+h,true,n->section_style);
    if(*n->note_text) {
      EdTextRow rows[ED_NOTE_TEXT+1];size_t columns;
      size_t count=nt_canvas_format(n->note_text,rows,ED_NOTE_TEXT+1,&columns,n->text_overbars);
      float font=a->zoom*(n->note_size+1);SDL_Rect saved,box={(int)(x+8),(int)(y+8),(int)fmaxf(0,w-16),(int)fmaxf(0,h-16)},clipped;
      SDL_GetRenderClipRect(a->renderer,&saved);
      if(SDL_GetRectIntersection(&saved,&box,&clipped)) {
        SDL_SetRenderClipRect(a->renderer,&clipped);SDL_SetRenderScale(a->renderer,a->pixel_scale*font,a->pixel_scale*font);
        a->text_overbars=n->text_overbars;
        for(size_t row=0;row<count && (12+18*row)*font<h-8;row++) {
          char line[ED_NOTE_TEXT+1];size_t len=rows[row].end-rows[row].start;
          memcpy(line,n->note_text+rows[row].start,len);line[len]=0;
          float free_width=fmaxf(0,w-24*a->zoom-8*font*(float)ed_text_columns(line,n->text_overbars));
          float offset=free_width*(n->note_alignment==1?.5f:n->note_alignment==2?1:0);
          text(a,(x+12*a->zoom+offset)/font,(y+(12+18*row*(n->note_size+1))*a->zoom)/font,line);
        }
        SDL_SetRenderScale(a->renderer,a->pixel_scale,a->pixel_scale);SDL_SetRenderClipRect(a->renderer,&saved);
      }
    }
    if((int)i==a->selected || a->selection[i])for(unsigned k=0;k<4;k++)
      border(a,x+((k&1)?w:0)-4,y+((k&2)?h:0)-4,8,8,69,217,181);
  }
  a->text_overbars=false;
}
