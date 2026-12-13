/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Bus creation, connector editing and passive multi-channel capture window. */
static bool bu_number(const char *text,unsigned *value) {
 if(!*text)return false;
 unsigned n=0;
 for(const char *p=text;*p;++p){if(*p<'0'||*p>'9'||n>100000)return false;n=n*10+(unsigned)(*p-'0');}
 *value=n;return true;
}
/* Close the bus or analyser view and end its input session. */
static void bu_close(App *a){a->modal=0;SDL_StopTextInput(a->window);}
/* Initialise a bus or analyser property form. */
static void bu_begin(App *a,unsigned modal) {
 a->modal=(int)modal;a->bus_field=0;a->bus_caret=strlen(a->bus_text[0]);a->bus_replace=true;SDL_StartTextInput(a->window);
}
/* Open the bus properties dialog. */
static void bus_properties_open(App *a,unsigned id,bool creating) {
 a->bus_edit_id=id;a->bus_new=creating;memset(a->bus_text,0,sizeof a->bus_text);
 snprintf(a->bus_text[0],sizeof a->bus_text[0],"%s",id?a->doc.bus[id-1].name:"D");
 snprintf(a->bus_text[1],sizeof a->bus_text[1],"%u",id?a->doc.bus[id-1].maximum:7);
 bu_begin(a,ED_MODAL_BUS);notice(a,"A named bus declares members 0 to the last index (0-255).");
}
/* Find the bus trunk associated with a connector. */
static int bu_wire_for_entry(const EdDocument *d,unsigned node) {
 for(unsigned w=0;w<d->wires;++w)if(d->wire[w].bus_segment==d->node[node].bus_segment&&d->wire[w].bus)return (int)w;
 return -1;
}
/* Open the bus entry dialog. */
static void bus_entry_open(App *a,int node,unsigned wire,double fraction,int side) {
 a->bus_entry_node=node;a->bus_edit_wire=wire;a->bus_fraction=fraction;a->bus_side=side;
 if(node>=0){a->bus_fraction=a->doc.node[node].bus_fraction;a->bus_side=a->doc.node[node].bus_side;}
 memset(a->bus_text,0,sizeof a->bus_text);snprintf(a->bus_text[0],sizeof a->bus_text[0],"%u",node>=0?a->doc.node[node].bus_member:0);
 bu_begin(a,ED_MODAL_BUS_ENTRY);notice(a,"Choose an existing bus member. Other side changes the connector side.");
}
/* Show the analyser in the editor. */
static void analyser_show(App *a) {
 a->analyser_open=true;a->analyser_pick=-1;a->tool=-1;a->help=false;
 if(a->analyser_x==0&&a->analyser_y==0){a->analyser_x=32;a->analyser_y=TOP+48;}
 cd_analyser_info existing;cd_analyser_read(a->runtime,NULL,0,&existing);if(existing.span<=0)analyser_configure(a);
 notice(a,"Logic analyser: click a channel name to assign it; drag the title to move the window.");
}
/* Open the bus range dialog. */
static void bu_bus_range_open(App *a,unsigned bus,unsigned slot) {
 memset(a->bus_text,0,sizeof a->bus_text);
 if(!bus)for(unsigned i=0;i<ED_MAX_BUSES;++i)if(*a->doc.bus[i].name){bus=i+1;break;}
 snprintf(a->bus_text[0],sizeof a->bus_text[0],"%s",bus?a->doc.bus[bus-1].name:"D");
 strcpy(a->bus_text[1],"0");snprintf(a->bus_text[2],sizeof a->bus_text[2],"%u",bus?(unsigned)fmin(7,a->doc.bus[bus-1].maximum):7);
 snprintf(a->bus_text[3],sizeof a->bus_text[3],"%u",slot+1);bu_begin(a,ED_MODAL_BUS_RANGE);
 notice(a,"Assign a bus range to consecutive slots. Assignment never adds electrical wires.");
}
/* Ask for confirmation before overwriting existing analyser channel assignments. */
static bool bu_replace_slots(App *a,unsigned slot,unsigned count,const char *description) {
 bool occupied=false;for(unsigned i=slot;i<slot+count&&i<8;++i)occupied|=*a->doc.analyser.slot[i].net||a->doc.analyser.slot[i].terminal;
 if(!occupied)return true;
 char message[256];snprintf(message,sizeof message,"%s\nReplace assignments in slots %u to %u?",description,slot+1,slot+count);
 const SDL_MessageBoxButtonData buttons[]={{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"},{0,1,"Replace"}};
 SDL_MessageBoxData data={SDL_MESSAGEBOX_WARNING,a->window,"Replace analyser channels?",message,2,buttons,NULL};int answer=0;
 return SDL_ShowMessageBox(&data,&answer)&&answer==1;
}
/* Give input focus to the selected node field. */
static void bu_focus_node(App *a,int node) {
 if(node<0)return;
 if(a->analyser_open){a->analyser_open=false;cd_analyser_stop(a->runtime);}
 a->selected=node;a->selected_wire=-1;
 memset(a->selection,0,sizeof a->selection);a->selection[node]=true;
 a->pan_x=(LEFT+RIGHT)/2-a->doc.node[node].x*a->zoom;
 a->pan_y=(TOP+BOTTOM)/2-(a->doc.node[node].y+44)*a->zoom;
}
/* Commit the bus or analyser after validation. */
static void bu_accept(App *a) {
 EdDocument *before=malloc(sizeof *before);if(!before){notice(a,"Out of memory");return;}*before=a->doc;
 char error[256]="Invalid bus/analyser input";bool ok=false;unsigned first,last,slot,id=a->bus_edit_id;int offender=-1;
 if(a->modal==ED_MODAL_BUS) {
  if(bu_number(a->bus_text[1],&last)) {
   ok=ed_bus_define(&a->doc,&id,a->bus_text[0],last,&offender,error,sizeof error);
   if(ok&&a->bus_new){unsigned w;ok=ed_bus_add(&a->doc,id,a->bus_x,a->bus_y,a->bus_tx,a->bus_ty,&w,error,sizeof error);if(ok)a->selected_wire=(int)w;}
  }
 } else if(a->modal==ED_MODAL_BUS_ENTRY) {
  if(bu_number(a->bus_text[0],&first)&&a->bus_edit_wire<a->doc.wires) {
   if(a->bus_entry_node<0){unsigned n;ok=ed_bus_entry(&a->doc,a->bus_edit_wire,a->bus_fraction,a->bus_side,first,&n,error,sizeof error);if(ok)a->selected=(int)n;}
   else if(first<=a->doc.bus[a->doc.wire[a->bus_edit_wire].bus-1].maximum) {
    EdNode *n=&a->doc.node[a->bus_entry_node];n->bus_member=first;n->bus_side=a->bus_side;
    char prefix[32];memcpy(prefix,a->doc.bus[a->doc.wire[a->bus_edit_wire].bus-1].name,sizeof prefix);
    snprintf(n->net_label,sizeof n->net_label,"%s%u",prefix,first);ok=true;
   } else snprintf(error,sizeof error,"Member is outside this bus range");
  }
 } else if(a->modal==ED_MODAL_BUS_RANGE) {
  id=0;for(unsigned i=0;i<ED_MAX_BUSES;++i)if(!strcmp(a->bus_text[0],a->doc.bus[i].name)){id=i+1;break;}
  if(bu_number(a->bus_text[1],&first)&&bu_number(a->bus_text[2],&last)&&bu_number(a->bus_text[3],&slot)&&slot>=1&&slot<=8&&first<=last&&last-first<8&&last-first+1<=9-slot) {
   char description[160];snprintf(description,sizeof description,"Assign %s%u..%u",a->bus_text[0],first,last);
   if(!bu_replace_slots(a,slot-1,last-first+1,description)){free(before);return;}
   ok=ed_analyser_bus(&a->doc,id,first,last,slot-1,error,sizeof error);
  } else snprintf(error,sizeof error,"Range must fit eight slots; first slot is 1-8");
 } else if(a->modal==ED_MODAL_ANALYSER_SLOT) {
  if(!*a->bus_text[0]||cd_net_name_valid(a->bus_text[0])) {
   EdAnalyserSlot *s=&a->doc.analyser.slot[a->analyser_slot];memset(s,0,sizeof *s);
   if(strlen(a->bus_text[0])<sizeof s->net){snprintf(s->net,sizeof s->net,"%.47s",a->bus_text[0]);ok=true;}
  } else snprintf(error,sizeof error,"Use a valid net label, or an empty value to clear the slot");
 } else if(a->modal==ED_MODAL_ANALYSER_SPAN) {
  char *end;double value=strtod(a->bus_text[0],&end);
  if(*a->bus_text[0]&&!*end&&isfinite(value)&&value>=1e-9&&value<=100){a->doc.analyser.span=value;a->analyser_zoom=value;ok=true;}
  else snprintf(error,sizeof error,"Capture span must be between 1ns and 100 seconds");
 }
 if(ok) {
  ed_bus_sync(&a->doc);
  bool circuit_edit=a->modal==ED_MODAL_BUS||a->modal==ED_MODAL_BUS_ENTRY;
  if(circuit_edit)ok=commit(a,before);else checkpoint(a,before);
  if(ok){a->bus_drawing=false;a->tool=-1;a->wire_tool=false;bu_close(a);if(a->analyser_open)analyser_configure(a);notice(a,circuit_edit?"Bus settings applied; circuit rebuilt.":"Analyser settings applied; circuit state retained, capture cleared.");}
  else {a->selected=a->selected_wire=-1;}
 } else {
  a->doc=*before;notice(a,error);
  if(offender>=0){bu_close(a);bu_focus_node(a,offender);}
 }
 free(before);
}
/* Return the number of editable fields for the current form. */
static unsigned bu_fields(const App *a){return a->modal==ED_MODAL_BUS?2:a->modal==ED_MODAL_BUS_RANGE?4:1;}
/* Check whether a bus or analyser property form is open. */
static bool bu_form_active(const App *a){return a->modal>=ED_MODAL_BUS&&a->modal<=ED_MODAL_ANALYSER_SPAN;}
/* Calculate the bounds of the bus or analyser form dialog. */
static void bu_form_box(App *a,float *x,float *y,float *w,float *h){*w=fminf(650,WIDTH-24);*h=166+42*bu_fields(a);*x=(WIDTH-*w)/2;*y=(HEIGHT-*h)/2;}
/* Insert validated text into the bus or analyser. */
static void bu_insert(App *a,const char *value) {
 char *field=a->bus_text[a->bus_field];size_t count=strlen(value),used=a->bus_replace?0:strlen(field);
 if(count+used>47){notice(a,"Field is too long (47 characters maximum)");return;}
 for(size_t i=0;i<count;++i)if((unsigned char)value[i]<32||(unsigned char)value[i]>126){notice(a,"Use printable ASCII text");return;}
 if(a->bus_replace){field[0]=0;a->bus_caret=0;}
 memmove(field+a->bus_caret+count,field+a->bus_caret,used-a->bus_caret+1);memcpy(field+a->bus_caret,value,count);a->bus_caret+=count;a->bus_replace=false;
}
/* Handle input for the bus form view. */
static bool bus_form_event(App *a,SDL_Event *e) {
 if(!bu_form_active(a))return false;
 if(e->type==SDL_EVENT_QUIT||e->type==SDL_EVENT_WINDOW_RESIZED||e->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)return false;
 if(e->type==SDL_EVENT_TEXT_INPUT){bu_insert(a,e->text.text);return true;}
 if(e->type==SDL_EVENT_KEY_DOWN) {
  bool ctrl=(e->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))!=0;char *field=a->bus_text[a->bus_field];size_t length=strlen(field);
  if(e->key.key==SDLK_ESCAPE){bu_close(a);a->bus_drawing=false;a->tool=-1;}
  else if(e->key.key==SDLK_RETURN||e->key.key==SDLK_KP_ENTER)bu_accept(a);
  else if(e->key.key==SDLK_TAB){a->bus_field=(a->bus_field+1)%bu_fields(a);a->bus_caret=strlen(a->bus_text[a->bus_field]);a->bus_replace=true;}
  else if(ctrl&&e->key.key==SDLK_A){a->bus_replace=true;a->bus_caret=length;}
  else if(ctrl&&e->key.key==SDLK_V){char *text=SDL_GetClipboardText();if(text){bu_insert(a,text);SDL_free(text);}}
  else if(e->key.key==SDLK_HOME){a->bus_caret=0;a->bus_replace=false;}
  else if(e->key.key==SDLK_END){a->bus_caret=length;a->bus_replace=false;}
  else if(e->key.key==SDLK_LEFT){if(a->bus_caret)--a->bus_caret;a->bus_replace=false;}
  else if(e->key.key==SDLK_RIGHT){if(a->bus_caret<length)++a->bus_caret;a->bus_replace=false;}
  else if(e->key.key==SDLK_BACKSPACE||e->key.key==SDLK_DELETE) {
   if(a->bus_replace){field[0]=0;a->bus_caret=0;}
   else if(e->key.key==SDLK_BACKSPACE&&a->bus_caret){memmove(field+a->bus_caret-1,field+a->bus_caret,length-a->bus_caret+1);--a->bus_caret;}
   else if(e->key.key==SDLK_DELETE&&a->bus_caret<length)memmove(field+a->bus_caret,field+a->bus_caret+1,length-a->bus_caret);
   a->bus_replace=false;
  }return true;
 }
 if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e->button.button==SDL_BUTTON_LEFT) {
  float x,y,w,h;bu_form_box(a,&x,&y,&w,&h);float mx=e->button.x,my=e->button.y;
  for(unsigned i=0;i<bu_fields(a);++i)if(inside(mx,my,x+180,y+54+42*i,w-204,30)) {
   a->bus_field=i;size_t pos=(size_t)fmaxf(0,(mx-x-192)/8);a->bus_caret=SDL_min(pos,strlen(a->bus_text[i]));a->bus_replace=false;return true;
  }
  if(inside(mx,my,x+w-232,y+h-96,96,28))bu_accept(a);
  else if(inside(mx,my,x+w-120,y+h-96,96,28)){bu_close(a);a->bus_drawing=false;a->tool=-1;}
  else if(a->modal==ED_MODAL_BUS_ENTRY&&inside(mx,my,x+24,y+h-96,128,28))a->bus_side=-a->bus_side;
  else if(a->modal==ED_MODAL_ANALYSER_SLOT&&inside(mx,my,x+24,y+h-96,128,28)){bu_close(a);a->analyser_pick=(int)a->analyser_slot;notice(a,"Pick a discrete wire/pin, or a bus trunk for a range. Esc cancels.");}
  return true;
 }
 return true;
}
/* Draw the bus form. */
static void draw_bus_form(App *a) {
 float x,y,w,h;bu_form_box(a,&x,&y,&w,&h);
 fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,69,192,167);
 title(a,x+24,y+24,a->modal==ED_MODAL_BUS?"BUS DECLARATION":a->modal==ED_MODAL_BUS_ENTRY?"BUS CONNECTOR":a->modal==ED_MODAL_BUS_RANGE?"ASSIGN BUS TO ANALYSER":a->modal==ED_MODAL_ANALYSER_SLOT?"ANALYSER CHANNEL":"ANALYSER CAPTURE SPAN");
 const char *labels[4]={"Net name","First index","Last index","First slot (1-8)"};
 if(a->modal==ED_MODAL_BUS){labels[0]="Bus name";labels[1]="Last index (0..n)";}
 if(a->modal==ED_MODAL_BUS_ENTRY)labels[0]="Member index";
 if(a->modal==ED_MODAL_ANALYSER_SPAN)labels[0]="Span (seconds)";
 for(unsigned i=0;i<bu_fields(a);++i) {
  text(a,x+24,y+65+42*i,labels[i]);fill(a,x+180,y+54+42*i,w-204,30,i==a->bus_field?35:13,40,55);border(a,x+180,y+54+42*i,w-204,30,69,160,167);
  unsigned visible=(unsigned)((w-228)/8);size_t offset=i==a->bus_field&&a->bus_caret>visible?a->bus_caret-visible:0;char text_value[64];snprintf(text_value,sizeof text_value,"%.*s",(int)visible,a->bus_text[i]+offset);text(a,x+192,y+65+42*i,text_value);
  child_control(a,x+180,y+54+42*i,w-204,30,true);
  if(i==a->bus_field)fill(a,x+192+8*(a->bus_caret-offset),y+59+42*i,2,20,110,245,206);
 }
 if(a->modal==ED_MODAL_BUS_ENTRY)button(a,x+24,y+h-96,128,a->bus_side<0?"Side: left":"Side: right",false);
 if(a->modal==ED_MODAL_ANALYSER_SLOT)button(a,x+24,y+h-96,128,"Pick wire/pin",false);
 button(a,x+w-232,y+h-96,96,"OK",false);button(a,x+w-120,y+h-96,96,"Cancel",false);
 char message[80];snprintf(message,sizeof message,"%.*s",(int)((w-48)/8),a->message);text(a,x+24,y+h-44,message);text(a,x+24,y+h-22,"Tab: move focus   Enter: select   Esc: Cancel");
}
/* Find the bus at the supplied pointer position. */
static bool bus_hit(App *a,float x,float y,unsigned *wire,double *fraction,int *side) {
 float best=12;bool found=false;
 for(unsigned w=0;w<a->doc.wires;++w)if(a->doc.wire[w].bus) {
  EdPoint p[ED_WIRE_VERTICES];unsigned n=ed_bus_path(&a->doc,&a->doc.wire[w],p);double total=0,prior=0;
  for(unsigned i=1;i<n;++i)total+=hypot(p[i].x-p[i-1].x,p[i].y-p[i-1].y);
  if(total<=0)continue;
  for(unsigned i=1;i<n;++i) {
   float ax=sx(a,p[i-1].x),ay=sy(a,p[i-1].y),bx=sx(a,p[i].x),by=sy(a,p[i].y),dx=bx-ax,dy=by-ay;
   float len=hypotf(dx,dy);if(!len)continue;float t=fmaxf(0,fminf(1,((x-ax)*dx+(y-ay)*dy)/(len*len)));
   float distance=hypotf(x-ax-t*dx,y-ay-t*dy);
   if(distance<best){best=distance;found=true;*wire=w;*fraction=fmax(0,fmin(1,(prior+t*len/a->zoom)/total));*side=(x-ax)*dy-(y-ay)*dx<0?-1:1;}
   prior+=len/a->zoom;
  }
 }
 return found;
}
/* Project a dragged bus connector onto its trunk. */
static void bus_drag_entry(App *a,unsigned node,float x,float y) {
 int w=bu_wire_for_entry(&a->doc,node);if(w<0)return;
 EdPoint p[ED_WIRE_VERTICES];unsigned count=ed_bus_path(&a->doc,&a->doc.wire[w],p);
 double total=0,prior=0,best=INFINITY,chosen=0;int side=a->doc.node[node].bus_side;
 float attach_x,attach_y,normal_x,normal_y;
 ed_bus_connection(&a->drag_start,node,&attach_x,&attach_y,&normal_x,&normal_y);
 float xx=attach_x+wx(a,x)-a->grab_x-a->drag_start.node[node].x;
 float yy=attach_y+wy(a,y)-a->grab_y-a->drag_start.node[node].y;
 for(unsigned i=1;i<count;++i)total+=hypot(p[i].x-p[i-1].x,p[i].y-p[i-1].y);
 if(total<=0)return;
 for(unsigned i=1;i<count;++i) {
  double dx=p[i].x-p[i-1].x,dy=p[i].y-p[i-1].y,length=hypot(dx,dy);if(length<=0)continue;
  double t=fmax(0,fmin(1,((xx-p[i-1].x)*dx+(yy-p[i-1].y)*dy)/(length*length)));
  double distance=hypot(xx-p[i-1].x-t*dx,yy-p[i-1].y-t*dy);
  if(distance<best){best=distance;chosen=(prior+t*length)/total;double cross=(wx(a,x)-p[i-1].x)*dy-(wy(a,y)-p[i-1].y)*dx;if(fabs(cross)>1)side=cross<0?-1:1;}
  prior+=length;
 }
 a->doc.node[node].bus_fraction=chosen;a->doc.node[node].bus_side=side;ed_bus_sync(&a->doc);
}
/* Handle clicks that place or edit buses and their connectors. */
static bool bus_canvas_click(App *a,float x,float y,Uint8 button,Uint8 clicks) {
 if(button!=SDL_BUTTON_LEFT)return false;
 if(a->tool==ED_TOOL_ANALYSER){analyser_show(a);return true;}
 if(a->tool==ED_TOOL_BUS) {
  if(!a->bus_drawing){a->bus_x=snap(wx(a,x));a->bus_y=snap(wy(a,y)-12)+12;a->bus_drawing=true;notice(a,"Click the other bus endpoint; Esc cancels.");}
  else {a->bus_tx=snap(wx(a,x));a->bus_ty=snap(wy(a,y)-12)+12;bus_properties_open(a,0,true);}return true;
 }
 unsigned wire;double fraction;int side;bool on_bus=bus_hit(a,x,y,&wire,&fraction,&side);
 if(a->tool==ED_TOOL_BUS_ENTRY) {
  if(!on_bus){notice(a,"Bus connectors can only be placed on an existing bus trunk.");return true;}
  bus_entry_open(a,-1,wire,fraction,side);return true;
 }
 int n=hit_node(a,x,y);
 if(n>=0&&a->doc.node[n].bus_segment&&clicks>=2){int w=bu_wire_for_entry(&a->doc,(unsigned)n);if(w>=0)bus_entry_open(a,n,(unsigned)w,0,0);return true;}
 if(on_bus&&(a->source>=0||a->wire_tool)){notice(a,"Only a bus connector can connect to a bus trunk.");return true;}
 if(on_bus&&clicks>=2){bus_properties_open(a,a->doc.wire[wire].bus,false);return true;}
 if(n>=0&&a->doc.node[n].bus_anchor) {
  a->selected=n;a->drag=n;a->drag_start=a->doc;a->grab_x=wx(a,x)-a->doc.node[n].x;a->grab_y=wy(a,y)-a->doc.node[n].y;return true;
 }
 return false;
}
/* Draw the bus overlay. */
static void draw_bus_overlay(App *a) {
 if(a->bus_drawing&&!a->modal){color(a,124,140,244);SDL_RenderLine(a->renderer,sx(a,a->bus_x),sy(a,a->bus_y),a->mx,a->my);}
 for(unsigned n=0;n<a->doc.nodes;++n)if(a->doc.node[n].bus_segment) {
  float x,y,dx,dy;ed_bus_connection(&a->doc,n,&x,&y,&dx,&dy);(void)dx;(void)dy;
  color(a,72,222,168);SDL_RenderLine(a->renderer,sx(a,a->doc.node[n].x),sy(a,a->doc.node[n].y+44),sx(a,x),sy(a,y));
 }
}
/* Calculate the bounds of the analyser dialog. */
static void analyser_box(App *a,float *x,float *y,float *w,float *h) {
 *w=fminf(920,WIDTH-24);*h=fminf(560,HEIGHT-24);
 a->analyser_x=fmaxf(4,fminf(a->analyser_x,WIDTH-*w-4));a->analyser_y=fmaxf(4,fminf(a->analyser_y,HEIGHT-*h-4));
 *x=a->analyser_x;*y=a->analyser_y;
}
/* Calculate the time interval visible in the analyser plot. */
static void analyser_range(const App *a,const cd_analyser_info *info,double *start,double *end) {
 double span=a->analyser_zoom>0?a->analyser_zoom:(info->span>0?info->span:.01);
 *end=info->triggered&&!info->running?info->trigger_time+info->span/2:info->now;
 *end=fmax(span,*end)+a->analyser_pan;*start=*end-span;
}
/* Draw the analyser. */
static void analyser_draw(App *a) {
 if(!a->analyser_open||a->exporting||a->help)return;
 float x,y,w,h;analyser_box(a,&x,&y,&w,&h);fill(a,x,y,w,h,16,25,36);border(a,x,y,w,h,90,144,190);
 title(a,x+16,y+16,"LOGIC ANALYSER");button(a,x+w-44,y+8,28,"X",false);
 button(a,x+16,y+44,72,"Arm",false);button(a,x+96,y+44,72,"Stop",false);button(a,x+176,y+44,104,"Bus range",false);
 const char *mode=a->doc.analyser.mode==0?"Free":a->doc.analyser.mode==1?"Rise":"Fall";button(a,x+288,y+44,64,mode,false);
 char label[128];snprintf(label,sizeof label,"Trig %u",a->doc.analyser.trigger+1);button(a,x+360,y+44,80,label,false);
 button(a,x+448,y+44,64,"Span",false);text(a,x+16,y+86,"Slot / signal                 LOW / HIGH / X / Z   (click graph: A; right-click: B)");
 cd_analyser_event events[CD_ANALYSER_EVENTS];cd_analyser_info info;unsigned count=cd_analyser_read(a->runtime,events,CD_ANALYSER_EVENTS,&info);
 double start,end;analyser_range(a,&info,&start,&end);float row=(h-200)/8,plot=x+220,pw=w-240;
 for(unsigned i=0;i<8;++i) {
  child_control(a,x+1,y+108+i*row,210,row,false);
  float top=y+108+i*row;EdAnalyserSlot *slot=&a->doc.analyser.slot[i];
  char name[48];
  if(slot->terminal&&slot->node<a->doc.nodes) {
    const EdNode *observed=&a->doc.node[slot->node];const char *reference=*observed->designator?observed->designator:cd_type_name(observed->type);
    snprintf(name,sizeof name,"%.30s.%s%u",reference,slot->output?"OUT":"IN",slot->pin);
  } else if(slot->terminal)snprintf(name,sizeof name,"[missing terminal]");
  else snprintf(name,sizeof name,"%s",*slot->net?slot->net:"[unassigned]");
  snprintf(label,sizeof label,"%u %.19s",i+1,name);text(a,x+16,top+8,label);
  if(count){unsigned state=(events[count-1].states>>(2*i))&3u;const char *glyph=(events[count-1].missing&(1u<<i))?"?":state==0?"L":state==1?"H":state==2?"X":"Z";text(a,x+200,top+8,glyph);}
  color(a,42,58,78);SDL_RenderLine(a->renderer,plot,top+row-1,plot+pw,top+row-1);
  for(unsigned j=0;j<count;++j) {
   double from=fmax(start,events[j].time),to=fmin(end,j+1<count?events[j+1].time:info.now);if(to<from)continue;
   unsigned value=(events[j].states>>(2*i))&3u;bool missing=(events[j].missing&(1u<<i))!=0;
   float left=plot+(float)((from-start)/(end-start))*pw,right=plot+(float)((to-start)/(end-start))*pw;
   float level=top+(value==CD_HIGH?6:value==CD_LOW?row-8:row/2);
   color(a,missing?150:value==CD_UNKNOWN?255:value==CD_UNDRIVEN?190:72,missing?150:value==CD_UNKNOWN?180:value==CD_UNDRIVEN?150:222,missing?150:value==CD_UNKNOWN?70:value==CD_UNDRIVEN?240:168);
   SDL_RenderLine(a->renderer,left,level,right,level);
   if(j&&(((events[j-1].states>>(2*i))&3u)!=value||((events[j-1].missing^events[j].missing)&(1u<<i)))&&events[j].time>=start&&events[j].time<=end)SDL_RenderLine(a->renderer,left,top+6,left,top+row-8);
   if(value>=CD_UNKNOWN||missing){const char *state=missing?"missing":value==CD_UNKNOWN?"X":"Z";if(right-left>24)text(a,left+4,top+8,state);}
  }
 }
 for(unsigned i=0;i<2;++i)if(a->analyser_cursor_set[i]) {
  double t=a->analyser_cursor[i];if(t>=start&&t<=end){float xx=plot+(float)((t-start)/(end-start))*pw;color(a,i?250:100,i?190:190,250);SDL_RenderLine(a->renderer,xx,y+100,xx,y+h-88);}
 }
 snprintf(label,sizeof label,"%s  %u events%s | %.6g .. %.6g s",info.running?(!a->running?"Armed (simulation paused)":info.mode&&!info.triggered?"Waiting trigger":"Capturing"):"Stopped",count,info.overflow?" OVERFLOW (history lost)":"",start,end);text(a,x+16,y+h-72,label);
 if(a->analyser_cursor_set[0]&&a->analyser_cursor_set[1])snprintf(label,sizeof label,"A %.9g s   B %.9g s   delta %.9g s",a->analyser_cursor[0],a->analyser_cursor[1],a->analyser_cursor[1]-a->analyser_cursor[0]);
 else snprintf(label,sizeof label,"Capture observation gap: %.6g s | wheel: zoom; Shift+wheel: pan",info.resolution);
 text(a,x+16,y+h-48,label);text(a,x+16,y+h-24,"Click a slot to edit/pick a wire. Drop a bus onto a slot. Capture does not drive the circuit.");
}
/* Handle input for the analyser view. */
static bool analyser_event(App *a,SDL_Event *e) {
 if(!a->analyser_open||a->modal||a->file_menu||a->help)return false;
 float x,y,w,h;analyser_box(a,&x,&y,&w,&h);float row=(h-200)/8;
 if(e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE&&a->analyser_pick>=0){a->analyser_pick=-1;notice(a,"Analyser signal pick cancelled.");return true;}
 if(e->type==SDL_EVENT_MOUSE_MOTION&&a->analyser_drag){a->analyser_x=e->motion.x-a->analyser_grab_x;a->analyser_y=e->motion.y-a->analyser_grab_y;return true;}
 if(e->type==SDL_EVENT_MOUSE_BUTTON_UP&&a->analyser_drag){a->analyser_drag=false;SDL_CaptureMouse(false);return true;}
 if(e->type==SDL_EVENT_MOUSE_WHEEL&&inside(a->mx,a->my,x,y,w,h)) {
  if(SDL_GetModState()&SDL_KMOD_SHIFT)a->analyser_pan+=e->wheel.y*(a->analyser_zoom>0?a->analyser_zoom:.01)/4;
  else {double span=a->analyser_zoom>0?a->analyser_zoom:(a->doc.analyser.span>0?a->doc.analyser.span:.01);a->analyser_zoom=fmax(1e-9,fmin(100,span*pow(2,-e->wheel.y)));}return true;
 }
 if(e->type==SDL_EVENT_MOUSE_BUTTON_UP&&a->drag_wire>=0&&(unsigned)a->drag_wire<a->doc.wires&&a->doc.wire[a->drag_wire].bus&&inside(e->button.x,e->button.y,x,y+108,w,8*row)) {
  unsigned bus=a->doc.wire[a->drag_wire].bus,slot=(unsigned)((e->button.y-y-108)/row);a->doc=a->drag_start;a->drag_wire=-1;SDL_CaptureMouse(false);
  unsigned maximum=a->doc.bus[bus-1].maximum;char error[256];
  if(maximum>=8-slot){notice(a,"This bus does not fit; use Bus range to choose a subset.");return true;}
  if(!bu_replace_slots(a,slot,maximum+1,a->doc.bus[bus-1].name))return true;
  EdDocument before=a->doc;if(ed_analyser_bus(&a->doc,bus,0,maximum,slot,error,sizeof error)){checkpoint(a,&before);analyser_configure(a);}else notice(a,error);return true;
 }
 if(e->type!=SDL_EVENT_MOUSE_BUTTON_DOWN)return false;
 float mx=e->button.x,my=e->button.y;
 if(a->analyser_pick>=0&&!inside(mx,my,x,y,w,h)) {
  unsigned wire;double fraction;int side;
  if(bus_hit(a,mx,my,&wire,&fraction,&side)){unsigned slot=(unsigned)a->analyser_pick;a->analyser_pick=-1;bu_bus_range_open(a,a->doc.wire[wire].bus,slot);return true;}
  int node,pinno;bool out;
  if(!hit_pin(a,mx,my,&node,&pinno,&out)) {
   int wire_index=hit_wire(a,mx,my,NULL);if(wire_index<0){notice(a,"Pick an ordinary wire or terminal.");return true;}
   EdWire *ordinary=&a->doc.wire[wire_index];node=(int)ordinary->source;pinno=(int)ordinary->output;out=!(ordinary->flags&1);
  }
  if(a->doc.node[node].bus_anchor){notice(a,"A bus trunk is not a discrete signal.");return true;}
  EdDocument before=a->doc;EdAnalyserSlot *slot=&a->doc.analyser.slot[a->analyser_pick];memset(slot,0,sizeof *slot);slot->terminal=true;slot->node=(unsigned)node;slot->pin=(unsigned)pinno;slot->output=out;
  checkpoint(a,&before);analyser_configure(a);a->analyser_pick=-1;notice(a,"Discrete signal assigned without adding a wire.");return true;
 }
 if(!inside(mx,my,x,y,w,h))return false;
 if(inside(mx,my,x+w-44,y+8,28,28)){a->analyser_open=false;cd_analyser_stop(a->runtime);return true;}
 if(inside(mx,my,x,y,w-52,36)){a->analyser_drag=true;a->analyser_grab_x=mx-x;a->analyser_grab_y=my-y;SDL_CaptureMouse(true);return true;}
 if(inside(mx,my,x+16,y+44,72,28)){a->analyser_pan=0;if(power_up(a)&&analyser_configure(a)&&cd_analyser_arm(a->runtime)){if(!a->running)run_pause(a);}return true;}
 if(inside(mx,my,x+96,y+44,72,28)){cd_analyser_stop(a->runtime);return true;}
 if(inside(mx,my,x+176,y+44,104,28)){bu_bus_range_open(a,0,0);return true;}
 if(inside(mx,my,x+288,y+44,64,28)||inside(mx,my,x+360,y+44,80,28)) {
  EdDocument before=a->doc;if(mx<x+352)a->doc.analyser.mode=(a->doc.analyser.mode+1)%3;else a->doc.analyser.trigger=(a->doc.analyser.trigger+1)%8;
  checkpoint(a,&before);analyser_configure(a);return true;
 }
 if(inside(mx,my,x+448,y+44,64,28)){memset(a->bus_text,0,sizeof a->bus_text);snprintf(a->bus_text[0],sizeof a->bus_text[0],"%.9g",a->doc.analyser.span>0?a->doc.analyser.span:.01);bu_begin(a,ED_MODAL_ANALYSER_SPAN);return true;}
 if(inside(mx,my,x,y+108,w,8*row)) {
  unsigned slot=(unsigned)((my-y-108)/row);
  if(mx<x+212){a->analyser_slot=slot;memset(a->bus_text,0,sizeof a->bus_text);snprintf(a->bus_text[0],sizeof a->bus_text[0],"%s",a->doc.analyser.slot[slot].net);bu_begin(a,ED_MODAL_ANALYSER_SLOT);}
  else {cd_analyser_info info;cd_analyser_read(a->runtime,NULL,0,&info);double start,end;analyser_range(a,&info,&start,&end);unsigned which=e->button.button==SDL_BUTTON_RIGHT?1:0;a->analyser_cursor[which]=start+fmax(0,fmin(1,(mx-x-220)/(w-240)))*(end-start);a->analyser_cursor_set[which]=true;}
 }
 return true;
}
