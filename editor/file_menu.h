/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* FILE/PREFS/HELP share one dropdown and keyboard/mouse navigation state. */
#define ED_FILE_ROW 24
static const char *const file_items[]={
  "New","","Open","Recent Files >","Save","Save As","Export As >","","Auto save >","","Rename title","","Exit"};
enum { FILE_RECENT = 3, FILE_EXPORT = 6, FILE_AUTOSAVE = 8 };
static const char *const prefs_items[]={"Designators","Prefix settings","Text overbars","Nodes & Wires"};
static const char *const help_items[]={"Guide","Guided examples","About"};
/* Map a menu root to its toolbar button. */
static unsigned menu_toolbar_id(unsigned root){return root==0?0:root==1?11:12;}
/* Return the number of menu entries. */
static int menu_count(const App *a){return a->menu_root==0?(int)(sizeof file_items / sizeof *file_items):a->menu_root==1?4:3;}
/* Return the text of the selected row in the active menu. */
static const char *menu_item(const App *a,int row) {
  return a->menu_root==0?file_items[row]:a->menu_root==1?prefs_items[row]:help_items[row];
}
/* Check whether the focused File menu item has a submenu. */
static bool menu_branch(const App *a) {
  return a->menu_root == 0 && (a->file_focus == FILE_RECENT ||
          a->file_focus == FILE_EXPORT || a->file_focus == FILE_AUTOSAVE);
}
/* Return the number of menu submenu entries. */
static int menu_submenu_count(const App *a) {
  return a->file_focus == FILE_RECENT ? (a->recent_count ? (int)a->recent_count : 1) : 2;
}
/* Toggle the selected menu. */
static void menu_toggle(App *a,unsigned root) {
  bool close=a->file_menu&&a->menu_root==root;
  a->file_menu=!close;a->menu_root=root;a->file_focus=0;
  a->file_export_menu=false;a->file_export_choice=0;
}
/* Open another toolbar menu and reset the item selection. */
static void menu_switch(App *a,unsigned root) {
  a->file_menu=true;a->menu_root=root;a->file_focus=0;a->file_export_menu=false;a->file_export_choice=0;
}
/* Calculate the bounds of the file menu dialog. */
static void file_menu_box(const App *a,float *x,float *y,float *w) {
  float ignored;*x=toolbar_rect(a,menu_toolbar_id(a->menu_root),&ignored);*y=42;*w=208;
  *x=fmaxf(4,fminf(*x,WIDTH-*w-4));
}
/* Calculate the bounds of the menu submenu dialog. */
static void menu_submenu_box(const App *a,float *sx,float *sy,float *w) {
  float x,y;file_menu_box(a,&x,&y,w);*sx=x+*w+2;
  if (a->file_focus == FILE_RECENT) *w = fminf(440, WIDTH - *sx - 8);
  if(*sx+*w>WIDTH-4)*sx=fmaxf(4,x-*w-2);
  *sy=fminf(y+a->file_focus*ED_FILE_ROW,HEIGHT-menu_submenu_count(a)*ED_FILE_ROW-4);
}
/* Dispatch the selected submenu action. */
static void menu_submenu_choose(App *a,int item) {
  int parent=a->file_focus;a->file_menu=a->file_export_menu=false;
  if(parent==FILE_RECENT)recent_open(a,(unsigned)item);
  else if(parent==FILE_EXPORT)export_dialog(a,item==1);
  else if(parent==FILE_AUTOSAVE){if(item==0)autosave_open(a);else recovery_location_open(a);}
}
/* Dispatch a menu command or open its submenu. */
static void file_menu_choose(App *a,int item) {
  if(a->menu_root==0&&(item==FILE_RECENT||item==FILE_EXPORT||item==FILE_AUTOSAVE)) {
    a->file_export_menu=true;a->file_focus=item;a->file_export_choice=0;return;
  }
  unsigned root=a->menu_root;a->file_menu=a->file_export_menu=false;
  if(root==1) {
    if(item==0)designators_open(a,28);
    else if(item==1)designators_open(a,29);
    else if(item==2)overbar_open(a);
    else limits_open(a);
  } else if(root==2) {
    if(item==0)action(a,10);
    else if(item==1)examples_open(a);
    else about_open(a);
  } else switch(item) {
    case 0:action(a,0);break;
    case 2:open_modal(a,1);break;
    case 4:save(a,false);break;
    case 5:save(a,true);break;
    case 10:title_open(a,false);break;
    case 12:wire_abort(a);if(confirm_discard(a,2))a->quit=true;break;
  }
}
/* Handle input for the file menu view. */
static bool file_menu_event(App *a,SDL_Event *e) {
  if(a->modal||a->dialog_pending)return false;
  if(e->type==SDL_EVENT_KEY_DOWN&&(e->key.mod&SDL_KMOD_ALT)) {
    if(e->key.key==SDLK_F||e->key.key==SDLK_P||e->key.key==SDLK_H) {
      menu_toggle(a,e->key.key==SDLK_F?0:e->key.key==SDLK_P?1:2);return true;
    }
  }
  if(!a->file_menu)return false;
  if(e->type==SDL_EVENT_KEY_DOWN) {
    if(e->key.key==SDLK_ESCAPE) {
      if(a->file_export_menu)a->file_export_menu=false;else a->file_menu=false;
      return true;
    }
    if(e->key.key==SDLK_LEFT) {
      if(a->file_export_menu)a->file_export_menu=false;else menu_switch(a,(a->menu_root+2)%3);
      return true;
    }
    if(e->key.key==SDLK_RIGHT) {
      if(menu_branch(a)&&!a->file_export_menu){a->file_export_menu=true;a->file_export_choice=0;}
      else menu_switch(a,(a->menu_root+1)%3);
      return true;
    }
    if(e->key.key==SDLK_UP||e->key.key==SDLK_DOWN) {
      if(a->file_export_menu) {
        int count = menu_submenu_count(a);
        int direction = e->key.key == SDLK_DOWN ? 1 : -1;
        a->file_export_choice = (a->file_export_choice + direction + count) % count;
      }
      else {
        int direction=e->key.key==SDLK_DOWN?1:-1,count=menu_count(a);
        do{a->file_focus=(a->file_focus+direction+count)%count;}while(!*menu_item(a,a->file_focus));
      }
      return true;
    }
    if(e->key.key==SDLK_RETURN||e->key.key==SDLK_KP_ENTER) {
      if(a->file_export_menu)menu_submenu_choose(a,a->file_export_choice);
      else file_menu_choose(a,a->file_focus);
    }
    return true;
  }
  if(e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
    float mx=e->type==SDL_EVENT_MOUSE_MOTION?e->motion.x:e->button.x;
    float my=e->type==SDL_EVENT_MOUSE_MOTION?e->motion.y:e->button.y;
    bool clicked=e->type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    for(unsigned root=0;root<3;++root) {
      float width,x=toolbar_rect(a,menu_toolbar_id(root),&width);
      if(inside(mx,my,x,10,width*toolbar_scale(a),28)) {
        if(clicked&&e->button.button==SDL_BUTTON_LEFT)menu_toggle(a,root);
        else if(root!=a->menu_root)menu_switch(a,root);
        return true;
      }
    }
    float x,y,w;file_menu_box(a,&x,&y,&w);
    if(a->file_export_menu) {
      float sx,sy;menu_submenu_box(a,&sx,&sy,&w);
      /* Include the tiny gap so moving into the submenu cannot close it. */
      if(inside(mx,my,sx-2,sy,w+4,menu_submenu_count(a)*ED_FILE_ROW)) {
        int row=(int)((my-sy)/ED_FILE_ROW);a->file_export_choice=row;
        if(clicked&&e->button.button==SDL_BUTTON_LEFT)menu_submenu_choose(a,row);
        return true;
      }
    }
    if(inside(mx,my,x,y,w,menu_count(a)*ED_FILE_ROW)) {
      int row=(int)((my-y)/ED_FILE_ROW);
      if(row>=0&&row<menu_count(a)&&*menu_item(a,row)) {
        bool same=a->file_focus==row;a->file_focus=row;
        a->file_export_menu=menu_branch(a);if(!same)a->file_export_choice=0;
        if(clicked&&e->button.button==SDL_BUTTON_LEFT&&!a->file_export_menu)file_menu_choose(a,row);
      }
      return true;
    }
    if(clicked){a->file_menu=a->file_export_menu=false;return !(my>=10&&my<38);}
    return true;
  }
  return e->type==SDL_EVENT_MOUSE_BUTTON_UP||e->type==SDL_EVENT_MOUSE_WHEEL||e->type==SDL_EVENT_TEXT_INPUT||e->type==SDL_EVENT_KEY_UP;
}
/* Draw the file menu. */
static void draw_file_menu(App *a) {
  if(!a->file_menu||a->modal)return;
  float x,y,w;file_menu_box(a,&x,&y,&w);float h=menu_count(a)*ED_FILE_ROW;
  fill(a,x+4,y+4,w,h,6,12,18);fill(a,x,y,w,h,27,40,55);border(a,x,y,w,h,70,100,120);
  for(int row=0;row<menu_count(a);++row) {
    const char *label=menu_item(a,row);
    if(!*label){color(a,70,90,110);SDL_RenderLine(a->renderer,x+10,y+row*ED_FILE_ROW+12,x+w-10,y+row*ED_FILE_ROW+12);continue;}
    if(a->file_focus==row)fill(a,x+2,y+row*ED_FILE_ROW+2,w-4,22,35,99,104);
    text(a,x+14,y+row*ED_FILE_ROW+8,label);
  }
  if(a->file_export_menu) {
    float sx,sy;menu_submenu_box(a,&sx,&sy,&w);
    int rows = menu_submenu_count(a);
    float height = rows * ED_FILE_ROW;
    fill(a,sx+4,sy+4,w,height,6,12,18);fill(a,sx,sy,w,height,27,40,55);border(a,sx,sy,w,height,70,100,120);
    for(int row=0;row<rows;++row) {
      if(a->file_export_choice==row)fill(a,sx+2,sy+row*ED_FILE_ROW+2,w-4,22,35,99,104);
      char recent_label[64];
      const char *label;
      if (a->file_focus == FILE_RECENT) {
        label = "(No recent files)";
        if (a->recent_count) {
          const char *path = a->recent_files[row];
          size_t max = (size_t)fmaxf(4, fminf(sizeof recent_label - 1, (w - 28) / 8));
          const char *prefix = "";
          if (strlen(path) > max) {
            path += strlen(path) - max + 3;
            while (((unsigned char)*path & 0xc0) == 0x80) ++path;
            prefix = "...";
          }
          snprintf(recent_label, sizeof recent_label, "%s%s", prefix, path);
          for (char *p = recent_label; *p; p++)
            if ((unsigned char)*p < 32) *p = ' ';
          label = recent_label;
        }
      } else
        label = a->file_focus == FILE_EXPORT ? (row?"Entire Design":"Current View")
                                             : (row?"Location":"Frequency");
      text(a,sx+14,sy+row*ED_FILE_ROW+8,label);
    }
  }
}
