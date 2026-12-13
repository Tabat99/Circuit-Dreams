/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Exercise the real bus/analyser UI handlers with a headless drawing/input shell. */
#include <SDL3/SDL.h>
#include "document.h"
#include "defaults.h"
#include "geometry.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ED_TOOL_BUS (CD_TYPES+1)
#define ED_TOOL_BUS_ENTRY (CD_TYPES+2)
#define ED_TOOL_ANALYSER (CD_TYPES+3)
#define ED_MODAL_BUS 40
#define ED_MODAL_BUS_ENTRY 41
#define ED_MODAL_BUS_RANGE 42
#define ED_MODAL_ANALYSER_SLOT 43
#define ED_MODAL_ANALYSER_SPAN 44
typedef struct {
 EdDocument doc,drag_start;
 cd_circuit *runtime;
 SDL_Window *window;SDL_Renderer *renderer;
 bool bus_drawing,bus_new,analyser_open,analyser_drag,running,depowered,exporting,wire_tool,file_menu,help;
 float bus_x,bus_y,bus_tx,bus_ty,pan_x,pan_y,zoom,grab_x,grab_y;
 unsigned bus_edit_id,bus_edit_wire,bus_edit_member;
 int bus_entry_node,bus_side,selected,selected_wire,tool,source,modal,drag_wire,drag,analyser_pick;
 double bus_fraction;
 char bus_text[4][64],message[256];unsigned bus_field;size_t bus_caret;bool bus_replace;
 float analyser_x,analyser_y,analyser_grab_x,analyser_grab_y,mx,my;
 double analyser_zoom,analyser_pan,analyser_cursor[2];bool analyser_cursor_set[2];unsigned analyser_slot;
 bool selection[CD_MAX_NODES];int width,height;
} App;
#define WIDTH (a->width)
#define HEIGHT (a->height)
#define LEFT 0
#define RIGHT WIDTH
#define TOP 56
#define BOTTOM HEIGHT
static unsigned commits,confirmations;
static bool replace_answer=true;
static bool inside(float xx,float yy,float x,float y,float w,float h){return xx>=x&&xx<x+w&&yy>=y&&yy<y+h;}
static float sx(const App *a,float x){return a->pan_x+x*a->zoom;}
static float sy(const App *a,float y){return a->pan_y+y*a->zoom;}
static float wx(const App *a,float x){return (x-a->pan_x)/a->zoom;}
static float wy(const App *a,float y){return (y-a->pan_y)/a->zoom;}
static float snap(float x){return roundf(x/16)*16;}
static void notice(App *a,const char *s){snprintf(a->message,sizeof a->message,"%s",s);}
static void checkpoint(App *a,const EdDocument *before){(void)a;(void)before;++commits;}
static bool analyser_configure(App *a){cd_analyser_channel channels[8];ed_analyser_channels(&a->doc,channels);return cd_analyser_configure(a->runtime,channels,a->doc.analyser.mode,a->doc.analyser.trigger,a->doc.analyser.span>0?a->doc.analyser.span:.01);}
static bool rebuild(App *a){char error[256];ed_bus_prune(&a->doc);ed_bus_sync(&a->doc);cd_circuit *next=ed_build(&a->doc,error,sizeof error);if(!next)return false;cd_destroy(a->runtime);a->runtime=next;if(a->analyser_open)analyser_configure(a);return true;}
static bool commit(App *a,const EdDocument *before){if(!rebuild(a)){a->doc=*before;return false;}checkpoint(a,before);return true;}
static bool power_up(App *a){if(a->depowered){a->depowered=false;return rebuild(a);}return true;}
static void run_pause(App *a){a->running=!a->running;}
static int hit_node(const App *a,float x,float y){(void)a;(void)x;(void)y;return -1;}
static int hit_wire(App *a,float x,float y,unsigned *segment){(void)a;(void)x;(void)y;(void)segment;return -1;}
static bool hit_pin(const App *a,float x,float y,int *node,int *pin,bool *out){(void)a;(void)x;(void)y;(void)node;(void)pin;(void)out;return false;}
static void fill(App *a,float x,float y,float w,float h,int r,int g,int b){(void)a;(void)x;(void)y;(void)w;(void)h;(void)r;(void)g;(void)b;}
static void border(App *a,float x,float y,float w,float h,int r,int g,int b){fill(a,x,y,w,h,r,g,b);}
static void text(App *a,float x,float y,const char *s){(void)a;(void)x;(void)y;(void)s;}
static void title(App *a,float x,float y,const char *s){text(a,x,y,s);}
static void button(App *a,float x,float y,float w,const char *s,bool selected){(void)w;(void)selected;text(a,x,y,s);}
static void color(App *a,int r,int g,int b){(void)a;(void)r;(void)g;(void)b;}
bool SDL_StartTextInput(SDL_Window *w){(void)w;return true;}
bool SDL_StopTextInput(SDL_Window *w){(void)w;return true;}
void SDL_free(void *p){free(p);}
char *SDL_GetClipboardText(void){char *s=malloc(1);if(s)*s=0;return s;}
SDL_Keymod SDL_GetModState(void){return 0;}
bool SDL_CaptureMouse(bool enabled){(void)enabled;return true;}
bool SDL_RenderLine(SDL_Renderer *renderer,float x,float y,float xx,float yy){(void)renderer;(void)x;(void)y;(void)xx;(void)yy;return true;}
bool SDL_ShowMessageBox(const SDL_MessageBoxData *d,int *answer){assert(d->numbuttons==2);++confirmations;*answer=replace_answer?1:0;return true;}
/* Rendering-only keyboard focus hook for this isolated window test. */
static void child_control(App *a, float x, float y, float w, float h, bool field) {
  (void)a; (void)x; (void)y; (void)w; (void)h; (void)field;
}
#include "../editor/bus_analyser_ui.h"
int main(void) {
 ed_defaults_reset();App *a=calloc(1,sizeof *a);assert(a);a->width=1280;a->height=800;a->zoom=1;a->source=a->drag_wire=a->drag=a->selected=-1;
 a->tool=ED_TOOL_BUS;assert(bus_canvas_click(a,100,100,SDL_BUTTON_LEFT,1));assert(a->bus_drawing&&!a->doc.wires);
 assert(bus_canvas_click(a,100,420,SDL_BUTTON_LEFT,1));assert(a->modal==ED_MODAL_BUS);draw_bus_form(a);
 SDL_Event enter;memset(&enter,0,sizeof enter);enter.type=SDL_EVENT_KEY_DOWN;enter.key.key=SDLK_RETURN;assert(bus_form_event(a,&enter));assert(!a->modal&&a->doc.wires==1&&a->doc.wire[0].bus==1);
 a->tool=ED_TOOL_BUS_ENTRY;unsigned before_nodes=a->doc.nodes;assert(bus_canvas_click(a,500,200,SDL_BUTTON_LEFT,1));assert(a->doc.nodes==before_nodes);
 assert(bus_canvas_click(a,100,200,SDL_BUTTON_LEFT,1));assert(a->modal==ED_MODAL_BUS_ENTRY);strcpy(a->bus_text[0],"4");bu_accept(a);
 unsigned entry=a->doc.nodes-1;assert(!strcmp(a->doc.node[entry].net_label,"D4"));
 a->drag_start=a->doc;a->grab_x=8;a->grab_y=28;double fraction=a->doc.node[entry].bus_fraction;
 float start_x=a->doc.node[entry].x+8,start_y=a->doc.node[entry].y+28;
 bus_drag_entry(a,entry,start_x,start_y);assert(fabs(a->doc.node[entry].bus_fraction-fraction)<1e-5);
 bus_drag_entry(a,entry,start_x,start_y+32);assert(a->doc.node[entry].bus_fraction>fraction);
 bus_properties_open(a,1,false);strcpy(a->bus_text[1],"3");bu_accept(a);assert(a->doc.bus[0].maximum==7&&a->selected==(int)entry);
 analyser_show(a);assert(a->analyser_open);cd_circuit *unchanged_runtime=a->runtime;bu_bus_range_open(a,1,0);strcpy(a->bus_text[2],"3");bu_accept(a);
 assert(!strcmp(a->doc.analyser.slot[3].net,"D3")&&a->runtime==unchanged_runtime);
 float x,y,w,h;analyser_box(a,&x,&y,&w,&h);SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;
 e.button.x=x+30;e.button.y=y+52;a->depowered=true;assert(analyser_event(a,&e));cd_analyser_info info;cd_analyser_read(a->runtime,NULL,0,&info);assert(info.running&&a->running);
 /* A dropped bus asks before replacing slots, and Cancel leaves them unchanged. */
 EdAnalyser old=a->doc.analyser;a->drag_start=a->doc;a->drag_wire=0;e.type=SDL_EVENT_MOUSE_BUTTON_UP;e.button.x=x+230;e.button.y=y+120;
 replace_answer=false;assert(analyser_event(a,&e));assert(confirmations==1&&!memcmp(&old,&a->doc.analyser,sizeof old));
 a->drag_start=a->doc;a->drag_wire=0;replace_answer=true;assert(analyser_event(a,&e));assert(!strcmp(a->doc.analyser.slot[7].net,"D7"));
 analyser_draw(a);draw_bus_overlay(a);assert(commits>=3);
 cd_destroy(a->runtime);free(a);puts("Bus/analyser UI tests passed: placement, attachment, drag, refused shrink, assignment, arm and drop confirmation");return 0;
}
