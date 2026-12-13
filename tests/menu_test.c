/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Headless toolbar geometry and menu dispatch checks. */
#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
typedef struct {
 int width,modal,about_page,about_scroll,file_focus,file_export_choice;
 unsigned menu_root,recent_count;
 char recent_files[10][1024];
 bool file_menu,file_export_menu,dialog_pending,quit;
 SDL_Renderer *renderer;
} App;
#define WIDTH (a->width)
#define HEIGHT 600
#include "../editor/toolbar_layout.h"
static int dispatched;
static bool inside(float mx,float my,float x,float y,float w,float h){return mx>=x&&mx<x+w&&my>=y&&my<y+h;}
static void action(App *a,int id){(void)a;dispatched=id;}
static void open_modal(App *a,int id){(void)a;dispatched=100+id;}
static void save(App *a,bool as){(void)a;dispatched=200+as;}
static void autosave_open(App *a){(void)a;dispatched=300;}
static void recovery_location_open(App *a){(void)a;dispatched=301;}
static void designators_open(App *a,int id){(void)a;dispatched=400+id;}
static void overbar_open(App *a){(void)a;dispatched=500;}
static void recent_open(App *a,unsigned index){if(index<a->recent_count)dispatched=900+(int)index;}
static void limits_open(App *a){(void)a;dispatched=501;}
static void about_open(App *a){a->modal=12;a->about_page=a->about_scroll=0;}
static void examples_open(App *a){(void)a;dispatched=600;}
static void title_open(App *a,bool fresh){(void)a;(void)fresh;dispatched=700;}
static void wire_abort(App *a){(void)a;}
static bool confirm_discard(App *a,int id){(void)a;(void)id;return true;}
static void export_dialog(App *a,bool entire){(void)a;dispatched=800+entire;}
static void fill(App *a,float x,float y,float w,float h,int r,int g,int b){(void)a;(void)x;(void)y;(void)w;(void)h;(void)r;(void)g;(void)b;}
static void border(App *a,float x,float y,float w,float h,int r,int g,int b){fill(a,x,y,w,h,r,g,b);}
static void text(App *a,float x,float y,const char *s){(void)a;(void)x;(void)y;(void)s;}
static void color(App *a,int r,int g,int b){(void)a;(void)r;(void)g;(void)b;}
bool SDL_RenderLine(SDL_Renderer *renderer,float x,float y,float xx,float yy){(void)renderer;(void)x;(void)y;(void)xx;(void)yy;return true;}
#include "../editor/file_menu.h"
static void key(App *a,SDL_Keycode code,SDL_Keymod mod){SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_EVENT_KEY_DOWN;e.key.key=code;e.key.mod=mod;assert(file_menu_event(a,&e));}
int main(void) {
 App app={0},*a=&app;
 const unsigned expected[]={0,11,12,13,4,5,6,7,8,9,10};
 assert(!memcmp(expected,toolbar_order,sizeof expected));
 assert(!strcmp(toolbar_names[11],"PREFS")&&!strcmp(toolbar_names[12],"HELP"));
 assert(toolbar_previous(13)==12);
 const int widths[]={768,960,999,1000,1280,1920};
 for(unsigned i=0;i<sizeof widths/sizeof *widths;++i) {
  a->width=widths[i];float last=0;
  for(unsigned j=0;j<sizeof toolbar_order/sizeof *toolbar_order;++j) {
   float w,x=toolbar_rect(a,toolbar_order[j],&w);assert(x>=last-.01f);
   if(j==0)assert(fabsf(x-16)<.01f);
   last=x+w*toolbar_scale(a);
  }
  assert(last<=toolbar_right(a)+.01f);
  float control_end=last;
  for(unsigned control=0;control<3;control++) {
   assert(toolbar_ui_x(a,control)>control_end);
   control_end=toolbar_ui_x(a,control)+toolbar_ui_width(control);
   assert(control_end<=a->width);
  }
  float ignored,first=toolbar_rect(a,13,&ignored);
  float left=16+(toolbar_group_width(true)+29)*toolbar_scale(a);
  assert(fabsf((first-left)-(toolbar_right(a)-last))<.02f);
 }
 a->width=1280;
 key(a,SDLK_F,SDL_KMOD_ALT);assert(a->file_menu&&a->menu_root==0);
 key(a,SDLK_DOWN,0);assert(a->file_focus==2); /* Skip divider. */
 a->file_focus=FILE_AUTOSAVE;key(a,SDLK_RIGHT,0);assert(a->file_export_menu);
 key(a,SDLK_DOWN,0);key(a,SDLK_RETURN,0);assert(dispatched==301&&!a->file_menu);
 menu_switch(a,0);file_menu_choose(a,FILE_AUTOSAVE);key(a,SDLK_RETURN,0);assert(dispatched==300);
 menu_switch(a,0);file_menu_choose(a,FILE_EXPORT);key(a,SDLK_DOWN,0);key(a,SDLK_RETURN,0);assert(dispatched==801);
 menu_switch(a,1);file_menu_choose(a,0);assert(dispatched==428);
 menu_switch(a,1);file_menu_choose(a,1);assert(dispatched==429);
 menu_switch(a,1);file_menu_choose(a,2);assert(dispatched==500);
 menu_switch(a,1);file_menu_choose(a,3);assert(dispatched==501);
 menu_switch(a,2);file_menu_choose(a,0);assert(dispatched==10);
 menu_switch(a,2);file_menu_choose(a,1);assert(dispatched==600);
 menu_switch(a,2);file_menu_choose(a,2);assert(a->modal==12);a->modal=0;
 key(a,SDLK_P,SDL_KMOD_ALT);assert(a->menu_root==1);
 key(a,SDLK_RIGHT,0);assert(a->menu_root==2);
 key(a,SDLK_LEFT,0);assert(a->menu_root==1);
 menu_switch(a,0);file_menu_choose(a,FILE_AUTOSAVE);key(a,SDLK_ESCAPE,0);assert(a->file_menu&&!a->file_export_menu);
 key(a,SDLK_ESCAPE,0);assert(!a->file_menu);
 menu_switch(a,0);file_menu_choose(a,FILE_AUTOSAVE);
 float sx,sy,w;menu_submenu_box(a,&sx,&sy,&w);
 SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_EVENT_MOUSE_MOTION;e.motion.x=sx+20;e.motion.y=sy+36;
 assert(file_menu_event(a,&e)&&a->file_export_choice==1);
 e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=sx+20;e.button.y=sy+36;
 assert(file_menu_event(a,&e)&&dispatched==301&&!a->file_menu);
 menu_switch(a,0);float tx=toolbar_rect(a,11,&w);
 memset(&e,0,sizeof e);e.type=SDL_EVENT_MOUSE_MOTION;e.motion.x=tx+10;e.motion.y=20;
 assert(file_menu_event(a,&e)&&a->menu_root==1);
 draw_file_menu(a);assert(!strcmp(menu_item(a,0),"Designators"));
 a->recent_count=10;
 for (unsigned i=0;i<a->recent_count;i++)
  snprintf(a->recent_files[i],sizeof a->recent_files[i],"/design%u.lg",i);
 menu_switch(a,0);file_menu_choose(a,FILE_RECENT);
 assert(menu_submenu_count(a)==10);
 key(a,SDLK_UP,0);key(a,SDLK_RETURN,0);assert(dispatched==909);
 menu_switch(a,0);file_menu_choose(a,FILE_RECENT);
 menu_submenu_box(a,&sx,&sy,&w);
 e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.button=SDL_BUTTON_LEFT;
 e.button.x=sx+14;e.button.y=sy+7*ED_FILE_ROW+8;
 assert(file_menu_event(a,&e)&&dispatched==907);
 puts("Menu and toolbar tests passed");return 0;
}
